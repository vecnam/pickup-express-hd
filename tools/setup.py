r"""Cria a cópia "Pickup Express HD" a partir da pasta original do jogo.

Uso:
    python tools/setup.py --game "C:\caminho\Pickup Express" [--out PASTA] [--dll CAMINHO] [--resolution LxA]
                          [--upscaler realesrgan-ncnn-vulkan.exe] [--force]

Nunca grava nada na pasta original.
"""
from __future__ import annotations

import argparse
import datetime as dt
import os
import shutil
import stat
import sys
from pathlib import Path

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from tools.patch_exe import patch_exe, primary_resolution, resolution_entries  # noqa: E402
from tools.pe import MACHINE_I386, pe_exports, pe_machine, sha256_file  # noqa: E402
from tools.res_images import make_res_images  # noqa: E402
from tools.pow2fix import fix_dir as fix_pow2_images  # noqa: E402
from tools.upscale import upscale_dir  # noqa: E402
from tools.gti import GtiError  # noqa: E402

REPO = Path(__file__).resolve().parent.parent
DEFAULT_DLL = REPO / "build" / "Release" / "d3d8.dll"
# correções do jogo (crash ao sair da corrida, multiplayer pelo Radmin): tools/netlog
DEFAULT_FIX_DLL = REPO / "build-netlog" / "Release" / "wsock32.dll"
DEFAULT_OUT_NAME = "Pickup Express HD"
SPACE_MARGIN = 50 * 2**20

KNOWN_FILES = {
    "Pickup.exe": "d62ca4f0d9f9c671fa4cd14e65cc665ba6a86658d6614f119d3400652ae6ae61",
    "Cc.dll": "579eb6a3db00fdc7200e7e8350304fa317743871df2eca84fdb9bea97a18cee2",
    "gtDirect3D8.dll": "4ca03220adcc2c5e511ae0975af159efb2d6ed2c966017c4abf226dcb90cd46a",
}

DEFAULT_INI = """\
; PickUp Express HD: configuração do d3d8.dll do mod
[pxhd]
; modo da janela: auto (segue o atalho), fullscreen, borderless ou windowed
window_mode=auto
; antialiasing MSAA: 0, 2, 4 ou 8 (cai para o maior nível suportado pela GPU)
msaa=4
; filtro anisotrópico nas texturas: 0, 2, 4, 8 ou 16
anisotropy=16
; sincronização vertical: 0 (desligado) ou 1 (ligado)
vsync=1
; limite de FPS: 0 (sem limite) ou de 30 a 1000
fps_limit=0
; widescreen: hor_plus (abre a visão para os lados em telas mais largas que 4:3) ou off
widescreen=hor_plus
; HUD dos cantos (velocímetro, relógio, jogadores) na escala da resolução: scale ou off
hud=scale
; efeitos do mod (nitidez, bloom, vibrância, contraste): 0 ou 1, e a tecla que liga e desliga durante o jogo
effects=1
effects_key=F11
; intensidade de cada efeito, de 0 a 100
sharpen=60
bloom=25
vibrance=20
contrast=15
; tecla de screenshot: F1..F12, HOME, END, INSERT, PAUSE ou SCROLL
screenshot_key=F12
; screenshots automáticos, em segundos desde o primeiro device criado (ex.: 5,20,60)
autoshot=
; quanto registrar no pxhd.log: error, info ou debug
log_level=info
; 1 = só a conversão D3D8->D3D9, com todos os recursos do mod desligados
safe_mode=0
"""


class SetupError(Exception):
    """Erro que interrompe o setup com uma mensagem para o usuário."""


def verify_game(game_dir: Path, expected: dict[str, str] = KNOWN_FILES) -> list[str]:
    problems = []
    for name, digest in expected.items():
        path = Path(game_dir) / name
        if not path.is_file():
            problems.append(f"{name}: não encontrado em {game_dir}")
        elif sha256_file(path) != digest:
            problems.append(f"{name}: versão desconhecida (SHA-256 esperado {digest})")
    return problems


def check_paths(game_dir: Path, out_dir: Path) -> None:
    game, out = Path(game_dir).resolve(), Path(out_dir).resolve()
    if game == out:
        raise SetupError("a pasta da cópia não pode ser a própria pasta do jogo")
    if game in out.parents:
        raise SetupError("a pasta da cópia não pode ficar dentro da pasta do jogo")
    if out in game.parents:
        raise SetupError("a pasta do jogo não pode ficar dentro da pasta da cópia")


def folder_size(path: Path) -> int:
    return sum(p.stat().st_size for p in Path(path).rglob("*") if p.is_file())


def check_space(out_dir: Path, needed: int) -> None:
    parent = Path(out_dir).resolve().parent
    if not parent.is_dir():
        raise SetupError(f"a pasta {parent} não existe")
    free = shutil.disk_usage(parent).free
    if Path(out_dir).exists():
        free += folder_size(out_dir)  # vai ser apagada antes da cópia
    if free < needed:
        raise SetupError(f"espaço insuficiente: precisa de {needed // 2**20} MB, tem {free // 2**20} MB")


