"""Patch da tabela de resoluções e da flag Large Address Aware no Pickup.exe da cópia."""
from __future__ import annotations

import ctypes
import struct
from typing import Sequence

TABLE_OFFSET = 0x3D8A8
ORIGINAL_TABLE = ((320, 240), (640, 480), (800, 600))
STANDARD_RESOLUTIONS = ((1280, 720), (1600, 900), (1920, 1080), (2560, 1440), (3840, 2160))
FALLBACK_RESOLUTIONS = ((640, 480), (800, 600), (320, 240))
LAA_FLAG = 0x0020  # IMAGE_FILE_LARGE_ADDRESS_AWARE


def resolution_entries(native_w: int, native_h: int) -> list[tuple[int, int]]:
    """Devolve as 3 entradas da tabela de resoluções, com a nativa por último."""
    if native_w <= 0 or native_h <= 0:
        raise ValueError(f"resolução inválida: {native_w}x{native_h}")
    native = (int(native_w), int(native_h))
    fitting = [
        res for res in STANDARD_RESOLUTIONS
        if res[0] <= native[0] and res[1] <= native[1] and res != native
    ]
    chosen = fitting[-2:]
    if len(chosen) < 2:
        fallbacks = [
            res for res in FALLBACK_RESOLUTIONS
            if res[0] <= native[0] and res[1] <= native[1] and res != native and res not in chosen
        ]
        chosen = sorted(chosen + fallbacks[:2 - len(chosen)])
    return [*chosen, native]


def _pe_header_offset(data: bytes) -> int:
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError("não é um arquivo PE (falta o cabeçalho MZ)")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if pe + 24 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("não é um arquivo PE (falta a assinatura PE)")
    return pe


def patch_exe(data: bytes, entries: Sequence[tuple[int, int]]) -> bytes:
    """Confere a tabela original e grava as 3 resoluções novas mais a flag LAA."""
    if len(entries) != 3:
        raise ValueError(f"esperadas 3 resoluções, recebeu {len(entries)}")
    flat: list[int] = []
    for w, h in entries:
        if w <= 0 or h <= 0 or w > 0xFFFFFFFF or h > 0xFFFFFFFF:
            raise ValueError(f"resolução inválida na tabela: {w}x{h}")
        flat.extend((int(w), int(h)))

    pe = _pe_header_offset(data)
    if len(data) < TABLE_OFFSET + 24:
        raise ValueError("Pickup.exe menor que o esperado (sem espaço para a tabela de resoluções)")

    current = struct.unpack_from("<6I", data, TABLE_OFFSET)
    expected = tuple(v for pair in ORIGINAL_TABLE for v in pair)
    if current != expected:
        raise ValueError(f"tabela de resoluções inesperada no exe: {current}")

    out = bytearray(data)
    struct.pack_into("<6I", out, TABLE_OFFSET, *flat)
    chars_offset = pe + 22
    chars = struct.unpack_from("<H", out, chars_offset)[0]
    struct.pack_into("<H", out, chars_offset, chars | LAA_FLAG)
    return bytes(out)


def primary_resolution() -> tuple[int, int]:
    """Lê a resolução do monitor principal com o processo em modo DPI-aware."""
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    try:
        user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))  # PER_MONITOR_AWARE_V2
    except AttributeError:
        try:
            user32.SetProcessDPIAware()
        except AttributeError:
            pass
    w = int(user32.GetSystemMetrics(0))
    h = int(user32.GetSystemMetrics(1))
    if w <= 0 or h <= 0:
        raise RuntimeError(f"resolução inválida reportada pelo Windows: {w}x{h}")
    return w, h
