r"""Instalador do PickUp Express HD para quem não programa (vira "Instalar PickUp Express HD.exe" com o PyInstaller).

Faz o mesmo que tools/setup.py, sem linha de comando:
  1. acha a pasta do jogo (ao lado do instalador, nos lugares comuns ou perguntando numa janela);
  2. cria a cópia "Pickup Express HD" ao lado dela, com o d3d8.dll e o wsock32.dll que vêm dentro do .exe;
  3. amplia as texturas 2x se houver um realesrgan-ncnn-vulkan.exe ao lado do instalador (opcional);
  4. cria os atalhos "PickUp Express HD" na Área de Trabalho e no menu Iniciar, com o ícone do jogo.

A pasta original do jogo nunca é alterada.
"""
from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from tools.setup import DEFAULT_OUT_NAME, KNOWN_FILES, SetupError, run_setup, verify_game  # noqa: E402

TITLE = "PickUp Express HD"
SHORTCUTS = {  # nome do atalho -> argumentos do Pickup.exe
    "PickUp Express HD": "-driver gtDirect3D8",
    "PickUp Express HD (janela)": "-driver gtDirect3D8 -windowed",
}
UPSCALER_NAME = "realesrgan-ncnn-vulkan.exe"


def here() -> Path:
    """Pasta onde está o instalador (o .exe, ou este arquivo quando roda pelo Python)."""
    return Path(sys.executable if getattr(sys, "frozen", False) else __file__).resolve().parent


def payload_dir() -> Path:
    """DLLs do mod: dentro do .exe (PyInstaller) ou as compiladas no repositório."""
    if getattr(sys, "frozen", False):
        return Path(getattr(sys, "_MEIPASS")) / "payload"
    repo = Path(__file__).resolve().parent.parent
    return repo / "build" / "Release"


def fix_dll_path() -> Path:
    if getattr(sys, "frozen", False):
        return payload_dir() / "wsock32.dll"
    return Path(__file__).resolve().parent.parent / "build-netlog" / "Release" / "wsock32.dll"


def candidate_dirs(base: Path, env: dict[str, str] | None = None) -> list[Path]:
    """Lugares onde o jogo costuma estar, na ordem em que são testados."""
    env = os.environ if env is None else env
    out = [base, base.parent, base / "Pickup Express", base.parent / "Pickup Express"]
    for var in ("ProgramFiles(x86)", "ProgramFiles"):
        root = env.get(var)
        if root:
            out += [Path(root) / "Gugu Games" / "Pickup Express", Path(root) / "Pickup Express"]
    out += [Path("C:/Jogos/Pickup Express"), Path("C:/Games/Pickup Express"), Path("C:/Pickup Express")]
    seen, unique = set(), []
    for p in out:
        key = str(p).lower()
        if key not in seen:
            seen.add(key)
            unique.append(p)
    return unique


def is_game_dir(path: Path) -> bool:
    return (Path(path) / "Pickup.exe").is_file() and not verify_game(path)


def find_game(base: Path) -> Path | None:
    for p in candidate_dirs(base):
        if p.name.lower() != DEFAULT_OUT_NAME.lower() and is_game_dir(p):
            return p
    return None


def ask_game_dir() -> Path | None:
    """Janela de escolher pasta. Devolve None se a pessoa cancelar."""
    try:
        import tkinter
        from tkinter import filedialog
    except ImportError:
        typed = input("Digite a pasta do jogo (onde está o Pickup.exe): ").strip().strip('"')
        return Path(typed) if typed else None
    root = tkinter.Tk()
    root.withdraw()
    root.attributes("-topmost", True)
    chosen = filedialog.askdirectory(title="Escolha a pasta do PickUp Express (onde está o Pickup.exe)")
    root.destroy()
    return Path(chosen) if chosen else None


def ps_quote(text: str) -> str:
    """Texto entre aspas simples do PowerShell."""
    return "'" + str(text).replace("'", "''") + "'"


