"""Roda o jogo de uma pasta, manda teclas e tira prints da área do jogo (ferramenta de verificação).

Exemplo (menu e uma Corrida Express):
    python tools/dev/run_game.py --dir "C:\\...\\Pickup Express HD" --out shots/mod --script
        "wait 8; shot menu; keys ENTER; wait 1; keys ENTER; wait 1; keys DOWN,ENTER; wait 1; keys DOWN*6,ENTER; wait 14; shot race"

--no-mod renomeia o d3d8.dll da pasta durante a execução: o jogo usa o Direct3D 8 do Windows (linha de base).
A janela do jogo vai para o primeiro plano e recebe teclas: não use o teclado enquanto roda.
"""
from __future__ import annotations

import argparse
import ctypes
import subprocess
import sys
import time
from ctypes import wintypes
from pathlib import Path

WINDOW_CLASS = "PickupExpressClass"
DEFAULT_ARGS = "-driver gtDirect3D8 -windowed"

# nome -> (scancode, tecla estendida, tecla virtual). As teclas do jogo vão por scancode (DirectInput);
# as do mod (F11, F12) vão por tecla virtual, que é o que o d3d8.dll lê.
KEYS = {
    "ENTER": (0x1C, False, 0), "ESC": (0x01, False, 0), "SPACE": (0x39, False, 0),
    "UP": (0x48, True, 0), "DOWN": (0x50, True, 0), "LEFT": (0x4B, True, 0), "RIGHT": (0x4D, True, 0),
    "A": (0x1E, False, 0), "Z": (0x2C, False, 0), "C": (0x2E, False, 0), "P": (0x19, False, 0),
    "F11": (0x57, False, 0x7A), "F12": (0x58, False, 0x7B),
}


def parse_keys(spec: str) -> list[str]:
    """'ENTER,DOWN*3' -> ['ENTER', 'DOWN', 'DOWN', 'DOWN']"""
    out: list[str] = []
    for item in spec.split(","):
        item = item.strip().upper()
        if not item:
            continue
        name, _, count = item.partition("*")
        if name not in KEYS:
            raise ValueError(f"tecla desconhecida: {name}")
        n = int(count) if count else 1
        if n < 1:
            raise ValueError(f"repetição inválida: {item}")
        out.extend([name] * n)
    return out


def parse_script(script: str) -> list[tuple[str, object]]:
    """'wait 8; shot menu; keys ENTER' -> [('wait', 8.0), ('shot', 'menu'), ('keys', ['ENTER'])]"""
    steps: list[tuple[str, object]] = []
    for raw in script.split(";"):
        raw = raw.strip()
        if not raw:
            continue
        cmd, _, arg = raw.partition(" ")
        cmd = cmd.lower()
        arg = arg.strip()
        if cmd == "wait":
            steps.append(("wait", float(arg)))
        elif cmd == "shot":
            if not arg or any(c in arg for c in '\\/:*?"<>| '):
                raise ValueError(f"nome de print inválido: {arg!r}")
            steps.append(("shot", arg))
        elif cmd == "keys":
            steps.append(("keys", parse_keys(arg)))
        elif cmd == "hold":
            parts = arg.split()
            if len(parts) != 2:
                raise ValueError(f"uso: hold TECLA SEGUNDOS (recebeu {arg!r})")
            key_name = parts[0].upper()
            if key_name not in KEYS:
                raise ValueError(f"tecla desconhecida: {key_name}")
            secs = float(parts[1])
            if secs <= 0:
                raise ValueError(f"duração inválida: {parts[1]}")
            steps.append(("hold", (key_name, secs)))
        else:
            raise ValueError(f"comando desconhecido: {cmd!r}")
    return steps


# --- Win32 -----------------------------------------------------------------

user32 = ctypes.WinDLL("user32", use_last_error=True)


class KEYBDINPUT(ctypes.Structure):
    _fields_ = [("wVk", wintypes.WORD), ("wScan", wintypes.WORD), ("dwFlags", wintypes.DWORD),
                ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.c_size_t)]


class MOUSEINPUT(ctypes.Structure):
    _fields_ = [("dx", wintypes.LONG), ("dy", wintypes.LONG), ("mouseData", wintypes.DWORD),
                ("dwFlags", wintypes.DWORD), ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.c_size_t)]


class _INPUTUNION(ctypes.Union):
    _fields_ = [("ki", KEYBDINPUT), ("mi", MOUSEINPUT)]


class INPUT(ctypes.Structure):
    _fields_ = [("type", wintypes.DWORD), ("u", _INPUTUNION)]


EnumWindowsProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
user32.EnumWindows.argtypes = [EnumWindowsProc, wintypes.LPARAM]
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
user32.SetForegroundWindow.argtypes = [wintypes.HWND]
user32.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
user32.ClientToScreen.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.POINT)]
user32.SendInput.argtypes = [wintypes.UINT, ctypes.POINTER(INPUT), ctypes.c_int]
KEYEVENTF_EXTENDEDKEY, KEYEVENTF_KEYUP, KEYEVENTF_SCANCODE = 0x1, 0x2, 0x8


def find_window(pid: int, timeout: float = 30.0) -> int:
    found: list[int] = []

    def callback(hwnd, _lparam):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(hwnd, name, 64)
        if owner.value == pid and name.value == WINDOW_CLASS:
            found.append(hwnd)
        return True

    cb = EnumWindowsProc(callback)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        found.clear()
        user32.EnumWindows(cb, 0)
        if found:
            return found[0]
        time.sleep(0.25)
    raise RuntimeError("a janela do jogo não apareceu")


def key_event(name: str, up: bool) -> None:
    scan, extended, vk = KEYS[name]
    flags = (KEYEVENTF_EXTENDEDKEY if extended else 0) | (0 if vk else KEYEVENTF_SCANCODE)
    if up:
        flags |= KEYEVENTF_KEYUP
    event = INPUT(type=1)
    event.u.ki = KEYBDINPUT(vk, scan, flags, 0, 0)
    user32.SendInput(1, ctypes.byref(event), ctypes.sizeof(INPUT))


def send_key(name: str) -> None:
    key_event(name, False)
    time.sleep(0.06)
    key_event(name, True)
    time.sleep(0.06)


def hold_key(name: str, duration: float) -> None:
    key_event(name, False)
    try:
        time.sleep(duration)
    finally:
        key_event(name, True)
        time.sleep(0.06)


def grab_client(hwnd: int):
    from PIL import ImageGrab

    user32.SetForegroundWindow(hwnd)
    time.sleep(0.5)
    rect = wintypes.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(rect))
    origin = wintypes.POINT(0, 0)
    user32.ClientToScreen(hwnd, ctypes.byref(origin))
    bbox = (origin.x, origin.y, origin.x + rect.right, origin.y + rect.bottom)
    return ImageGrab.grab(bbox=bbox, all_screens=True)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Roda o jogo, manda teclas e tira prints da área do jogo.")
    parser.add_argument("--dir", required=True, type=Path, help="pasta com o Pickup.exe")
    parser.add_argument("--out", required=True, type=Path, help="pasta onde salvar os prints")
    parser.add_argument("--script", required=True, help='passos: "wait S; shot NOME; keys TECLA,TECLA*N"')
    parser.add_argument("--args", default=DEFAULT_ARGS, help=f"argumentos do jogo (padrão: {DEFAULT_ARGS})")
    parser.add_argument("--no-mod", action="store_true", help="roda sem o d3d8.dll do mod (linha de base)")
    args = parser.parse_args(argv)
    steps = parse_script(args.script)

    try:
        user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))  # coordenadas reais da tela
    except AttributeError:
        pass
    args.out.mkdir(parents=True, exist_ok=True)
    dll, parked = args.dir / "d3d8.dll", args.dir / "d3d8.dll.off"
    if args.no_mod and dll.exists():
        dll.rename(parked)
    proc = None
    try:
        proc = subprocess.Popen([str(args.dir / "Pickup.exe"), *args.args.split()], cwd=args.dir)
        start = time.monotonic()
        hwnd = find_window(proc.pid)
        for kind, arg in steps:
            if proc.poll() is not None:
                print(f"o jogo fechou sozinho (código {proc.returncode})")
                return 1
            if kind == "wait":
                time.sleep(arg)
            elif kind == "keys":
                user32.SetForegroundWindow(hwnd)
                time.sleep(0.3)
                for key in arg:
                    send_key(key)
                    time.sleep(0.4)
            elif kind == "hold":
                key_name, secs = arg
                user32.SetForegroundWindow(hwnd)
                time.sleep(0.3)
                hold_key(key_name, secs)
            elif kind == "shot":
                image = grab_client(hwnd)
                path = args.out / f"{arg}.png"
                image.save(path)
                print(f"t={time.monotonic() - start:.1f}s print {path} ({image.width}x{image.height})")
        return 0
    finally:
        if proc and proc.poll() is None:
            proc.kill()
            proc.wait(10)
        if args.no_mod and parked.exists():
            parked.rename(dll)


if __name__ == "__main__":
    sys.exit(main())
