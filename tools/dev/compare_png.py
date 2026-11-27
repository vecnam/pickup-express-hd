"""Diz se duas imagens são praticamente iguais (diferença média por canal, de 0 a 255).

Uso: python tools/dev/compare_png.py A.png B.png [--max 2.0]
Se os tamanhos forem diferentes, B é redimensionada para o tamanho de A.
"""
from __future__ import annotations

import argparse
import sys

from PIL import Image, ImageChops, ImageStat


def mean_abs_diff(a: Image.Image, b: Image.Image) -> float:
    a, b = a.convert("RGB"), b.convert("RGB")
    if b.size != a.size:
        b = b.resize(a.size, Image.Resampling.BILINEAR)
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Compara duas imagens.")
    parser.add_argument("a")
    parser.add_argument("b")
    parser.add_argument("--max", type=float, default=2.0, help="diferença média máxima aceita (padrão 2.0)")
    args = parser.parse_args(argv)
    with Image.open(args.a) as a, Image.open(args.b) as b:
        diff = mean_abs_diff(a, b)
    same = diff <= args.max
    print(f"diferença média {diff:.2f} (limite {args.max}): {'IGUAIS' if same else 'DIFERENTES'}")
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
