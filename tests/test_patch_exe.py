import struct

import pytest

from tools.patch_exe import (
    LAA_FLAG,
    ORIGINAL_TABLE,
    TABLE_OFFSET,
    patch_exe,
    primary_resolution,
    resolution_entries,
)


def make_fake_exe(
    table: tuple[tuple[int, int], ...] = ORIGINAL_TABLE,
    characteristics: int = 0x010F,
    e_lfanew: int = 0x80,
) -> bytes:
    buf = bytearray(TABLE_OFFSET + 24)
    buf[0:2] = b"MZ"
    struct.pack_into("<I", buf, 0x3C, e_lfanew)
    buf[e_lfanew:e_lfanew + 4] = b"PE\0\0"
    struct.pack_into("<H", buf, e_lfanew + 22, characteristics)
    flat = [v for pair in table for v in pair]
    struct.pack_into("<6I", buf, TABLE_OFFSET, *flat)
    return bytes(buf)


@pytest.mark.parametrize(
    ("native", "expected"),
    [
        ((1920, 1080), [(1280, 720), (1600, 900), (1920, 1080)]),
        ((2560, 1440), [(1600, 900), (1920, 1080), (2560, 1440)]),
        ((3440, 1440), [(1920, 1080), (2560, 1440), (3440, 1440)]),
        ((1366, 768), [(640, 480), (1280, 720), (1366, 768)]),
        ((1280, 720), [(640, 480), (800, 600), (1280, 720)]),
    ],
)
def test_resolution_entries(native, expected):
    assert resolution_entries(*native) == expected


def test_patch_exe_writes_table_and_laa():
    data = make_fake_exe()
    entries = [(1600, 900), (1920, 1080), (2560, 1440)]
    patched = patch_exe(data, entries)

    assert len(patched) == len(data)
    got_table = struct.unpack_from("<6I", patched, TABLE_OFFSET)
    assert got_table == (1600, 900, 1920, 1080, 2560, 1440)
    chars = struct.unpack_from("<H", patched, 0x80 + 22)[0]
    assert chars & LAA_FLAG
    assert chars == (0x010F | LAA_FLAG)


def test_patch_exe_rejects_non_original_table():
    bad_table = ((640, 480), (800, 600), (1024, 768))
    data = make_fake_exe(table=bad_table)
    with pytest.raises(ValueError, match="tabela"):
        patch_exe(data, [(1280, 720), (1600, 900), (1920, 1080)])


def test_patch_exe_rejects_invalid_pe():
    with pytest.raises(ValueError):
        patch_exe(b"not a pe" * 100, [(1280, 720), (1600, 900), (1920, 1080)])


def test_primary_resolution_returns_positive_pair():
    w, h = primary_resolution()
    assert w > 0 and h > 0
