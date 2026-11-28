from pathlib import Path

from tools import installer


def test_candidate_dirs_order_and_unique():
    base = Path("C:/Downloads/pxhd")
    dirs = installer.candidate_dirs(base, env={"ProgramFiles(x86)": "C:/PF86", "ProgramFiles": "C:/PF86"})
    assert dirs[0] == base
    assert dirs[1] == base.parent
    assert Path("C:/PF86/Gugu Games/Pickup Express") in dirs
    assert len(dirs) == len({str(d).lower() for d in dirs})


def test_find_game_skips_hd_copy(tmp_path, monkeypatch):
    hd = tmp_path / "Pickup Express HD"
    hd.mkdir()
    (hd / "Pickup.exe").write_bytes(b"x")
    monkeypatch.setattr(installer, "candidate_dirs", lambda base: [hd])
    monkeypatch.setattr(installer, "verify_game", lambda p, *a: [])
    assert installer.find_game(tmp_path) is None


def test_find_game_accepts_verified_dir(tmp_path, monkeypatch):
    game = tmp_path / "Pickup Express"
    game.mkdir()
    (game / "Pickup.exe").write_bytes(b"x")
    monkeypatch.setattr(installer, "candidate_dirs", lambda base: [tmp_path / "nada", game])
    monkeypatch.setattr(installer, "verify_game", lambda p, *a: [])
    assert installer.find_game(tmp_path) == game


def test_ps_quote_escapes_single_quotes():
    assert installer.ps_quote("D'Ávila") == "'D''Ávila'"


def test_shortcut_script_has_target_args_and_icon():
    s = installer.shortcut_script(Path("C:/x/a.lnk"), Path("C:/g/Pickup.exe"), "-driver gtDirect3D8",
                                  Path("C:/g"), Path("C:/g/Pickup.exe"))
    assert "CreateShortcut('C:" in s
    assert "$s.Arguments = '-driver gtDirect3D8'" in s
    assert "Pickup.exe,0'" in s
    assert s.endswith("$s.Save()")


def test_shortcuts_force_direct3d8():
    assert all("-driver gtDirect3D8" in a for a in installer.SHORTCUTS.values())