def shortcut_script(link: Path, target: Path, args: str, workdir: Path, icon: Path) -> str:
    return (
        "$s = (New-Object -ComObject WScript.Shell).CreateShortcut(" + ps_quote(link) + "); "
        "$s.TargetPath = " + ps_quote(target) + "; "
        "$s.Arguments = " + ps_quote(args) + "; "
        "$s.WorkingDirectory = " + ps_quote(workdir) + "; "
        "$s.IconLocation = " + ps_quote(f"{icon},0") + "; "
        "$s.Description = " + ps_quote(TITLE) + "; "
        "$s.Save()"
    )


def special_folder(name: str) -> Path | None:
    script = f"[Environment]::GetFolderPath('{name}')"
    try:
        out = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True,
                             timeout=30, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    except (OSError, subprocess.SubprocessError):
        return None
    text = out.stdout.strip()
    return Path(text) if text else None


def create_shortcuts(out_dir: Path) -> list[str]:
    exe = Path(out_dir).resolve() / "Pickup.exe"
    made = []
    folders = [special_folder("Desktop"), special_folder("Programs")]
    for folder in folders:
        if folder is None or not folder.is_dir():
            continue
        for name, args in SHORTCUTS.items():
            link = folder / f"{name}.lnk"
            script = shortcut_script(link, exe, args, exe.parent, exe)
            result = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True,
                                    timeout=30, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            if result.returncode == 0 and link.is_file():
                made.append(str(link))
    return made


def ask_yes(question: str) -> bool:
    answer = input(f"{question} [S/n] ").strip().lower()
    return answer in ("", "s", "sim", "y", "yes")


def main() -> int:
    print(f"=== {TITLE}: instalador ===\n")
    print("Cria uma cópia do jogo em alta resolução ao lado da pasta original (a original não é alterada).\n")
    base = here()
    game = Path(sys.argv[1]) if len(sys.argv) > 1 else find_game(base)
    if game is None:
        print("Não achei a pasta do jogo sozinho. Escolha a pasta onde está o Pickup.exe na janela que abriu.")
        game = ask_game_dir()
        if game is None:
            print("Instalação cancelada.")
            return 1
    problems = verify_game(game, KNOWN_FILES) if game.is_dir() else [f"{game} não existe"]
    if problems:
        print(f"\nEssa pasta não tem a versão brasileira do PickUp Express que o mod suporta: {game}")
        for p in problems:
            print(f"  - {p}")
        return 2
    out_dir = game.resolve().parent / DEFAULT_OUT_NAME
    print(f"Jogo encontrado: {game}")
    print(f"A cópia HD vai ficar em: {out_dir}\n")
    force = False
    if out_dir.exists():
        if not ask_yes("Já existe uma cópia HD. Recriar (as suas configurações do pxhd.ini são mantidas)?"):
            print("Nada foi alterado.")
            return 1
        force = True
    upscaler = base / UPSCALER_NAME
    if not upscaler.is_file():
        upscaler = base / "realesrgan" / UPSCALER_NAME
    if upscaler.is_file():
        print("Real-ESRGAN encontrado: as texturas do mundo 3D vão ser ampliadas 2x (leva cerca de 1 minuto).")
    else:
        upscaler = None
        print("Sem o Real-ESRGAN ao lado do instalador: as texturas ficam as originais (o resto funciona igual).")
    print("\nInstalando...")
    try:
        report = run_setup(game, out_dir, payload_dir() / "d3d8.dll", force, fix_dll=fix_dll_path(), upscaler=upscaler)
    except SetupError as e:
        print(f"\nERRO: {e}")
        return 2
    for line in report[4:]:
        print("  " + line)
    links = [] if os.environ.get("PXHD_NO_SHORTCUTS") else create_shortcuts(out_dir)  # PXHD_NO_SHORTCUTS: testes
    print("\nAtalhos criados:" if links else "\nNão deu para criar os atalhos; use o Jogar.bat da pasta da cópia.")
    for link in links:
        print("  " + link)
    print(f"\nPronto! Abra \"PickUp Express HD\" na Área de Trabalho (ou o Jogar.bat em {out_dir}).")
    return 0


if __name__ == "__main__":
    code = 1
    try:
        code = main()
    except KeyboardInterrupt:
        print("\nCancelado.")
    except Exception as e:  # o console fecharia sem a pessoa ver o erro
        print(f"\nERRO inesperado: {e!r}")
        code = 3
    if getattr(sys, "frozen", False):
        input("\nPressione Enter para fechar...")
    sys.exit(code)
