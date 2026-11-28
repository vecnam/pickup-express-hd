"""Corrige as imagens 2D com tamanho fora de potência de 2 (prévias do menu repetidas, dígitos do relógio
com pedaços de outros caracteres).

O motor (Cc.dll) estica a imagem para a potência de 2 ao subir a textura, mas calcula as coordenadas como se ela
tivesse sobra: uma prévia de 229x150 aparece repetida 256/229 x 256/150 vezes, e cada dígito da fonte do relógio
(200x50) pega pedaços dos vizinhos. Isso acontece também no jogo original, com o Direct3D 8 do Windows.

A correção é nos dados da cópia: a versão em cores reais da imagem vira formato 8 (com alfa), completada até a
potência de 2 com área transparente. Assim não há o que esticar e as coordenadas em pixels continuam valendo.
O conteúdo fica no canto de cima à esquerda, exceto nas imagens que o jogo desenha centralizadas (o carrossel de
cidades, Towns/*/Images-*/icon256.gti), em que a sobra é distribuída em volta (conferido nas telas do jogo).
Texturas do mundo 3D ficam de fora (lá o motor estica certo e as coordenadas dos modelos são normalizadas).
"""
from __future__ import annotations

from pathlib import Path

from PIL import Image

from tools import gti
from tools.upscale import world_textures


def is_pow2(v: int) -> bool:
    return v > 0 and v & (v - 1) == 0


def next_pow2(v: int) -> int:
    p = 1
    while p < v:
        p <<= 1
    return p


def centered(rel: Path) -> bool:
    parts = [p.lower() for p in rel.parts]
    return len(parts) >= 4 and parts[0] == "towns" and parts[2].startswith("images-") and parts[3] == "icon256.gti"


def padded(img: gti.Imag, center: bool = False) -> gti.Imag:
    w, h, rgba = gti.to_rgba(img)
    W, H = next_pow2(w), next_pow2(h)
    canvas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    canvas.paste(Image.frombytes("RGBA", (w, h), rgba), ((W - w) // 2, (H - h) // 2) if center else (0, 0))
    levels = []
    for lw, lh in gti.level_sizes(W, H, len(img.levels)):
        lvl = canvas if (lw, lh) == (W, H) else canvas.resize((lw, lh), Image.Resampling.LANCZOS)
        levels.append(gti.from_rgba(8, lw, lh, lvl.tobytes()))
    return gti.Imag(8, W, H, b"", levels)


def fix_file(path: Path, center: bool = False) -> bool:
    """Completa a imagem em cores reais de um .gti até a potência de 2. Devolve True se mudou algo."""
    f = gti.read(path)
    img = f.image(8) or f.image(7)
    if img is None or (is_pow2(img.width) and is_pow2(img.height)):
        return False
    new = padded(img, center)
    f.chunks = [(t, new if (t == b"Imag" and c is img) else c) for t, c in f.chunks]
    gti.write(path, f)
    return True


def fix_dir(out_dir: Path) -> list[str]:
    """Corrige, na cópia, todas as imagens 2D fora de potência de 2. Devolve os caminhos alterados."""
    out_dir = Path(out_dir)
    world = set(world_textures(out_dir))
    changed = []
    for p in sorted(out_dir.rglob("*.gti")):
        if p in world:
            continue
        try:
            if fix_file(p, centered(p.relative_to(out_dir))):
                changed.append(str(p.relative_to(out_dir)))
        except gti.GtiError:
            continue
    return changed
