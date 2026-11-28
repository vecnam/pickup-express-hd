import struct

import pytest

from tools import gti


def make_file(fmt=7, w=8, h=4, mips=2, palette=b""):
    levels = []
    for lw, lh in gti.level_sizes(w, h, mips):
        levels.append(bytes((i * 7) % 256 for i in range(lw * lh * gti.BYTES_PER_PIXEL[fmt])))
    f = gti.GtiFile(4, [(b"CRC0", struct.pack("<I", 0x1234)), (b"Imag", gti.Imag(fmt, w, h, palette, levels))])
    return f


def test_roundtrip_bytes():
    pal = bytes(range(256)) * 4
    f = make_file(3, 8, 8, 3, pal)
    f.chunks.append((b"Imag", make_file(7, 8, 8, 3).images[0]))
    data = gti.build(f)
    again = gti.parse(data)
    assert gti.build(again) == data
    assert [i.fmt for i in again.images] == [3, 7]


def test_rejects_truncated():
    data = gti.build(make_file())
    with pytest.raises(gti.GtiError):
        gti.parse(data[:-3])
    with pytest.raises(gti.GtiError):
        gti.parse(b"XXXX" + data[4:])


@pytest.mark.parametrize("fmt", [7, 8])
def test_rgba_conversion_roundtrip(fmt):
    w, h = 3, 2
    rgba = bytes([10, 20, 30, 200, 40, 50, 60, 255, 70, 80, 90, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12])
    raw = gti.from_rgba(fmt, w, h, rgba)
    img = gti.Imag(fmt, w, h, b"", [raw])
    _, _, back = gti.to_rgba(img)
    if fmt == 8:
        assert back == rgba
    else:  # formato 7 não tem alfa
        assert back[0::4] == rgba[0::4] and back[1::4] == rgba[1::4] and back[2::4] == rgba[2::4]
        assert set(back[3::4]) == {255}


def test_channel_orders_found_in_game():
    # formato 7 grava R, G, B; formato 8 grava B, G, R, A (conferido no jogo)
    assert gti.from_rgba(7, 1, 1, bytes([1, 2, 3, 4])) == bytes([1, 2, 3])
    assert gti.from_rgba(8, 1, 1, bytes([1, 2, 3, 4])) == bytes([3, 2, 1, 4])


def test_palette_is_bgr():
    pal = bytes([30, 20, 10, 0]) + bytes(4 * 255)
    img = gti.Imag(3, 1, 1, pal, [bytes([0])])
    assert gti.to_rgba(img)[2] == bytes([10, 20, 30, 255])


def test_replace_image_and_level_sizes():
    f = make_file(7, 8, 4, 3)
    new = make_file(7, 16, 8, 3).images[0]
    f.replace_image(7, new)
    assert f.image(7).width == 16
    assert gti.level_sizes(16, 8, 5) == [(16, 8), (8, 4), (4, 2), (2, 1), (1, 1)]
    with pytest.raises(gti.GtiError):
        f.replace_image(8, new)
