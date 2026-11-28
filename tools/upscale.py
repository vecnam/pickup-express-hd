"""Amplia 2x as texturas do mundo 3D de uma cópia do PickUp Express (in-place).

Uso: python tools/upscale.py --game "<pasta original>" --dir "<pasta da cópia HD>" --upscaler "<realesrgan-ncnn-vulkan.exe>"

Para cada .gti das pastas do mundo 3D (Towns/*/Textures, Vehicles, Packages e Posters, que o Pickup.exe registra
como caminho de textura das cidades), a versão em cores reais (formato 7
ou 8) é trocada por uma 2x maior, com os mipmaps refeitos. O RGB passa pelo Real-ESRGAN (4x, modelo
realesrgan-x4plus) e é reduzido para 2x com Lanczos. O Real-ESRGAN apaga o granulado fino (asfalto, reboco),
então o detalhe de alta frequência da ampliação Lanczos do original é somado de volta (GRAIN). O alfa é ampliado
com Lanczos. Antes do upscale cada imagem
ganha uma borda copiada do lado oposto (as texturas se repetem), cortada depois, para não aparecer costura.
A versão paletizada fica como está (o renderizador Direct3D 8 usa a de cores reais).
Menus, fontes, ícones e HUD ficam de fora: o tamanho dessas imagens vira tamanho na tela.
Lê sempre da pasta original e grava na cópia: rodar de novo dá o mesmo resultado. Relatório em upscale-report.txt.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import gti  # noqa: E402

PAD = 8          # borda (em pixels da imagem original) copiada do lado oposto antes do upscale
MODEL = "realesrgan-x4plus"
MODEL_SCALE = 4
MAX_SIDE = 2048  # não passa disso depois de ampliar (limite seguro de textura em D3D9)
GRAIN = 1.0      # quanto do detalhe fino do original volta para a imagem
GRAIN_BLUR = 1.5
MIN_SIDE = 16     # texturas com um lado menor que isso vão por Lanczos
UPSCALER_TIMEOUT = 900  # segundos


def world_textures(game_dir: Path) -> list[Path]:
    out = []
    for p in sorted(game_dir.rglob("*.gti")):
        parts = [s.lower() for s in p.relative_to(game_dir).parts]
        if parts[0] == "towns" and len(parts) >= 3 and parts[2] == "textures":
            out.append(p)
        elif parts[0] in ("vehicles", "packages", "posters"):
            out.append(p)
    return out


def truecolor(f: gti.GtiFile) -> gti.Imag | None:
    return f.image(8) or f.image(7)


def wrap_pad(rgb: np.ndarray, pad: int) -> np.ndarray:
    return np.pad(rgb, ((pad, pad), (pad, pad), (0, 0)), mode="wrap")


def build_levels(img: Image.Image, fmt: int, count: int) -> list[bytes]:
    levels = []
    for lw, lh in gti.level_sizes(img.width, img.height, count):
        lvl = img if (lw, lh) == img.size else img.resize((lw, lh), Image.Resampling.LANCZOS)
        levels.append(gti.from_rgba(fmt, lw, lh, lvl.convert("RGBA").tobytes()))
    return levels


def upscaled_imag(src: gti.Imag, big_rgb: Image.Image, scale: int) -> gti.Imag:
    w, h = src.width * scale, src.height * scale
    _, _, rgba = gti.to_rgba(src)
    small = Image.frombytes("RGBA", (src.width, src.height), rgba)
    rgb = big_rgb.resize((w, h), Image.Resampling.LANCZOS)
    if GRAIN > 0:
        plain = small.convert("RGB").resize((w, h), Image.Resampling.LANCZOS)
        high = np.asarray(plain, np.float32) - np.asarray(plain.filter(ImageFilter.GaussianBlur(GRAIN_BLUR)), np.float32)
        mixed = np.asarray(rgb, np.float32) + GRAIN * high
        rgb = Image.fromarray(np.clip(mixed + 0.5, 0, 255).astype(np.uint8))
    alpha = small.getchannel("A").resize((w, h), Image.Resampling.LANCZOS)
    out = Image.merge("RGBA", (*rgb.split()[:3], alpha))
    return gti.Imag(src.fmt, w, h, b"", build_levels(out, src.fmt, len(src.levels)))


def run_upscaler(exe: Path, src_dir: Path, dst_dir: Path) -> None:
    cmd = [str(exe), "-i", str(src_dir), "-o", str(dst_dir), "-n", MODEL, "-s", str(MODEL_SCALE), "-f", "png"]
    try:
        r = subprocess.run(cmd, cwd=exe.parent, capture_output=True, text=True, timeout=UPSCALER_TIMEOUT)
    except subprocess.TimeoutExpired:
        # Um travamento da GPU não pode segurar o setup; o que já saiu é aproveitado e o resto fica original.
        return
    if r.returncode != 0 and not any(Path(dst_dir).iterdir()):
        raise RuntimeError(f"{exe.name} falhou ({r.returncode}): {r.stderr.strip()[-500:]}")


def plain_upscale(rgb: np.ndarray, factor: int) -> Image.Image:
    """Lanczos, para texturas pequenas demais para o Real-ESRGAN."""
    im = Image.fromarray(rgb)
    return im.resize((im.width * factor, im.height * factor), Image.Resampling.LANCZOS)


def upscale_dir(source_dir: Path, out_dir: Path, exe: Path, scale: int = 2, log=print) -> list[str]:
    """Lê as texturas de source_dir (o jogo original) e grava as ampliadas no mesmo caminho dentro de out_dir."""
    source_dir, out_dir, exe = Path(source_dir), Path(out_dir), Path(exe)
    if source_dir.resolve() == out_dir.resolve():
        raise RuntimeError("a pasta de saída não pode ser a original")
    report_path = out_dir / "upscale-report.txt"
    files = world_textures(source_dir)
    report: list[str] = []
    t0 = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="pxhd_up_") as tmp:
        tmp = Path(tmp)
        src_dir, dst_dir = tmp / "in", tmp / "out"
        src_dir.mkdir()
        dst_dir.mkdir()
        jobs: dict[str, tuple[Path, gti.GtiFile, gti.Imag]] = {}
        for n, p in enumerate(files):
            rel = str(p.relative_to(source_dir))
            try:
                f = gti.read(p)
                img = truecolor(f)
                if img is None:
                    report.append(f"pulado\t{rel}\tsem versão em cores reais")
                    continue
                if max(img.width, img.height) * scale > MAX_SIDE:
                    report.append(f"pulado\t{rel}\tgrande demais ({img.width}x{img.height})")
                    continue
                _, _, rgba = gti.to_rgba(img)
                rgb = np.frombuffer(rgba, np.uint8).reshape(img.height, img.width, 4)[:, :, :3]
                if min(img.width, img.height) < MIN_SIDE:
                    # O Real-ESRGAN derruba a GPU (VK_ERROR_DEVICE_LOST) com imagens de poucos pixels.
                    f.replace_image(img.fmt, upscaled_imag(img, plain_upscale(rgb, MODEL_SCALE), scale))
                    gti.write(out_dir / rel, f)
                    report.append(f"ok\t{rel}\tLanczos (pequena demais para o Real-ESRGAN)")
                    continue
                pad = min(PAD, img.width, img.height)
                Image.fromarray(wrap_pad(rgb, pad)).save(src_dir / f"{n:04d}.png")
                jobs[f"{n:04d}"] = (p, f, img)
            except gti.GtiError as e:
                report.append(f"falhou\t{rel}\t{e}")
        log(f"texturas: {len(jobs)} para ampliar com {MODEL} (pode levar alguns minutos)")
        run_upscaler(exe, src_dir, dst_dir)
        for key, (p, f, img) in jobs.items():
            rel = str(p.relative_to(source_dir))
            out_png = dst_dir / f"{key}.png"
            if not out_png.is_file():
                report.append(f"falhou\t{rel}\to upscaler não gerou a imagem")
                continue
            pad = min(PAD, img.width, img.height) * MODEL_SCALE
            big = Image.open(out_png).convert("RGB")
            big = big.crop((pad, pad, big.width - pad, big.height - pad))
            try:
                f.replace_image(img.fmt, upscaled_imag(img, big, scale))
                gti.write(out_dir / rel, f)
                report.append(f"ok\t{rel}")
            except (gti.GtiError, OSError) as e:
                report.append(f"falhou\t{rel}\t{e}")
    report_path.write_text("\n".join(report) + "\n", encoding="utf-8")
    ok = sum(1 for r in report if r.startswith("ok"))
    log(f"texturas: {ok} ampliadas, {len(report) - ok} puladas/falhas, em {time.monotonic() - t0:.0f}s "
        f"(detalhes em {report_path.name})")
    return report


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Amplia 2x as texturas do mundo 3D de uma cópia do jogo.")
    ap.add_argument("--game", required=True, type=Path, help="pasta do jogo original (só leitura)")
    ap.add_argument("--dir", required=True, type=Path, help="pasta da cópia, onde as texturas são gravadas")
    ap.add_argument("--upscaler", required=True, type=Path, help="realesrgan-ncnn-vulkan.exe")
    ap.add_argument("--scale", type=int, choices=(2,), default=2)
    args = ap.parse_args(argv)
    if not args.upscaler.is_file():
        print(f"ERRO: upscaler não encontrado: {args.upscaler}", file=sys.stderr)
        return 2
    try:
        upscale_dir(args.game, args.dir, args.upscaler, args.scale)
    except RuntimeError as e:
        print(f"ERRO: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
