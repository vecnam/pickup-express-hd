"""Gera as imagens do menu Configurações > Resolução com as resoluções que o setup gravou no exe da cópia.

O jogo mostra Menu/res_320x240.gti, res_640x480.gti e res_800x600.gti (nomes fixos) para as três entradas da tabela.
A base é a imagem de 800x600 (a mais nítida): a faixa de baixo, onde fica o texto, é escurecida e recebe o texto
novo no mesmo estilo (letras brancas, inclinadas, com contorno preto). Só a versão em cores reais (formato 7, a que
o Direct3D 8 usa) é trocada.
"""
from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from tools import gti

NAMES = ("res_320x240.gti", "res_640x480.gti", "res_800x600.gti")
BASE = "res_800x600.gti"
FONT_CANDIDATES = ("ariblk.ttf", "arialbd.ttf", "impact.ttf")
BAND_TOP = 112  # a faixa do texto começa aqui (imagens de 229x150)


def _font(size: int) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    fonts = Path("C:/Windows/Fonts")
    for name in FONT_CANDIDATES:
        p = fonts / name
        if p.is_file():
            return ImageFont.truetype(str(p), size)
    return ImageFont.load_default()


def label_image(base: Image.Image, text: str) -> Image.Image:
    img = base.convert("RGBA").copy()
    w, h = img.size
    shade = Image.new("RGBA", (w, h - BAND_TOP), (0, 0, 0, 0))
    grad = ImageDraw.Draw(shade)
    for y in range(h - BAND_TOP):  # escurece de cima (transparente) para baixo (quase preto)
        grad.line([(0, y), (w, y)], fill=(0, 0, 0, min(235, 60 + y * 9)))
    img.alpha_composite(shade, (0, BAND_TOP))
    # texto num quadro maior, inclinado (itálico) e colado na faixa
    size = 30
    while size > 10:
        font = _font(size)
        box = font.getbbox(text, stroke_width=2)
        if box[2] - box[0] <= w - 18:
            break
        size -= 1
    tw, th = box[2] - box[0], box[3] - box[1]
    layer = Image.new("RGBA", (tw + 20, th + 12), (0, 0, 0, 0))
    ImageDraw.Draw(layer).text((10 - box[0], 6 - box[1]), text, font=font, fill=(255, 255, 255, 255),
                               stroke_width=2, stroke_fill=(0, 0, 0, 255))
    shear = 0.22
    layer = layer.transform(layer.size, Image.Transform.AFFINE, (1, shear, -shear * layer.height / 2, 0, 1, 0),
                            Image.Resampling.BICUBIC)
    x = (w - layer.width) // 2
    y = h - layer.height - 1
    img.alpha_composite(layer, (max(x, 0), max(y, 0)))
    return img


def make_res_images(source_dir: Path, out_dir: Path, entries: list[tuple[int, int]]) -> list[str]:
    """Grava em out_dir/Menu as três imagens com o texto das entries. Devolve os textos usados."""
    source_dir, out_dir = Path(source_dir), Path(out_dir)
    base_file = gti.read(source_dir / "Menu" / BASE)
    base_img = base_file.image(7)
    if base_img is None:
        raise gti.GtiError(f"{BASE} sem versão em cores reais")
    bw, bh, rgba = gti.to_rgba(base_img)
    base = Image.frombytes("RGBA", (bw, bh), rgba)
    texts = []
    for name, (rw, rh) in zip(NAMES, entries):
        text = f"{rw}X{rh}"
        texts.append(text)
        f = gti.read(source_dir / "Menu" / name)
        target = f.image(7)
        img = label_image(base, text).resize((target.width, target.height), Image.Resampling.LANCZOS)
        levels = [gti.from_rgba(7, lw, lh, img.resize((lw, lh), Image.Resampling.LANCZOS).tobytes())
                  for lw, lh in gti.level_sizes(target.width, target.height, len(target.levels))]
        f.replace_image(7, gti.Imag(7, target.width, target.height, b"", levels))
        gti.write(out_dir / "Menu" / name, f)
    return texts
