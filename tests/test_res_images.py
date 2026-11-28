from pathlib import Path

from tools import gti, res_images
from tests.test_gti import make_file


def test_make_res_images_writes_three_labelled_images(tmp_path):
    src, out = tmp_path / "orig", tmp_path / "copy"
    for name in res_images.NAMES:
        f = make_file(7, 229, 150, 1)
        f.chunks.insert(1, (b"Imag", make_file(3, 229, 150, 1, bytes(1024)).images[0]))
        for d in (src, out):
            (d / "Menu").mkdir(parents=True, exist_ok=True)
            gti.write(d / "Menu" / name, f)
    before = (src / "Menu" / res_images.NAMES[0]).read_bytes()
    texts = res_images.make_res_images(src, out, [(1600, 900), (1920, 1080), (2560, 1440)])
    assert texts == ["1600X900", "1920X1080", "2560X1440"]
    assert (src / "Menu" / res_images.NAMES[0]).read_bytes() == before
    for name in res_images.NAMES:
        new = gti.read(out / "Menu" / name)
        assert new.image(7).width == 229 and new.image(3) is not None
        assert gti.build(new) != before
