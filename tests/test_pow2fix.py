from tools import gti, pow2fix
from tests.test_gti import make_file


def test_pads_2d_image_with_transparency(tmp_path):
    path = tmp_path / "Fonts" / "siffror.gti"
    f = make_file(7, 200, 50, 1)
    f.chunks.insert(1, (b"Imag", make_file(3, 200, 50, 1, bytes(1024)).images[0]))
    gti.write(path, f)
    _, _, before = gti.to_rgba(f.image(7))
    assert [c.replace("\\", "/") for c in pow2fix.fix_dir(tmp_path)] == ["Fonts/siffror.gti"]
    new = gti.read(path)
    img = new.image(8)
    assert (img.width, img.height) == (256, 64)
    assert new.image(7) is None and new.image(3).width == 200
    _, _, rgba = gti.to_rgba(img)
    assert rgba[0:3] == before[0:3] and rgba[3] == 255          # conteúdo no canto
    assert rgba[(256 * 63 + 255) * 4 + 3] == 0                    # sobra transparente
    assert pow2fix.fix_dir(tmp_path) == []                         # rodar de novo não muda nada


def test_world_textures_are_left_alone(tmp_path):
    path = tmp_path / "Towns" / "X" / "Textures" / "wall.gti"
    gti.write(path, make_file(7, 200, 50, 1))
    assert pow2fix.fix_dir(tmp_path) == []
    assert gti.read(path).image(7).width == 200


def test_town_carousel_images_are_centered(tmp_path):
    path = tmp_path / "Towns" / "Country" / "Images-express" / "icon256.gti"
    original = make_file(8, 229, 150, 1)
    gti.write(path, original)
    _, _, before = gti.to_rgba(original.image(8))
    pow2fix.fix_dir(tmp_path)
    img = gti.read(path).image(8)
    _, _, rgba = gti.to_rgba(img)
    assert (img.width, img.height) == (256, 256)
    assert rgba[3] == 0                                   # canto vazio
    x, y = (256 - 229) // 2, (256 - 150) // 2
    assert rgba[(y * 256 + x) * 4:(y * 256 + x) * 4 + 4] == before[0:4]  # conteúdo começa no centro
    assert pow2fix.centered(path.relative_to(tmp_path))
