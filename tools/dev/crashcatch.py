"""Mini depurador: espera o Pickup.exe abrir, se conecta e anota exceções (módulo, endereço, registradores, pilha).

Uso: python tools/dev/crashcatch.py --out crash.txt [--timeout 600]
Rode em paralelo com o jogo (por exemplo, antes do run_game.py). Não muda nada no jogo: só observa.
Ao fim, se o jogo cair, o arquivo tem a exceção de segunda chance (a que derruba o processo).
"""
from __future__ import annotations

import argparse
import ctypes
import struct
import sys
import time
from ctypes import wintypes

k32 = ctypes.WinDLL("kernel32", use_last_error=True)

DEBUG_EVENT_CODES = {1: "EXCEPTION", 2: "CREATE_THREAD", 3: "CREATE_PROCESS", 4: "EXIT_THREAD",
                     5: "EXIT_PROCESS", 6: "LOAD_DLL", 7: "UNLOAD_DLL", 8: "OUTPUT_DEBUG_STRING", 9: "RIP"}
DBG_CONTINUE = 0x00010002
DBG_EXCEPTION_NOT_HANDLED = 0x80010001
BREAKPOINTS = {0x80000003, 0x4000001F, 0x80000004, 0x4000001E}  # int3 / single step (x86 e WOW64)


class EXCEPTION_RECORD64(ctypes.Structure):
    _fields_ = [("ExceptionCode", wintypes.DWORD), ("ExceptionFlags", wintypes.DWORD),
                ("ExceptionRecord", ctypes.c_uint64), ("ExceptionAddress", ctypes.c_uint64),
                ("NumberParameters", wintypes.DWORD), ("_pad", wintypes.DWORD),
                ("ExceptionInformation", ctypes.c_uint64 * 15)]


class EXCEPTION_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("ExceptionRecord", EXCEPTION_RECORD64), ("dwFirstChance", wintypes.DWORD)]


class CREATE_THREAD_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hThread", wintypes.HANDLE), ("lpThreadLocalBase", ctypes.c_void_p),
                ("lpStartAddress", ctypes.c_void_p)]


class CREATE_PROCESS_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hFile", wintypes.HANDLE), ("hProcess", wintypes.HANDLE), ("hThread", wintypes.HANDLE),
                ("lpBaseOfImage", ctypes.c_void_p), ("dwDebugInfoFileOffset", wintypes.DWORD),
                ("nDebugInfoSize", wintypes.DWORD), ("lpThreadLocalBase", ctypes.c_void_p),
                ("lpStartAddress", ctypes.c_void_p), ("lpImageName", ctypes.c_void_p),
                ("fUnicode", wintypes.WORD)]


class LOAD_DLL_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hFile", wintypes.HANDLE), ("lpBaseOfDll", ctypes.c_void_p),
                ("dwDebugInfoFileOffset", wintypes.DWORD), ("nDebugInfoSize", wintypes.DWORD),
                ("lpImageName", ctypes.c_void_p), ("fUnicode", wintypes.WORD)]


class _U(ctypes.Union):
    _fields_ = [("Exception", EXCEPTION_DEBUG_INFO), ("CreateThread", CREATE_THREAD_DEBUG_INFO),
                ("CreateProcessInfo", CREATE_PROCESS_DEBUG_INFO), ("LoadDll", LOAD_DLL_DEBUG_INFO),
                ("_raw", ctypes.c_byte * 256)]


class DEBUG_EVENT(ctypes.Structure):
    _fields_ = [("dwDebugEventCode", wintypes.DWORD), ("dwProcessId", wintypes.DWORD),
                ("dwThreadId", wintypes.DWORD), ("u", _U)]