def _make_writable_and_retry(func, path, _exc):
    os.chmod(path, stat.S_IREAD | stat.S_IWRITE)
    func(path)


def copy_game(game_dir: Path, out_dir: Path) -> None:
    shutil.copytree(game_dir, out_dir)
    for p in Path(out_dir).rglob("*"):
        if p.is_file():
            os.chmod(p, stat.S_IREAD | stat.S_IWRITE)  # os arquivos do CD vêm somente leitura


def install_dll(dll: Path, out_dir: Path) -> str:
    dll = Path(dll)
    if not dll.is_file():
        raise SetupError(f"d3d8.dll não encontrado em {dll} (rode scripts/build.ps1 antes)")
    try:
        machine, exports = pe_machine(dll), pe_exports(dll)
    except ValueError as e:
        raise SetupError(f"{dll}: {e}") from e
    if machine != MACHINE_I386:
        raise SetupError(f"{dll} não é uma DLL de 32 bits")
    if "Direct3DCreate8" not in exports:
        raise SetupError(f"{dll} não exporta Direct3DCreate8")
    target = Path(out_dir) / "d3d8.dll"
    shutil.copyfile(dll, target)
    return sha256_file(target)


def install_fix_dll(fix_dll: Path | None, out_dir: Path) -> str:
    """Instala o wsock32.dll de tools/netlog (correções do jogo). Devolve a linha do relatório."""
    if fix_dll is None:
        return "wsock32.dll (correções): não pedido"
    fix_dll = Path(fix_dll)
    if not fix_dll.is_file():
        return f"wsock32.dll (correções): NÃO instalado, {fix_dll} não existe (compile tools/netlog)"
    try:
        machine, exports = pe_machine(fix_dll), pe_exports(fix_dll)
    except ValueError as e:
        raise SetupError(f"{fix_dll}: {e}") from e
    if machine != MACHINE_I386 or "sendto" not in exports:
        raise SetupError(f"{fix_dll} não é o wsock32.dll de 32 bits do tools/netlog")
    target = Path(out_dir) / "wsock32.dll"
    shutil.copyfile(fix_dll, target)
    return f"wsock32.dll (correções): {fix_dll.resolve()} (SHA-256 {sha256_file(target)})"


def write_ini(out_dir: Path, preserved: bytes | None) -> None:
    path = Path(out_dir) / "pxhd.ini"
    if preserved is not None:
        path.write_bytes(preserved)
    else:
        path.write_text(DEFAULT_INI, encoding="utf-16")  # UTF-16 LE com BOM: o Windows lê os acentos certo


def launcher_text(extra_args: str) -> str:
    lines = [
        "@echo off",
        "rem PickUp Express HD: abre o jogo pelo renderizador Direct3D 8, onde o mod atua",
        'cd /d "%~dp0"',
        f'start "" Pickup.exe -driver gtDirect3D8{extra_args} %*',
    ]
    return "\r\n".join(lines) + "\r\n"


def write_launchers(out_dir: Path) -> list[str]:
    files = {"Jogar.bat": launcher_text(""), "Jogar em janela.bat": launcher_text(" -windowed")}
    for name, text in files.items():
        (Path(out_dir) / name).write_bytes(text.encode("ascii"))
    return list(files)


def parse_resolution(text: str) -> tuple[int, int]:
    w_s, sep, h_s = text.lower().strip().partition("x")
    if not sep:
        raise SetupError(f"resolução inválida '{text}' (use LARGURAxALTURA, ex.: 1920x1080)")
    try:
        w, h = int(w_s), int(h_s)
    except ValueError as e:
        raise SetupError(f"resolução inválida '{text}' (use LARGURAxALTURA, ex.: 1920x1080)") from e
    if w <= 0 or h <= 0:
        raise SetupError(f"resolução inválida '{text}' (use valores positivos)")
    return w, h


def patch_copy_exe(out_dir: Path, entries: list[tuple[int, int]]) -> str:
    exe_path = Path(out_dir) / "Pickup.exe"
    try:
        patched = patch_exe(exe_path.read_bytes(), entries)
    except ValueError as e:
        raise SetupError(f"falha ao patchear Pickup.exe: {e}") from e
    exe_path.write_bytes(patched)
    return sha256_file(exe_path)


