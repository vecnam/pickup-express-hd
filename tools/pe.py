"""Leitura mínima de arquivos PE (exe/dll do Windows) e hash."""
from __future__ import annotations

import hashlib
import struct
from pathlib import Path

MACHINE_I386 = 0x14C


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def _headers(data: bytes):
    if data[:2] != b"MZ":
        raise ValueError("não é um arquivo PE (falta o cabeçalho MZ)")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("não é um arquivo PE (falta a assinatura PE)")
    machine, nsec = struct.unpack_from("<HH", data, pe + 4)
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    sections = []
    o = opt + opt_size
    for _ in range(nsec):
        vsize, va, rsize, raw = struct.unpack_from("<IIII", data, o + 8)
        sections.append((va, max(vsize, rsize), raw))
        o += 40
    return machine, opt, sections


def pe_machine(path: Path) -> int:
    return _headers(Path(path).read_bytes())[0]


def pe_exports(path: Path) -> list[str]:
    data = Path(path).read_bytes()
    _, opt, sections = _headers(data)
    magic = struct.unpack_from("<H", data, opt)[0]
    export_dir = opt + (96 if magic == 0x10B else 112)  # PE32 ou PE32+
    export_rva = struct.unpack_from("<I", data, export_dir)[0]
    if not export_rva:
        return []

    def rva_to_offset(rva: int) -> int:
        for va, size, raw in sections:
            if va <= rva < va + size:
                return raw + rva - va
        raise ValueError(f"RVA fora das seções: {rva:#x}")

    e = rva_to_offset(export_rva)
    count = struct.unpack_from("<I", data, e + 24)[0]
    names = rva_to_offset(struct.unpack_from("<I", data, e + 32)[0])
    out = []
    for i in range(count):
        n = rva_to_offset(struct.unpack_from("<I", data, names + 4 * i)[0])
        out.append(data[n:data.index(b"\0", n)].decode("ascii"))
    return out