class WOW64_CONTEXT(ctypes.Structure):
    _fields_ = [("ContextFlags", wintypes.DWORD), ("Dr", wintypes.DWORD * 6),
                ("FloatSave", ctypes.c_byte * 112),
                ("SegGs", wintypes.DWORD), ("SegFs", wintypes.DWORD), ("SegEs", wintypes.DWORD),
                ("SegDs", wintypes.DWORD), ("Edi", wintypes.DWORD), ("Esi", wintypes.DWORD),
                ("Ebx", wintypes.DWORD), ("Edx", wintypes.DWORD), ("Ecx", wintypes.DWORD),
                ("Eax", wintypes.DWORD), ("Ebp", wintypes.DWORD), ("Eip", wintypes.DWORD),
                ("SegCs", wintypes.DWORD), ("EFlags", wintypes.DWORD), ("Esp", wintypes.DWORD),
                ("SegSs", wintypes.DWORD), ("ExtendedRegisters", ctypes.c_byte * 512)]


WOW64_CONTEXT_FULL = 0x00010000 | 0x1 | 0x2 | 0x4  # control, integer, segments

k32.WaitForDebugEvent.argtypes = [ctypes.POINTER(DEBUG_EVENT), wintypes.DWORD]
k32.ContinueDebugEvent.argtypes = [wintypes.DWORD, wintypes.DWORD, wintypes.DWORD]
k32.DebugActiveProcess.argtypes = [wintypes.DWORD]
k32.DebugSetProcessKillOnExit.argtypes = [wintypes.BOOL]
k32.Wow64GetThreadContext.argtypes = [wintypes.HANDLE, ctypes.POINTER(WOW64_CONTEXT)]
k32.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                  ctypes.POINTER(ctypes.c_size_t)]
k32.GetFinalPathNameByHandleW.argtypes = [wintypes.HANDLE, wintypes.LPWSTR, wintypes.DWORD, wintypes.DWORD]
k32.OpenProcess.restype = wintypes.HANDLE
k32.OpenThread.restype = wintypes.HANDLE


def find_pid(name: str = "Pickup.exe") -> int | None:
    import subprocess
    out = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {name}", "/FO", "CSV", "/NH"],
                         capture_output=True, text=True).stdout
    for line in out.splitlines():
        parts = [p.strip('"') for p in line.split('","')]
        if len(parts) > 1 and parts[0].lower() == name.lower():
            return int(parts[1])
    return None


def path_of(handle) -> str:
    buf = ctypes.create_unicode_buffer(520)
    if handle and k32.GetFinalPathNameByHandleW(handle, buf, 520, 0):
        return buf.value.replace("\\\\?\\", "")
    return "?"


def module_size(hproc, base: int) -> int:
    hdr = read(hproc, base, 0x400)
    if len(hdr) < 0x400 or hdr[:2] != b"MZ":
        return 0
    pe = struct.unpack_from("<I", hdr, 0x3C)[0]
    if pe + 0x54 > len(hdr):
        return 0
    return struct.unpack_from("<I", hdr, pe + 24 + 56)[0]  # SizeOfImage