def run_setup(game_dir: Path, out_dir: Path, dll: Path, force: bool,
              expected: dict[str, str] = KNOWN_FILES,
              resolution: tuple[int, int] | None = None,
              fix_dll: Path | None = DEFAULT_FIX_DLL,
              upscaler: Path | None = None) -> list[str]:
    """Cria a cópia e devolve as linhas do relatório. Levanta SetupError se algo impedir."""
    game_dir, out_dir = Path(game_dir), Path(out_dir)
    if not game_dir.is_dir():
        raise SetupError(f"pasta do jogo não encontrada: {game_dir}")
    check_paths(game_dir, out_dir)
    problems = verify_game(game_dir, expected)
    if problems:
        raise SetupError("o jogo não é a versão suportada:\n  " + "\n  ".join(problems))
    if out_dir.exists() and not force:
        raise SetupError(f"{out_dir} já existe; use --force para recriar (o pxhd.ini é mantido)")
    check_space(out_dir, folder_size(game_dir) + SPACE_MARGIN)
    res = resolution or primary_resolution()
    try:
        entries = resolution_entries(*res)
    except ValueError as e:
        raise SetupError(str(e)) from e
    preserved_ini = None
    if out_dir.exists():
        ini = out_dir / "pxhd.ini"
        preserved_ini = ini.read_bytes() if ini.is_file() else None
        shutil.rmtree(out_dir, onexc=_make_writable_and_retry)
    copy_game(game_dir, out_dir)
    exe_hash = patch_copy_exe(out_dir, entries)
    try:
        res_line = "imagens do menu de resolução: " + ", ".join(make_res_images(game_dir, out_dir, entries))
    except (GtiError, OSError) as e:
        res_line = f"imagens do menu de resolução: NÃO geradas ({e})"
    pow2_line = f"imagens 2D fora de potência de 2 corrigidas: {len(fix_pow2_images(out_dir))}"
    dll_hash = install_dll(dll, out_dir)
    fix_line = install_fix_dll(fix_dll, out_dir)
    write_ini(out_dir, preserved_ini)
    launchers = write_launchers(out_dir)
    if upscaler is None:
        tex_line = "texturas: originais (sem --upscaler; ver README)"
    elif not Path(upscaler).is_file():
        tex_line = f"texturas: originais ({upscaler} não existe)"
    else:
        try:
            done = upscale_dir(game_dir, out_dir, Path(upscaler))
            ok = sum(1 for r in done if r.startswith("ok"))
            tex_line = f"texturas: {ok} do mundo 3D ampliadas 2x com Real-ESRGAN (detalhes em upscale-report.txt)"
        except RuntimeError as e:
            tex_line = f"texturas: originais (upscale falhou: {e})"
    res_list = ", ".join(f"{w}x{h}" for w, h in entries)
    report = [
        f"PickUp Express HD: setup em {dt.datetime.now():%Y-%m-%d %H:%M:%S}",
        f"jogo: {game_dir.resolve()}",
        f"cópia: {out_dir.resolve()}",
        *(f"conferido {name}: {digest}" for name, digest in expected.items()),
        f"resoluções: {res_list}",
        f"Pickup.exe patcheado (LAA): SHA-256 {exe_hash}",
        f"d3d8.dll: {Path(dll).resolve()} (SHA-256 {dll_hash})",
        fix_line,
        res_line,
        pow2_line,
        tex_line,
        "pxhd.ini: " + ("mantido da instalação anterior" if preserved_ini is not None else "padrão"),
        "atalhos: " + ", ".join(launchers),
    ]
    (out_dir / "setup-report.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
    return report


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Cria a cópia PickUp Express HD sem tocar na pasta original.")
    parser.add_argument("--game", required=True, type=Path, help="pasta do jogo original")
    parser.add_argument("--out", type=Path, help='pasta da cópia (padrão: "Pickup Express HD" ao lado da original)')
    parser.add_argument("--dll", type=Path, default=DEFAULT_DLL, help="d3d8.dll compilado (padrão: build/Release/d3d8.dll)")
    parser.add_argument("--fix-dll", type=Path, default=DEFAULT_FIX_DLL,
                        help="wsock32.dll de correções (padrão: build-netlog/Release/wsock32.dll)")
    parser.add_argument("--upscaler", type=Path, default=os.environ.get("PXHD_UPSCALER") or None,
                        help="realesrgan-ncnn-vulkan.exe para ampliar as texturas 2x (padrão: variável PXHD_UPSCALER)")
    parser.add_argument("--resolution", help="resolução nativa LxA (padrão: monitor principal)")
    parser.add_argument("--force", action="store_true", help="recria a cópia se ela já existir (mantém o pxhd.ini)")
    args = parser.parse_args(argv)
    out_dir = args.out or args.game.resolve().parent / DEFAULT_OUT_NAME
    try:
        res = parse_resolution(args.resolution) if args.resolution is not None else None
        report = run_setup(args.game, out_dir, args.dll, args.force, resolution=res, fix_dll=args.fix_dll,
                           upscaler=Path(args.upscaler) if args.upscaler else None)
    except SetupError as e:
        print(f"ERRO: {e}", file=sys.stderr)
        return 2
    print("\n".join(report))
    print(f"\nPronto. Para jogar: {Path(out_dir) / 'Jogar.bat'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
