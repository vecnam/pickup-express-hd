import hashlib
import os
import stat
import struct
from pathlib import Path

import pytest

from tools import setup as hd
from tools.patch_exe import LAA_FLAG, ORIGINAL_TABLE, TABLE_OFFSET

SYS_D3D8 = Path(r"C:\Windows\SysWOW64\d3d8.dll")  # DLL 32 bits que exporta Direct3DCreate8
needs_sys_dll = pytest.mark.skipif(not SYS_D3D8.exists(), reason="precisa do Windows 64 bits")
GAME = os.environ.get("PXHD_GAME_DIR")


def make_fake_pe_exe() -> bytes:
    buf = bytearray(TABLE_OFFSET + 24)
    buf[0:2] = b"MZ"
    struct.pack_into("<I", buf, 0x3C, 0x80)
    buf[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", buf, 0x80 + 22, 0x010F)
    struct.pack_into("<6I", buf, TABLE_OFFSET, *(v for pair in ORIGINAL_TABLE for v in pair))
    return bytes(buf)


def make_game(root: Path) -> tuple[Path, dict[str, str]]:
    game = root / "Pickup Express"
    (game / "Menu").mkdir(parents=True)
    files = {"Pickup.exe": make_fake_pe_exe(), "Cc.dll": b"cc", "gtDirect3D8.dll": b"gt"}
    for name, data in files.items():
        (game / name).write_bytes(data)
    (game / "Menu" / "back.gti").write_bytes(b"gti")
    for p in game.rglob("*"):
        if p.is_file():
            os.chmod(p, stat.S_IREAD)  # como no CD: somente leitura
    return game, {n: hashlib.sha256(d).hexdigest() for n, d in files.items()}


def test_verify_game_ok(tmp_path):
    game, expected = make_game(tmp_path)
    assert hd.verify_game(game, expected) == []


def test_verify_game_reports_wrong_hash_and_missing(tmp_path):
    game, expected = make_game(tmp_path)
    expected = {**expected, "Cc.dll": "0" * 64, "Falta.dll": "1" * 64}
    problems = hd.verify_game(game, expected)
    assert len(problems) == 2
    assert any("Cc.dll" in p for p in problems)
    assert any("Falta.dll" in p for p in problems)


@pytest.mark.parametrize("rel", [".", "sub"])
def test_check_paths_rejects_output_inside_game(tmp_path, rel):
    game = tmp_path / "jogo"
    game.mkdir()
    with pytest.raises(hd.SetupError):
        hd.check_paths(game, game / rel)


def test_check_paths_rejects_game_inside_output(tmp_path):
    game = tmp_path / "saida" / "jogo"
    game.mkdir(parents=True)
    with pytest.raises(hd.SetupError):
        hd.check_paths(game, tmp_path / "saida")


def test_launcher_text_uses_d3d8_driver_and_crlf():
    text = hd.launcher_text(" -windowed")
    assert "start \"\" Pickup.exe -driver gtDirect3D8 -windowed %*" in text
    assert text.endswith("\r\n")
    assert "\n" not in text.replace("\r\n", "")


def test_install_dll_rejects_non_pe(tmp_path):
    fake = tmp_path / "d3d8.dll"
    fake.write_bytes(b"x" * 100)
    out = tmp_path / "out"
    out.mkdir()
    with pytest.raises(hd.SetupError):
        hd.install_dll(fake, out)


@needs_sys_dll
def test_run_setup_creates_copy_and_never_touches_game(tmp_path):
    game, expected = make_game(tmp_path)
    before = {p: p.stat().st_mtime_ns for p in game.rglob("*")}
    out = tmp_path / "Pickup Express HD"
    report = hd.run_setup(game, out, SYS_D3D8, force=False, expected=expected, resolution=(1920, 1080))
    assert {p: p.stat().st_mtime_ns for p in game.rglob("*")} == before
    assert (out / "Menu" / "back.gti").read_bytes() == b"gti"
    assert os.access(out / "Pickup.exe", os.W_OK)
    patched = (out / "Pickup.exe").read_bytes()
    assert struct.unpack_from("<6I", patched, TABLE_OFFSET) == (1280, 720, 1600, 900, 1920, 1080)
    assert struct.unpack_from("<H", patched, 0x80 + 22)[0] & LAA_FLAG
    assert (out / "d3d8.dll").read_bytes() == SYS_D3D8.read_bytes()
    ini = (out / "pxhd.ini").read_bytes()
    assert ini[:2] == b"\xff\xfe"
    ini_text = ini.decode("utf-16")
    for expected_line in ("window_mode=auto", "msaa=4", "anisotropy=16", "vsync=1", "fps_limit=0", "screenshot_key=F12"):
        assert expected_line in ini_text
    assert (out / "Jogar.bat").is_file() and (out / "Jogar em janela.bat").is_file()
    assert (out / "setup-report.txt").is_file()
    assert any("d3d8.dll" in line for line in report)
    assert any("1920x1080" in line for line in report)
    assert any("LAA" in line for line in report)


@needs_sys_dll
def test_run_setup_requires_force_and_keeps_ini(tmp_path):
    game, expected = make_game(tmp_path)
    out = tmp_path / "Pickup Express HD"
    hd.run_setup(game, out, SYS_D3D8, force=False, expected=expected)
    (out / "pxhd.ini").write_text("[pxhd]\nautoshot=5\n", encoding="utf-16")
    with pytest.raises(hd.SetupError):
        hd.run_setup(game, out, SYS_D3D8, force=False, expected=expected)
    hd.run_setup(game, out, SYS_D3D8, force=True, expected=expected)
    assert "autoshot=5" in (out / "pxhd.ini").read_text(encoding="utf-16")


def test_main_reports_error_with_exit_code_2(tmp_path, capsys):
    code = hd.main(["--game", str(tmp_path / "nao-existe"), "--out", str(tmp_path / "out")])
    assert code == 2
    assert "pasta do jogo não encontrada" in capsys.readouterr().err


def test_main_rejects_bad_resolution(tmp_path, capsys):
    code = hd.main(["--game", str(tmp_path), "--resolution", "1920"])
    assert code == 2
    assert "resolução" in capsys.readouterr().err


@pytest.mark.skipif(not GAME, reason="defina PXHD_GAME_DIR com a pasta do jogo original")
def test_real_game_is_supported_version():
    assert hd.verify_game(Path(GAME)) == []


@needs_sys_dll
@pytest.mark.skipif(not GAME, reason="defina PXHD_GAME_DIR com a pasta do jogo original")
def test_real_game_setup_patches_exe_and_laa(tmp_path):
    game = Path(GAME)
    out = tmp_path / "Pickup Express HD"
    hd.run_setup(game, out, SYS_D3D8, force=False, resolution=(2560, 1440))
    patched = (out / "Pickup.exe").read_bytes()
    assert struct.unpack_from("<6I", patched, TABLE_OFFSET) == (1600, 900, 1920, 1080, 2560, 1440)
    pe = struct.unpack_from("<I", patched, 0x3C)[0]
    assert struct.unpack_from("<H", patched, pe + 22)[0] & LAA_FLAG
    assert hd.verify_game(game) == []


def test_install_fix_dll_reports_missing_file(tmp_path):
    line = hd.install_fix_dll(tmp_path / "nao_existe.dll", tmp_path)
    assert "NÃO instalado" in line
    assert not (tmp_path / "wsock32.dll").exists()


def test_install_fix_dll_rejects_wrong_dll(tmp_path):
    with pytest.raises(hd.SetupError):
        hd.install_fix_dll(SYS_D3D8, tmp_path)  # 32 bits, mas não é o wsock32 do tools/netlog


@pytest.mark.skipif(not hd.DEFAULT_FIX_DLL.is_file(), reason="tools/netlog não compilado")
def test_install_fix_dll_copies_built_dll(tmp_path):
    line = hd.install_fix_dll(hd.DEFAULT_FIX_DLL, tmp_path)
    assert (tmp_path / "wsock32.dll").read_bytes() == hd.DEFAULT_FIX_DLL.read_bytes()
    assert "SHA-256" in line