def read(hproc, addr: int, size: int) -> bytes:
    buf = ctypes.create_string_buffer(size)
    got = ctypes.c_size_t()
    if not k32.ReadProcessMemory(hproc, ctypes.c_void_p(addr), buf, size, ctypes.byref(got)):
        return b""
    return buf.raw[: got.value]


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--timeout", type=float, default=600)
    ap.add_argument("--max-first-chance", type=int, default=20)
    args = ap.parse_args(argv)
    out = open(args.out, "w", encoding="utf-8")

    def log(msg: str) -> None:
        out.write(msg + "\n")
        out.flush()

    deadline = time.monotonic() + args.timeout
    pid = None
    while pid is None and time.monotonic() < deadline:
        pid = find_pid()
        if pid is None:
            time.sleep(0.2)
    if pid is None:
        log("Pickup.exe não apareceu")
        return 2
    if not k32.DebugActiveProcess(pid):
        log(f"DebugActiveProcess falhou: {ctypes.get_last_error()}")
        return 3
    k32.DebugSetProcessKillOnExit(False)
    log(f"conectado ao pid {pid}")
    hproc = k32.OpenProcess(0x1F0FFF, False, pid)
    modules: dict[int, tuple[str, int]] = {}
    threads: dict[int, int] = {}
    first_chance = 0

    def where(addr: int) -> str:
        for base, (name, size) in modules.items():
            if base <= addr < base + max(size, 1):
                return f"{name.split(chr(92))[-1]}+0x{addr - base:X}"
        return "?"

    def dump_context(tid: int) -> None:
        h = threads.get(tid) or k32.OpenThread(0x1FFFFF, False, tid)
        ctx = WOW64_CONTEXT()
        ctx.ContextFlags = WOW64_CONTEXT_FULL
        if not k32.Wow64GetThreadContext(h, ctypes.byref(ctx)):
            log(f"  (sem contexto: {ctypes.get_last_error()})")
            return
        log(f"  EIP={ctx.Eip:08X} ({where(ctx.Eip)})")
        log(f"  EAX={ctx.Eax:08X} EBX={ctx.Ebx:08X} ECX={ctx.Ecx:08X} EDX={ctx.Edx:08X}")
        log(f"  ESI={ctx.Esi:08X} EDI={ctx.Edi:08X} EBP={ctx.Ebp:08X} ESP={ctx.Esp:08X}")
        code = read(hproc, ctx.Eip - 16, 32)
        log(f"  código em EIP-16: {code.hex()}")
        stack = read(hproc, ctx.Esp, 4 * 48)
        words = struct.unpack(f"<{len(stack) // 4}I", stack[: len(stack) // 4 * 4])
        log("  pilha (endereços que caem em módulos):")
        for i, w in enumerate(words):
            loc = where(w)
            if loc != "?":
                log(f"    [esp+{4 * i:03X}] {w:08X} {loc}")
        # cadeia de EBP
        ebp, chain = ctx.Ebp, []
        for _ in range(16):
            frame = read(hproc, ebp, 8)
            if len(frame) < 8:
                break
            nxt, ret = struct.unpack("<II", frame)
            chain.append(f"{ret:08X} {where(ret)}")
            if nxt <= ebp:
                break
            ebp = nxt
        log("  cadeia de EBP: " + " | ".join(chain))

    ev = DEBUG_EVENT()
    while time.monotonic() < deadline:
        if not k32.WaitForDebugEvent(ctypes.byref(ev), 1000):
            continue
        code = ev.dwDebugEventCode
        status = DBG_CONTINUE
        if code == 3:
            info = ev.u.CreateProcessInfo
            base = info.lpBaseOfImage or 0
            modules[base] = (path_of(info.hFile), module_size(hproc, base))
            threads[ev.dwThreadId] = info.hThread
        elif code == 2:
            threads[ev.dwThreadId] = ev.u.CreateThread.hThread
        elif code == 6:
            info = ev.u.LoadDll
            base = info.lpBaseOfDll or 0
            modules[base] = (path_of(info.hFile), module_size(hproc, base))
        elif code == 1:
            rec = ev.u.Exception.ExceptionRecord
            first = ev.u.Exception.dwFirstChance
            exc = rec.ExceptionCode
            if exc in BREAKPOINTS:
                status = DBG_CONTINUE
            else:
                status = DBG_EXCEPTION_NOT_HANDLED
                if not first or first_chance < args.max_first_chance:
                    first_chance += 1 if first else 0
                    info = ""
                    if exc == 0xC0000005 and rec.NumberParameters >= 2:
                        op = {0: "lendo", 1: "escrevendo", 8: "executando"}.get(rec.ExceptionInformation[0], "?")
                        info = f" ({op} 0x{rec.ExceptionInformation[1]:08X})"
                    log(f"[{time.strftime('%H:%M:%S')}] exceção 0x{exc:08X}{info} em 0x{rec.ExceptionAddress:08X} "
                        f"{where(rec.ExceptionAddress)} thread {ev.dwThreadId} "
                        f"{'primeira chance' if first else 'SEGUNDA CHANCE (derruba o jogo)'}")
                    dump_context(ev.dwThreadId)
        elif code == 5:
            log(f"[{time.strftime('%H:%M:%S')}] processo terminou")
            k32.ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, DBG_CONTINUE)
            break
        k32.ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, status)
    log("módulos:")
    for base, (name, size) in sorted(modules.items()):
        log(f"  {base:08X}-{base + size:08X} {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
