from PIL import Image

from tools.dev.compare_png import main, mean_abs_diff


def test_identical_is_zero():
    a = Image.new("RGB", (4, 4), (10, 20, 30))
    assert mean_abs_diff(a, a.copy()) == 0.0


def test_black_vs_white_is_255():
    assert mean_abs_diff(Image.new("RGB", (2, 2), (0, 0, 0)), Image.new("RGB", (2, 2), (255, 255, 255))) == 255.0


def test_resizes_second_image():
    a = Image.new("RGB", (4, 4), (50, 50, 50))
    b = Image.new("RGB", (8, 8), (50, 50, 50))
    assert mean_abs_diff(a, b) == 0.0


def test_main_exit_codes(tmp_path):
    p1, p2 = tmp_path / "a.png", tmp_path / "b.png"
    Image.new("RGB", (2, 2), (0, 0, 0)).save(p1)
    Image.new("RGB", (2, 2), (255, 255, 255)).save(p2)
    assert main([str(p1), str(p1)]) == 0
    assert main([str(p1), str(p2)]) == 1
