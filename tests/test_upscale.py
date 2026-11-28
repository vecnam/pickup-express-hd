from pathlib import Path

from PIL import Image

from tools import gti, upscale
from tests.test_gti import make_file


def write(path: Path, f: gti.GtiFile) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    gti.write(path, f)
    return path


def test_world_textures_selects_only_3d_folders(tmp_path):
    for rel in ["Towns/Country/Textures/a.gti", "Towns/Docks/textures/b.gti", "Vehicles/Cars/c.gti",
                "Packages/p/d.gti", "Posters/s.gti", "Sponsors/x.gti", "Menu/e.gti", "Fonts/f.gti", "Towns/Country/Images-bomb/g.gti", "Characters/h.gti"]:
        write(tmp_path / rel, make_file())
    got = sorted(str(p.relative_to(tmp_path)).replace("\\", "/") for p in upscale.world_textures(tmp_path))
    assert got == ["Packages/p/d.gti", "Posters/s.gti", "Towns/Country/Textures/a.gti", "Towns/Docks/textures/b.gti",
                   "Vehicles/Cars/c.gti"]


def fake_upscaler(exe, src_dir, dst_dir):
    for p in Path(src_dir).glob("*.png"):
        im = Image.open(p)
        im.resize((im.width * 4, im.height * 4), Image.Resampling.NEAREST).save(Path(dst_dir) / p.name)


def test_upscale_dir_doubles_truecolor_and_keeps_original(tmp_path, monkeypatch):
    src, out = tmp_path / "orig", tmp_path / "copy"
    f = make_file(8, 32, 16, 3)
    f.chunks.insert(1, (b"Imag", make_file(4, 32, 16, 3, bytes(1024)).images[0]))
    original = write(src / "Towns/X/Textures/t.gti", f).read_bytes()
    write(out / "Towns/X/Textures/t.gti", gti.parse(original))
    monkeypatch.setattr(upscale, "run_upscaler", fake_upscaler)
    report = upscale.upscale_dir(src, out, Path("fake.exe"), log=lambda *_: None)
    assert [r.replace("\\", "/") for r in report] == ["ok\tTowns/X/Textures/t.gti"]
    assert (src / "Towns/X/Textures/t.gti").read_bytes() == original  # a original não muda
    done = gti.read(out / "Towns/X/Textures/t.gti")
    big = done.image(8)
    assert (big.width, big.height, len(big.levels)) == (64, 32, 3)
    assert done.image(4).width == 32  # a paletizada fica como está
    assert (out / "upscale-report.txt").is_file()


def test_upscale_refuses_same_folder(tmp_path):
    import pytest
    with pytest.raises(RuntimeError):
        upscale.upscale_dir(tmp_path, tmp_path, Path("x.exe"), log=lambda *_: None)


def test_wrap_pad_copies_opposite_side():
    import numpy as np
    a = np.arange(16, dtype=np.uint8).reshape(4, 4, 1)
    p = upscale.wrap_pad(a, 1)
    assert p.shape == (6, 6, 1)
    assert p[0, 1, 0] == a[3, 0, 0] and p[1, 0, 0] == a[0, 3, 0]


def test_tiny_textures_skip_the_upscaler(tmp_path, monkeypatch):
    src, out = tmp_path / "orig", tmp_path / "copy"
    write(src / "Towns/X/Textures/tiny.gti", make_file(7, 2, 32, 1))
    calls = []
    monkeypatch.setattr(upscale, "run_upscaler", lambda *a: calls.append(a))
    report = upscale.upscale_dir(src, out, Path("fake.exe"), log=lambda *_: None)
    assert report[0].startswith("ok") and "Lanczos" in report[0]
    assert gti.read(out / "Towns/X/Textures/tiny.gti").image(7).width == 4
