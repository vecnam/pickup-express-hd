"""Leitura e escrita das texturas .gti do PickUp Express.

Arquivo: cabeçalho "GtIm" + versão (uint32) e depois blocos com etiqueta de 4 bytes e tamanho uint32.
Os blocos vistos são "CRC0" (4 bytes, um ou mais) e "Imag" (um por versão da imagem). Cada arquivo traz a mesma
imagem em mais de um formato, e o motor carrega o que o renderizador pede:

  formato 3: paletizado, 1 byte por pixel (índice), opaco
  formato 4: paletizado com alfa, 2 bytes por pixel
  formato 7: cores reais, 3 bytes por pixel
  formato 8: cores reais com alfa, 4 bytes por pixel

Imag: formato, largura, altura, entradas de paleta, níveis de mipmap (5 x uint32), a paleta (4 bytes por cor)
e os pixels de cada nível, do maior para o menor.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field
from pathlib import Path

BYTES_PER_PIXEL = {3: 1, 4: 2, 7: 3, 8: 4}


class GtiError(ValueError):
    pass


@dataclass
class Imag:
    fmt: int
    width: int
    height: int
    palette: bytes      # 4 bytes por cor (vazio se não for paletizado)
    levels: list[bytes]  # um bytes por nível de mipmap

    @property
    def bpp(self) -> int:
        return BYTES_PER_PIXEL[self.fmt]

    def body(self) -> bytes:
        head = struct.pack("<5I", self.fmt, self.width, self.height, len(self.palette) // 4, len(self.levels))
        return head + self.palette + b"".join(self.levels)


@dataclass
class GtiFile:
    version: int
    chunks: list[tuple[bytes, object]] = field(default_factory=list)  # (etiqueta, Imag ou bytes), na ordem

    @property
    def images(self) -> list[Imag]:
        return [c for t, c in self.chunks if t == b"Imag"]

    def image(self, fmt: int) -> Imag | None:
        return next((i for i in self.images if i.fmt == fmt), None)

    def replace_image(self, fmt: int, new: Imag) -> None:
        for n, (t, c) in enumerate(self.chunks):
            if t == b"Imag" and c.fmt == fmt:
                self.chunks[n] = (t, new)
                return
        raise GtiError(f"sem imagem no formato {fmt}")


def level_sizes(width: int, height: int, count: int) -> list[tuple[int, int]]:
    out, w, h = [], width, height
    for _ in range(max(count, 1)):
        out.append((w, h))
        w, h = max(w // 2, 1), max(h // 2, 1)
    return out


def parse_imag(body: bytes) -> Imag:
    fmt, w, h, pal_n, mips = struct.unpack_from("<5I", body, 0)
    if fmt not in BYTES_PER_PIXEL:
        raise GtiError(f"formato desconhecido {fmt}")
    pos = 20
    palette = body[pos:pos + 4 * pal_n]
    pos += 4 * pal_n
    levels = []
    for lw, lh in level_sizes(w, h, mips):
        n = lw * lh * BYTES_PER_PIXEL[fmt]
        levels.append(body[pos:pos + n])
        if len(levels[-1]) != n:
            raise GtiError("pixels truncados")
        pos += n
    if pos != len(body):
        raise GtiError(f"Imag com {len(body) - pos} bytes a mais")
    return Imag(fmt, w, h, palette, levels)


def parse(data: bytes) -> GtiFile:
    if data[:4] != b"GtIm":
        raise GtiError("não é um .gti (falta GtIm)")
    f = GtiFile(struct.unpack_from("<I", data, 4)[0])
    pos = 8
    while pos + 8 <= len(data):
        tag = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        body = data[pos + 8:pos + 8 + size]
        if len(body) != size:
            raise GtiError(f"bloco {tag!r} truncado")
        f.chunks.append((tag, parse_imag(body) if tag == b"Imag" else body))
        pos += 8 + size
    if pos != len(data):
        raise GtiError("sobram bytes no fim do arquivo")
    if not f.images:
        raise GtiError("sem bloco Imag")
    return f


def build(f: GtiFile) -> bytes:
    out = b"GtIm" + struct.pack("<I", f.version)
    for tag, c in f.chunks:
        body = c.body() if isinstance(c, Imag) else c
        out += tag + struct.pack("<I", len(body)) + body
    return out


def read(path: str | Path) -> GtiFile:
    return parse(Path(path).read_bytes())


def write(path: str | Path, f: GtiFile) -> None:
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_bytes(build(f))


# Ordem dos canais nos formatos de cores reais (levantada comparando com a versão paletizada).
RGB7 = (0, 1, 2)        # formato 7: R, G, B (conferido no jogo: tinta vermelha gravada em B,G,R saiu azul)
RGBA8 = (2, 1, 0, 3)    # formato 8: B, G, R, A


def to_rgba(img: Imag, level: int = 0) -> tuple[int, int, bytes]:
    """Pixels de um nível em RGBA (4 bytes por pixel)."""
    w, h = level_sizes(img.width, img.height, len(img.levels))[level]
    px = img.levels[level]
    if img.fmt == 3:  # paleta em B, G, R, x
        pal = [img.palette[i * 4:i * 4 + 3][::-1] + b"\xff" for i in range(len(img.palette) // 4)]
        return w, h, b"".join(pal[i] for i in px)
    if img.fmt == 4:
        pal = [img.palette[i * 4:i * 4 + 3][::-1] for i in range(len(img.palette) // 4)]
        return w, h, b"".join(pal[px[k]] + px[k + 1:k + 2] for k in range(0, len(px), 2))
    if img.fmt == 7:
        r, g, b = RGB7
        out = bytearray(w * h * 4)
        out[0::4], out[1::4], out[2::4] = px[r::3], px[g::3], px[b::3]
        out[3::4] = b"\xff" * (w * h)
        return w, h, bytes(out)
    r, g, b, a = RGBA8
    out = bytearray(w * h * 4)
    out[0::4], out[1::4], out[2::4], out[3::4] = px[r::4], px[g::4], px[b::4], px[a::4]
    return w, h, bytes(out)


def from_rgba(fmt: int, w: int, h: int, rgba: bytes) -> bytes:
    """Converte RGBA para os bytes de um nível no formato 7 ou 8."""
    if fmt == 7:
        r, g, b = RGB7
        out = bytearray(w * h * 3)
        out[r::3], out[g::3], out[b::3] = rgba[0::4], rgba[1::4], rgba[2::4]
        return bytes(out)
    if fmt == 8:
        r, g, b, a = RGBA8
        out = bytearray(w * h * 4)
        out[r::4], out[g::4], out[b::4], out[a::4] = rgba[0::4], rgba[1::4], rgba[2::4], rgba[3::4]
        return bytes(out)
    raise GtiError(f"from_rgba só escreve formatos 7 e 8 (pedido {fmt})")
