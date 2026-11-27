# PickUp Express HD: Plano 1, Fundação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> **Fora do Claude Code** (Antigravity, Codex, Gemini CLI etc.): ignore a linha acima. Execute as tasks em ordem, uma por vez, marcando os checkboxes. Cada task termina com testes passando e um commit. Não pule os passos que pedem autorização do usuário.

**Goal:** fazer o jogo rodar por um `d3d8.dll` nosso (fork do d3d8to9), com log e screenshots, instalado por um setup que cria a cópia HD, e provar que a imagem é igual à do Direct3D 8 do Windows.

**Architecture:** o `d3d8.dll` é o d3d8to9 vendorizado com seis linhas de gancho que chamam `dll/src/pxhd.cpp`. O código nosso fica na biblioteca estática `pxhd_core` (config, log, conversão de pixels, PNG via WIC, captura), testada por executáveis C++ rodados pelo CTest. As ferramentas Python em `tools/` fazem o setup e a verificação dentro do jogo.

**Tech Stack:** C++17 (MSVC v143, Win32, CRT estático), CMake ≥ 3.20 do Visual Studio 2022 Build Tools, Direct3D 9, WIC; Python 3.14 com pytest e Pillow.

**Spec:** [`docs/superpowers/specs/2026-11-27-pickup-express-hd-design.md`](../specs/2026-11-27-pickup-express-hd-design.md), fase 1.

## Global Constraints

- Versão suportada: só a brasileira. SHA-256 de `Pickup.exe` = `d62ca4f0d9f9c671fa4cd14e65cc665ba6a86658d6614f119d3400652ae6ae61`, de `Cc.dll` = `579eb6a3db00fdc7200e7e8350304fa317743871df2eca84fdb9bea97a18cee2` e de `gtDirect3D8.dll` = `4ca03220adcc2c5e511ae0975af159efb2d6ed2c966017c4abf226dcb90cd46a`.
- Nenhum arquivo do jogo entra no git. O setup nunca grava na pasta original.
- O `d3d8.dll` é 32 bits (Win32), com CRT estático. Exporta `Direct3DCreate8`, `ValidatePixelShader`, `ValidateVertexShader` e `DebugSetMute` (o `.def` do d3d8to9).
- O jogo sempre roda com `-driver gtDirect3D8`, e com `-windowed` para modo janela. O formato é `-opção valor`.
- A janela do jogo tem classe `PickupExpressClass` e título `PickUp Express`.
- O `pxhd.ini` fica na seção `[pxhd]`, em UTF-16 LE com BOM. A fase 1 só implementa e grava `screenshot_key=F12`, `autoshot=` (vazio), `log_level=info` e `safe_mode=0`. As outras chaves da spec entram nas fases em que forem implementadas.
- O `pxhd.log` e a pasta `screenshots\` ficam na pasta do exe.
- Licenças: MIT para o nosso código (Copyright (c) 2026 vecnam). O d3d8to9 é BSD-2-Clause, com o `LICENSE.md` mantido.
- Textos para o usuário, comentários e docs em português. Identificadores de código em inglês.
- Commits pequenos, com mensagem em português terminando com `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Downloads e instalações (Build Tools, Pillow, clone do d3d8to9) só com autorização explícita do usuário na hora.
- Todos os comandos do plano rodam no PowerShell, na raiz do repo (`C:\Users\voce\dev\pickup-express-hd`).

## Fatos levantados em 2026-11-27 que este plano usa

| Fato | Valor |
|---|---|
| Pasta do jogo neste PC | `C:\Users\voce\dev\Pickup Express` |
| Cópia HD (padrão do setup) | `C:\Users\voce\dev\Pickup Express HD` |
| Menu → Corrida Express (testado) | No menu principal o cursor já está em "Um Jogador". A sequência é `ENTER` (Um Jogador), `ENTER` (Delivery Express), `DOWN, ENTER` (Corrida Express) e `DOWN×6, ENTER` (Iniciar). A corrida aparece uns 12 s depois. |
| Captura da janela | O `PrintWindow` devolve imagem branca com o jogo em primeiro plano. O que funciona é copiar a tela com a janela em primeiro plano. |
| Área do jogo em janela | 640x480 (resolução configurada hoje) |
| `d3dx9_43.dll` 32 bits | Existe neste PC, em `SysWOW64`. Outros PCs podem não ter. |
| Monitor e GPU | Principal 2560x1440 a 119 Hz; RTX 5070 Ti |
| Progresso e config do jogo | `%LOCALAPPDATA%\PickupExpress.cfg`, compartilhado entre a cópia e o original |
| Python | 3.14, pytest 9.1.1 instalado, Pillow ausente |

**d3d8to9** (crosire/d3d8to9, branch `main`, lido em 2026-11-27):
- **Arquivos:** os fontes ficam em `source/`: `d3d8to9.cpp`, `d3d8to9_base.cpp`, `d3d8to9_device.cpp`, `d3d8to9_index_buffer.cpp`, `d3d8to9_surface.cpp`, `d3d8to9_swap_chain.cpp`, `d3d8to9_texture.cpp`, `d3d8to9_vertex_buffer.cpp`, `d3d8to9_volume.cpp`, `d3d8types.cpp`, `interface_query.cpp`, mais os headers `d3d8.hpp`, `d3d8to9.hpp`, `d3d8types.hpp`, `d3dx9.hpp` e `interface_query.hpp`. Em `res/` estão `d3d8.def`, `d3d8to9.rc` e `resource.h`.
- **Licença e build:** a licença é BSD-2-Clause (`LICENSE.md`). O projeto só tem configuração Win32, linka `d3d9.lib`, usa o `res\d3d8.def` e define `D3D8TO9NOLOG` no Release.
- **`Direct3DCreate8`:** chama `Direct3DCreate9`. Se os ponteiros globais `D3DXAssembleShader`, `D3DXDisassembleShader` e `D3DXLoadSurfaceFromSurface` estiverem nulos, carrega o `d3dx9_43.dll`; se não achar, mostra um `MessageBox` e devolve `nullptr`. No fim, devolve `new Direct3D8(d3d)`.
- **`Direct3D8::CreateDevice`:**
  - Converte os parâmetros com `ConvertPresentParameters(*pPresentationParameters, PresentParams);`.
  - Cria o device com `ProxyInterface->CreateDevice(..., &PresentParams, &DeviceInterface)`.
  - Em caso de sucesso, faz `*ppReturnedDeviceInterface = new Direct3DDevice8(...)`.
- **`Direct3DDevice8::Present`:** termina com `return ProxyInterface->Present(pSourceRect, pDestRect, hDestWindowOverride, nullptr);`.
- **`Direct3DDevice8::Reset`:** chama `ConvertPresentParameters(*pPresentationParameters, PresentParams);` e depois `ProxyInterface->Reset(&PresentParams)`.

## Mapa de arquivos

| Arquivo | Responsabilidade |
|---|---|
| `.gitattributes`, `.gitignore`, `LICENSE`, `README.md`, `pytest.ini`, `requirements-dev.txt` | Esqueleto do repo |
| `scripts/build.ps1` | Acha o CMake do VS, compila Win32 Release e roda o CTest |
| `third_party/d3d8to9/` | d3d8to9 vendorizado, com `UPSTREAM.md` (origem e commit) e `PXHD-CHANGES.md` (nossas linhas) |
| `dll/CMakeLists.txt` | Targets `pxhd_core`, `d3d8`, `pxhd_tests` e `pxhd_smoke` |
| `dll/src/text.hpp` | `to_utf8` (UTF-16 → UTF-8) |
| `dll/src/config.hpp/.cpp` | Lê e valida o `pxhd.ini` |
| `dll/src/log.hpp/.cpp` | `pxhd.log` com nível e horário |
| `dll/src/image.hpp/.cpp` | Converte pixels D3D (32 e 16 bits) para BGRA |
| `dll/src/png_writer.hpp/.cpp` | Grava PNG via WIC |
| `dll/src/capture.hpp/.cpp` | Screenshot por tecla e `autoshot` a partir do back buffer D3D9 |
| `dll/src/version.hpp` | Versão do mod |
| `dll/src/pxhd.hpp/.cpp` | Ganchos chamados pelo fork (create, device, reset, present) e stubs do D3DX |
| `dll/tests/*` | Mini framework de teste, testes unitários e smoke test com device D3D9 |
| `tools/pe.py` | SHA-256, arquitetura e exports de arquivos PE |
| `tools/setup.py` | Cria a cópia HD |
| `tools/dev/run_game.py` | Roda o jogo, manda teclas e tira prints (verificação) |
| `tools/dev/compare_png.py` | Diferença média entre duas imagens |
| `tests/*.py` | Testes pytest das ferramentas |

---

### Task 1: Toolchain e esqueleto do repo

**Files:**
- Create: `.gitattributes`, `.gitignore`, `LICENSE`, `README.md`, `pytest.ini`, `requirements-dev.txt`, `tools/__init__.py`, `tools/dev/__init__.py`

**Interfaces:**
- Consumes: nada.
- Produces: o pacote Python `tools` (importável nos testes por causa do `pythonpath = .`), o Build Tools instalado (`vswhere` acha o componente `Microsoft.VisualStudio.Component.VC.Tools.x86.x64`) e o Pillow instalado.

- [ ] **Step 1: Pedir autorização ao usuário**

Pergunte em uma mensagem só e espere um "sim" explícito:
- Pode instalar o **Visual Studio 2022 Build Tools**? São de 3 a 5 GB, com o C++ x86 e o CMake. O winget aceita a licença da Microsoft em nome do usuário, e o Windows pede UAC.
- Pode instalar o **Pillow** com `pip install --user`?

Sem autorização, pare o plano.

- [ ] **Step 2: Instalar o Build Tools**

Rode no PowerShell (demora de 10 a 20 minutos; rode em segundo plano):

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --source winget --accept-package-agreements --accept-source-agreements --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended"
```

- [ ] **Step 3: Conferir o Build Tools**

```powershell
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vs
Test-Path "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
```

Esperado: um caminho como `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` e `True`.

- [ ] **Step 4: Criar os arquivos do esqueleto**

`.gitattributes`:

```
* text=auto eol=lf
*.bat text eol=crlf
*.ps1 text eol=crlf
```

`.gitignore`:

```
# build
/build/

# Python
__pycache__/
.pytest_cache/

# Nada do jogo entra no repo, nem por engano
*.exe
*.dll
*.gti
*.ccf
*.tcfg
*.vcfg
*.avi
*.avs
*.wav
*.lang
*.spn
*.fnt
*.cfg

# Saídas do mod
pxhd.log
pxhd.ini
screenshots/
setup-report.txt
```

`LICENSE`:

```
MIT License

Copyright (c) 2026 vecnam

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

`README.md` (provisório; a Task 8 escreve o definitivo):

```markdown
# PickUp Express HD

Mod visual não oficial para a versão brasileira do *PickUp Express* (Gugu Games, 2002). Roda o `Pickup.exe` original de uma cópia do jogo, com um `d3d8.dll` próprio.

> **Este repositório não contém arquivos do jogo.** Você precisa da sua própria cópia. O setup cria uma pasta "Pickup Express HD" ao lado dela, sem mexer na original.

Estado: em desenvolvimento (fase 1, fundação). Design: [docs/superpowers/specs/2026-11-27-pickup-express-hd-design.md](docs/superpowers/specs/2026-11-27-pickup-express-hd-design.md).
```

`pytest.ini`:

```
[pytest]
testpaths = tests
pythonpath = .
```

`requirements-dev.txt`:

```
pytest>=8
pillow>=11
```

`tools/__init__.py` e `tools/dev/__init__.py`: arquivos vazios.

- [ ] **Step 5: Instalar e conferir as dependências Python**

```powershell
python -m pip install --user -r requirements-dev.txt
python -c "import PIL, pytest; print('Pillow', PIL.__version__, 'pytest', pytest.__version__)"
```

Esperado: `Pillow 11.x (ou mais novo) pytest 9.x`.

- [ ] **Step 6: Commit**

Este commit também leva o próprio plano e a atualização da spec (teste do renderizador D3D8), que ficaram fora do commit inicial:

```powershell
git add .gitattributes .gitignore LICENSE README.md pytest.ini requirements-dev.txt tools/__init__.py tools/dev/__init__.py docs/superpowers
git commit -m "Esqueleto do repo, plano da fase 1 e spec atualizada" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 2: d3d8to9 vendorizado, build com CMake e leitor de PE

**Files:**
- Create: `third_party/d3d8to9/` (clone sem `.git`), `third_party/d3d8to9/UPSTREAM.md`
- Create: `tools/pe.py`, `tests/test_pe.py`
- Create: `dll/CMakeLists.txt`, `scripts/build.ps1`

**Interfaces:**
- Consumes: Build Tools (Task 1).
- Produces:
  - `tools.pe.sha256_file(path) -> str`
  - `tools.pe.pe_machine(path) -> int`
  - `tools.pe.pe_exports(path) -> list[str]`
  - `tools.pe.MACHINE_I386 = 0x14C`
  - `scripts/build.ps1` gera `build/Release/d3d8.dll`.

- [ ] **Step 1: Pedir autorização para baixar o d3d8to9**

Pergunte ao usuário: "Posso clonar https://github.com/crosire/d3d8to9 (cerca de 1 MB, BSD-2-Clause) para `third_party/d3d8to9`?" Espere um sim.

- [ ] **Step 2: Clonar, registrar o commit e tirar o `.git`**

```powershell
git clone --depth 1 https://github.com/crosire/d3d8to9.git third_party/d3d8to9
$hash = git -C third_party/d3d8to9 rev-parse HEAD
Remove-Item -Recurse -Force third_party/d3d8to9/.git, third_party/d3d8to9/.github
$text = "# d3d8to9 (vendorizado)`n`n- Origem: https://github.com/crosire/d3d8to9`n- Commit: $hash`n- Licença: BSD-2-Clause (``LICENSE.md``, mantido sem alteração)`n- Mudanças nossas: ``PXHD-CHANGES.md```n"
[IO.File]::WriteAllText("$PWD\third_party\d3d8to9\UPSTREAM.md", $text)
Get-Content third_party/d3d8to9/UPSTREAM.md
```

Esperado: o `UPSTREAM.md` mostra um hash de 40 caracteres.

- [ ] **Step 3: Conferir que os pontos de gancho existem**

```powershell
Select-String -Path third_party/d3d8to9/source/*.cpp -Pattern 'IDirect3D8 \*WINAPI Direct3DCreate8', 'ConvertPresentParameters\(\*pPresentationParameters, PresentParams\);', '\*ppReturnedDeviceInterface = new Direct3DDevice8\(', 'return ProxyInterface->Present\(pSourceRect, pDestRect, hDestWindowOverride, nullptr\);' | Select-Object Filename, LineNumber, Line
```

Esperado:
- `d3d8to9.cpp`: a linha de `Direct3DCreate8`.
- `d3d8to9_base.cpp`: `ConvertPresentParameters` e `new Direct3DDevice8(`.
- `d3d8to9_device.cpp`: `ConvertPresentParameters` (pelo menos dentro de `Reset`) e `return ProxyInterface->Present(`.

Se algum padrão não aparecer, o upstream mudou: pare e avise o usuário com a saída.

- [ ] **Step 4: Escrever o teste do leitor de PE (falha primeiro)**

`tests/test_pe.py`:

```python
import hashlib
from pathlib import Path

import pytest

from tools.pe import MACHINE_I386, pe_exports, pe_machine, sha256_file

SYS_D3D8 = Path(r"C:\Windows\SysWOW64\d3d8.dll")


def test_sha256_file(tmp_path):
    p = tmp_path / "a.bin"
    p.write_bytes(b"pickup")
    assert sha256_file(p) == hashlib.sha256(b"pickup").hexdigest()


def test_rejects_non_pe(tmp_path):
    p = tmp_path / "x.dll"
    p.write_bytes(b"nao e um arquivo PE" * 10)
    with pytest.raises(ValueError):
        pe_machine(p)


@pytest.mark.skipif(not SYS_D3D8.exists(), reason="precisa do Windows 64 bits")
def test_reads_system_d3d8():
    assert pe_machine(SYS_D3D8) == MACHINE_I386
    assert "Direct3DCreate8" in pe_exports(SYS_D3D8)
```

- [ ] **Step 5: Rodar e ver falhar**

Run: `python -m pytest tests/test_pe.py -q`
Esperado: erro de coleta `ModuleNotFoundError: No module named 'tools.pe'`.

- [ ] **Step 6: Implementar `tools/pe.py`**

```python
"""Leitura mínima de arquivos PE (exe/dll do Windows) e hash."""
from __future__ import annotations

import hashlib
import struct
from pathlib import Path

MACHINE_I386 = 0x14C


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def _headers(data: bytes):
    if data[:2] != b"MZ":
        raise ValueError("não é um arquivo PE (falta o cabeçalho MZ)")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("não é um arquivo PE (falta a assinatura PE)")
    machine, nsec = struct.unpack_from("<HH", data, pe + 4)
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    sections = []
    o = opt + opt_size
    for _ in range(nsec):
        vsize, va, rsize, raw = struct.unpack_from("<IIII", data, o + 8)
        sections.append((va, max(vsize, rsize), raw))
        o += 40
    return machine, opt, sections


def pe_machine(path: Path) -> int:
    return _headers(Path(path).read_bytes())[0]


def pe_exports(path: Path) -> list[str]:
    data = Path(path).read_bytes()
    _, opt, sections = _headers(data)
    magic = struct.unpack_from("<H", data, opt)[0]
    export_dir = opt + (96 if magic == 0x10B else 112)  # PE32 ou PE32+
    export_rva = struct.unpack_from("<I", data, export_dir)[0]
    if not export_rva:
        return []

    def rva_to_offset(rva: int) -> int:
        for va, size, raw in sections:
            if va <= rva < va + size:
                return raw + rva - va
        raise ValueError(f"RVA fora das seções: {rva:#x}")

    e = rva_to_offset(export_rva)
    count = struct.unpack_from("<I", data, e + 24)[0]
    names = rva_to_offset(struct.unpack_from("<I", data, e + 32)[0])
    out = []
    for i in range(count):
        n = rva_to_offset(struct.unpack_from("<I", data, names + 4 * i)[0])
        out.append(data[n:data.index(b"\0", n)].decode("ascii"))
    return out
```

- [ ] **Step 7: Rodar e ver passar**

Run: `python -m pytest tests/test_pe.py -q`
Esperado: `3 passed`.

- [ ] **Step 8: Escrever `dll/CMakeLists.txt` (só o upstream, ainda sem mudanças)**

```cmake
cmake_minimum_required(VERSION 3.20)
project(pickup_express_hd LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "O PickUp Express é 32 bits: configure com -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT estático: o d3d8.dll não depende do Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/d3d8to9)
set(UPSTREAM_SOURCES
  ${UPSTREAM}/source/d3d8to9.cpp
  ${UPSTREAM}/source/d3d8to9_base.cpp
  ${UPSTREAM}/source/d3d8to9_device.cpp
  ${UPSTREAM}/source/d3d8to9_index_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_surface.cpp
  ${UPSTREAM}/source/d3d8to9_swap_chain.cpp
  ${UPSTREAM}/source/d3d8to9_texture.cpp
  ${UPSTREAM}/source/d3d8to9_vertex_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_volume.cpp
  ${UPSTREAM}/source/d3d8types.cpp
  ${UPSTREAM}/source/interface_query.cpp
)

add_library(d3d8 SHARED ${UPSTREAM_SOURCES} ${UPSTREAM}/res/d3d8.def)
target_include_directories(d3d8 PRIVATE ${UPSTREAM}/source ${UPSTREAM}/res)
target_compile_definitions(d3d8 PRIVATE UNICODE _UNICODE $<$<CONFIG:Release>:D3D8TO9NOLOG>)
target_compile_options(d3d8 PRIVATE /utf-8)
target_link_libraries(d3d8 PRIVATE d3d9)

enable_testing()
```

- [ ] **Step 9: Escrever `scripts/build.ps1`**

```powershell
# Configura, compila (Win32) e roda os testes C++ do PickUp Express HD.
param([string]$Config = "Release")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw "vswhere não encontrado: instale o Visual Studio 2022 Build Tools (ver README)" }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Build Tools sem o compilador C++ x86/x64" }
$bin = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
$cmake = Join-Path $bin "cmake.exe"
$ctest = Join-Path $bin "ctest.exe"
if (-not (Test-Path $cmake)) { throw "CMake do Visual Studio não encontrado em $bin (componente 'C++ CMake tools for Windows')" }
$build = Join-Path $root "build"

& $cmake -S (Join-Path $root "dll") -B $build -G "Visual Studio 17 2022" -A Win32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cmake --build $build --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $ctest --test-dir $build -C $Config --output-on-failure --no-tests=ignore
exit $LASTEXITCODE
```

- [ ] **Step 10: Compilar**

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: termina com código 0, o log do MSBuild mostra `d3d8.vcxproj -> ...\build\Release\d3d8.dll` e o CTest diz que não há testes.

- [ ] **Step 11: Conferir a DLL**

```powershell
python -c "from tools.pe import pe_machine, pe_exports; p='build/Release/d3d8.dll'; print(hex(pe_machine(p)), sorted(pe_exports(p)))"
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$dumpbin = (Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x86\dumpbin.exe" | Select-Object -First 1).FullName
& $dumpbin /dependents build\Release\d3d8.dll
```

Esperado:
- A primeira linha mostra `0x14c ['DebugSetMute', 'Direct3DCreate8', 'ValidatePixelShader', 'ValidateVertexShader']`.
- O `dumpbin` lista `d3d9.dll` e DLLs do sistema (`KERNEL32.dll`, `USER32.dll` e talvez `SHELL32.dll`), **sem** `VCRUNTIME140.dll` nem `MSVCP140.dll`.

- [ ] **Step 12: Commit**

```powershell
git add third_party/d3d8to9 tools/pe.py tests/test_pe.py dll/CMakeLists.txt scripts/build.ps1
git commit -m "d3d8to9 vendorizado, build CMake Win32 e leitor de PE" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 3: Config e log (`pxhd_core`) com testes C++

**Files:**
- Create: `dll/src/text.hpp`, `dll/src/config.hpp`, `dll/src/config.cpp`, `dll/src/log.hpp`, `dll/src/log.cpp`
- Create: `dll/tests/test.hpp`, `dll/tests/test_main.cpp`, `dll/tests/test_util.hpp`, `dll/tests/test_config.cpp`, `dll/tests/test_log.cpp`
- Modify: `dll/CMakeLists.txt` (versão completa abaixo)

**Interfaces:**
- Consumes: build da Task 2.
- Produces:
  - `enum class pxhd::LogLevel { Error = 0, Info = 1, Debug = 2 }`
  - `struct pxhd::Config { unsigned screenshot_vk; std::vector<int> autoshot_seconds; LogLevel log_level; bool safe_mode; }`
  - `struct pxhd::ConfigResult { Config config; std::vector<std::string> warnings; }`
  - `using pxhd::IniEntries = std::vector<std::pair<std::string, std::string>>`
  - `pxhd::parse_config(const IniEntries&) -> ConfigResult`
  - `pxhd::parse_vk_name(const std::string&, unsigned&) -> bool`
  - `pxhd::read_ini_section(const std::wstring& path, const wchar_t* section) -> IniEntries`
  - `pxhd::log_open(const std::wstring&, LogLevel)`, `pxhd::log_close()`, `pxhd::log_write(LogLevel, const char* fmt, ...)`
  - As macros `PXHD_ERROR`, `PXHD_INFO`, `PXHD_DEBUG` e `pxhd::to_utf8(const std::wstring&) -> std::string`
  - Os macros de teste `TEST(nome)` e `CHECK(cond)`, e `temp_file(const wchar_t*) -> std::wstring`

- [ ] **Step 1: Escrever o mini framework de teste**

`dll/tests/test.hpp`:

```cpp
#pragma once
#include <cstdio>
#include <functional>
#include <vector>

namespace pxtest {

struct Case {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Register {
    Register(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

}  // namespace pxtest

#define PX_CONCAT2(a, b) a##b
#define PX_CONCAT(a, b) PX_CONCAT2(a, b)
#define TEST(name)                                              \
    static void name();                                         \
    static pxtest::Register PX_CONCAT(reg_, name)(#name, name); \
    static void name()

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("  FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++pxtest::failures();                                            \
        }                                                                    \
    } while (0)
```

`dll/tests/test_main.cpp`:

```cpp
#include "test.hpp"

int main() {
    int failed_cases = 0;
    for (const auto& c : pxtest::registry()) {
        const int before = pxtest::failures();
        c.fn();
        const bool ok = pxtest::failures() == before;
        std::printf("%s %s\n", ok ? "ok    " : "FALHOU", c.name);
        if (!ok) ++failed_cases;
    }
    std::printf("\n%zu testes, %d falharam\n", pxtest::registry().size(), failed_cases);
    return failed_cases == 0 ? 0 : 1;
}
```

`dll/tests/test_util.hpp`:

```cpp
#pragma once
#include <windows.h>

#include <string>

// Caminho de um arquivo temporário para os testes.
inline std::wstring temp_file(const wchar_t* name) {
    wchar_t dir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, dir);
    return std::wstring(dir) + name;
}
```

- [ ] **Step 2: Escrever os headers e os testes de config e log**

`dll/src/text.hpp`:

```cpp
#pragma once
#include <windows.h>

#include <string>

namespace pxhd {

// Converte UTF-16 (APIs do Windows) para UTF-8 (log e mensagens).
inline std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

}  // namespace pxhd
```

`dll/src/config.hpp`:

```cpp
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace pxhd {

enum class LogLevel { Error = 0, Info = 1, Debug = 2 };

struct Config {
    unsigned screenshot_vk = 0x7B;      // VK_F12
    std::vector<int> autoshot_seconds;  // crescente, sem repetição, de 1 a 3600
    LogLevel log_level = LogLevel::Info;
    bool safe_mode = false;
};

struct ConfigResult {
    Config config;
    std::vector<std::string> warnings;
};

using IniEntries = std::vector<std::pair<std::string, std::string>>;

// Interpreta as entradas da seção [pxhd]. Valor inválido vira o padrão e gera aviso.
ConfigResult parse_config(const IniEntries& entries);

// "F1".."F12", "HOME", "END", "INSERT", "PAUSE", "SCROLL" -> código de tecla virtual.
bool parse_vk_name(const std::string& name, unsigned& vk);

// Lê as linhas "chave=valor" de uma seção de um .ini (ANSI ou UTF-16 com BOM).
// Comentários (; ou #) e linhas sem '=' são ignorados. Arquivo ausente: lista vazia.
IniEntries read_ini_section(const std::wstring& path, const wchar_t* section);

}  // namespace pxhd
```

`dll/src/log.hpp`:

```cpp
#pragma once
#include <string>

#include "config.hpp"

namespace pxhd {

// Abre (e zera) o arquivo de log. Antes disso, as mensagens são descartadas.
void log_open(const std::wstring& path, LogLevel level);
void log_close();
void log_write(LogLevel level, const char* fmt, ...);

}  // namespace pxhd

#define PXHD_ERROR(...) ::pxhd::log_write(::pxhd::LogLevel::Error, __VA_ARGS__)
#define PXHD_INFO(...) ::pxhd::log_write(::pxhd::LogLevel::Info, __VA_ARGS__)
#define PXHD_DEBUG(...) ::pxhd::log_write(::pxhd::LogLevel::Debug, __VA_ARGS__)
```

`dll/tests/test_config.cpp`:

```cpp
#include <windows.h>

#include <fstream>

#include "config.hpp"
#include "test.hpp"
#include "test_util.hpp"

using namespace pxhd;

TEST(config_defaults_when_empty) {
    const auto r = parse_config({});
    CHECK(r.config.screenshot_vk == 0x7B);
    CHECK(r.config.autoshot_seconds.empty());
    CHECK(r.config.log_level == LogLevel::Info);
    CHECK(!r.config.safe_mode);
    CHECK(r.warnings.empty());
}

TEST(config_reads_valid_values) {
    const auto r = parse_config({{"screenshot_key", "F9"}, {"autoshot", "20, 5,60,5"}, {"log_level", "DEBUG"}, {"safe_mode", "1"}});
    CHECK(r.config.screenshot_vk == 0x78);
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 20, 60}));
    CHECK(r.config.log_level == LogLevel::Debug);
    CHECK(r.config.safe_mode);
    CHECK(r.warnings.empty());
}

TEST(config_invalid_values_fall_back_with_warning) {
    const auto r = parse_config({{"screenshot_key", "F13"}, {"log_level", "verbose"}, {"safe_mode", "sim"}});
    CHECK(r.config.screenshot_vk == 0x7B);
    CHECK(r.config.log_level == LogLevel::Info);
    CHECK(!r.config.safe_mode);
    CHECK(r.warnings.size() == 3);
}

TEST(config_autoshot_skips_bad_items) {
    const auto r = parse_config({{"autoshot", "5,abc,0,4000,10"}});
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 10}));
    CHECK(r.warnings.size() == 3);
}

TEST(config_unknown_key_warns) {
    const auto r = parse_config({{"msaa", "4"}});
    CHECK(r.warnings.size() == 1);
}

TEST(config_vk_names) {
    unsigned vk = 0;
    CHECK(parse_vk_name("f1", vk) && vk == 0x70);
    CHECK(parse_vk_name(" Home ", vk) && vk == 0x24);
    CHECK(!parse_vk_name("F0", vk));
    CHECK(!parse_vk_name("CTRL", vk));
}

TEST(config_reads_utf16_ini_file) {
    const std::wstring path = temp_file(L"pxhd_test.ini");
    // UTF-16 LE com BOM, como o setup grava
    const wchar_t content[] = L"\xFEFF; comentário\r\n[pxhd]\r\n; tecla\r\nscreenshot_key=F11\r\nautoshot=5,20\r\n";
    {
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char*>(content), sizeof(content) - sizeof(wchar_t));
    }
    const auto entries = read_ini_section(path, L"pxhd");
    DeleteFileW(path.c_str());
    CHECK(entries.size() == 2);
    const auto r = parse_config(entries);
    CHECK(r.config.screenshot_vk == 0x7A);
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 20}));
    CHECK(r.warnings.empty());
}

TEST(config_missing_file_gives_empty) {
    CHECK(read_ini_section(L"C:\\nao\\existe\\pxhd.ini", L"pxhd").empty());
}
```

`dll/tests/test_log.cpp`:

```cpp
#include <windows.h>

#include <fstream>
#include <sstream>

#include "log.hpp"
#include "test.hpp"
#include "test_util.hpp"

TEST(log_filters_by_level_and_writes_lines) {
    const std::wstring path = temp_file(L"pxhd_test.log");
    pxhd::log_open(path, pxhd::LogLevel::Info);
    PXHD_INFO("linha %d", 1);
    PXHD_DEBUG("não deve aparecer");
    PXHD_ERROR("erro %s", "x");
    pxhd::log_close();
    std::string text;
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream s;
        s << f.rdbuf();
        text = s.str();
    }
    DeleteFileW(path.c_str());
    CHECK(text.find("INFO  linha 1\r\n") != std::string::npos);
    CHECK(text.find("ERRO  erro x\r\n") != std::string::npos);
    CHECK(text.find("não deve") == std::string::npos);
}

TEST(log_ignores_writes_when_closed) {
    pxhd::log_close();
    PXHD_ERROR("ninguém escuta");  // não pode quebrar
    CHECK(true);
}
```

- [ ] **Step 3: Atualizar `dll/CMakeLists.txt`**

Arquivo completo:

```cmake
cmake_minimum_required(VERSION 3.20)
project(pickup_express_hd LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "O PickUp Express é 32 bits: configure com -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT estático: o d3d8.dll não depende do Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/d3d8to9)
set(UPSTREAM_SOURCES
  ${UPSTREAM}/source/d3d8to9.cpp
  ${UPSTREAM}/source/d3d8to9_base.cpp
  ${UPSTREAM}/source/d3d8to9_device.cpp
  ${UPSTREAM}/source/d3d8to9_index_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_surface.cpp
  ${UPSTREAM}/source/d3d8to9_swap_chain.cpp
  ${UPSTREAM}/source/d3d8to9_texture.cpp
  ${UPSTREAM}/source/d3d8to9_vertex_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_volume.cpp
  ${UPSTREAM}/source/d3d8types.cpp
  ${UPSTREAM}/source/interface_query.cpp
)

# Código nosso, testável sem o d3d8to9
add_library(pxhd_core STATIC
  src/config.cpp
  src/log.cpp
)
target_include_directories(pxhd_core PUBLIC src)
target_compile_definitions(pxhd_core PUBLIC UNICODE _UNICODE)
target_compile_options(pxhd_core PUBLIC /utf-8 PRIVATE /W4)

# O d3d8.dll: d3d8to9 (e, a partir da Task 5, os ganchos do mod)
add_library(d3d8 SHARED ${UPSTREAM_SOURCES} ${UPSTREAM}/res/d3d8.def)
target_include_directories(d3d8 PRIVATE ${UPSTREAM}/source ${UPSTREAM}/res)
target_compile_definitions(d3d8 PRIVATE $<$<CONFIG:Release>:D3D8TO9NOLOG>)
target_link_libraries(d3d8 PRIVATE pxhd_core d3d9)

enable_testing()

add_executable(pxhd_tests
  tests/test_main.cpp
  tests/test_config.cpp
  tests/test_log.cpp
)
target_link_libraries(pxhd_tests PRIVATE pxhd_core)
add_test(NAME pxhd_tests COMMAND pxhd_tests)
```

- [ ] **Step 4: Criar os `.cpp` vazios e ver os testes falharem**

Crie `dll/src/config.cpp` só com `#include "config.hpp"` e `dll/src/log.cpp` só com `#include "log.hpp"`.

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: o link do `pxhd_tests` falha com `LNK2019` (símbolos externos não resolvidos como `parse_config` e `log_open`).

- [ ] **Step 5: Implementar `dll/src/config.cpp`**

```cpp
#include "config.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>

#include "text.hpp"

namespace pxhd {
namespace {

std::string trim(const std::string& s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string to_upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

bool parse_int(const std::string& s, int& out) {
    if (s.empty() || s.size() > 9) return false;
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

std::vector<int> parse_autoshot(const std::string& value, std::vector<std::string>& warnings) {
    std::vector<int> secs;
    size_t start = 0;
    while (true) {
        const size_t comma = value.find(',', start);
        const std::string item = trim(value.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
        if (!item.empty()) {
            int s = 0;
            if (parse_int(item, s) && s >= 1 && s <= 3600) {
                secs.push_back(s);
            } else {
                warnings.push_back("autoshot: item inválido '" + item + "' ignorado");
            }
        }
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    std::sort(secs.begin(), secs.end());
    secs.erase(std::unique(secs.begin(), secs.end()), secs.end());
    if (secs.size() > 20) {
        secs.resize(20);
        warnings.push_back("autoshot: mais de 20 itens; só os 20 primeiros valem");
    }
    return secs;
}

}  // namespace

bool parse_vk_name(const std::string& name, unsigned& vk) {
    const std::string n = to_upper(trim(name));
    if (n.size() >= 2 && n.size() <= 3 && n[0] == 'F') {
        int f = 0;
        if (parse_int(n.substr(1), f) && f >= 1 && f <= 12) {
            vk = 0x70 + static_cast<unsigned>(f - 1);  // VK_F1..VK_F12
            return true;
        }
        return false;
    }
    static const std::pair<const char*, unsigned> named[] = {
        {"HOME", 0x24}, {"END", 0x23}, {"INSERT", 0x2D}, {"PAUSE", 0x13}, {"SCROLL", 0x91},
    };
    for (const auto& [key, code] : named) {
        if (n == key) {
            vk = code;
            return true;
        }
    }
    return false;
}

ConfigResult parse_config(const IniEntries& entries) {
    ConfigResult r;
    for (const auto& [raw_key, raw_value] : entries) {
        const std::string key = to_lower(trim(raw_key));
        const std::string value = trim(raw_value);
        if (key == "screenshot_key") {
            unsigned vk = 0;
            if (parse_vk_name(value, vk)) {
                r.config.screenshot_vk = vk;
            } else {
                r.warnings.push_back("screenshot_key inválida: '" + value + "' (usando F12)");
            }
        } else if (key == "autoshot") {
            r.config.autoshot_seconds = parse_autoshot(value, r.warnings);
        } else if (key == "log_level") {
            const std::string v = to_lower(value);
            if (v == "error") {
                r.config.log_level = LogLevel::Error;
            } else if (v == "info") {
                r.config.log_level = LogLevel::Info;
            } else if (v == "debug") {
                r.config.log_level = LogLevel::Debug;
            } else {
                r.warnings.push_back("log_level inválido: '" + value + "' (usando info)");
            }
        } else if (key == "safe_mode") {
            if (value == "0") {
                r.config.safe_mode = false;
            } else if (value == "1") {
                r.config.safe_mode = true;
            } else {
                r.warnings.push_back("safe_mode inválido: '" + value + "' (usando 0)");
            }
        } else {
            r.warnings.push_back("chave desconhecida: '" + trim(raw_key) + "'");
        }
    }
    return r;
}

IniEntries read_ini_section(const std::wstring& path, const wchar_t* section) {
    IniEntries out;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return out;
    std::wstring buf(32768, L'\0');
    const DWORD n = GetPrivateProfileSectionW(section, buf.data(), static_cast<DWORD>(buf.size()), path.c_str());
    size_t pos = 0;
    while (pos < n) {
        const std::wstring line(buf.c_str() + pos);
        pos += line.size() + 1;
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        out.emplace_back(to_utf8(line.substr(0, eq)), to_utf8(line.substr(eq + 1)));
    }
    return out;
}

}  // namespace pxhd
```

- [ ] **Step 6: Implementar `dll/src/log.cpp`**

```cpp
#include "log.hpp"

#include <share.h>
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace pxhd {
namespace {

std::mutex g_mutex;
FILE* g_file = nullptr;
LogLevel g_level = LogLevel::Info;
const char* const kNames[] = {"ERRO ", "INFO ", "DEBUG"};

}  // namespace

void log_open(const std::wstring& path, LogLevel level) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = _wfsopen(path.c_str(), L"wb", _SH_DENYWR);
    g_level = level;
}

void log_close() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = nullptr;
}

void log_write(LogLevel level, const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_file || static_cast<int>(level) > static_cast<int>(g_level)) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fprintf(g_file, "[%02u:%02u:%02u.%03u] %s ", static_cast<unsigned>(t.wHour), static_cast<unsigned>(t.wMinute),
                 static_cast<unsigned>(t.wSecond), static_cast<unsigned>(t.wMilliseconds), kNames[static_cast<int>(level)]);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(g_file, fmt, args);
    va_end(args);
    std::fputs("\r\n", g_file);
    std::fflush(g_file);
}

}  // namespace pxhd
```

- [ ] **Step 7: Compilar e ver os testes passarem**

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: a saída do `pxhd_tests` lista `ok` para os 10 testes, `10 testes, 0 falharam`, e o CTest mostra `100% tests passed, 0 tests failed out of 1`.

- [ ] **Step 8: Commit**

```powershell
git add dll/CMakeLists.txt dll/src/text.hpp dll/src/config.hpp dll/src/config.cpp dll/src/log.hpp dll/src/log.cpp dll/tests
git commit -m "pxhd_core: leitura do pxhd.ini, log e testes C++" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 4: Conversão de pixels e PNG

**Files:**
- Create: `dll/src/image.hpp`, `dll/src/image.cpp`, `dll/src/png_writer.hpp`, `dll/src/png_writer.cpp`
- Create: `dll/tests/test_image.cpp`, `dll/tests/test_png_writer.cpp`
- Modify: `dll/tests/test_util.hpp` (completo abaixo), `dll/CMakeLists.txt` (completo abaixo)

**Interfaces:**
- Consumes: `pxhd_core` e o framework de teste (Task 3).
- Produces:
  - `pxhd::to_bgra8(D3DFORMAT, const uint8_t* src, int pitch, int width, int height, std::vector<uint8_t>& out) -> bool`
  - `pxhd::write_png_bgra(const std::wstring& path, const uint8_t* bgra, int width, int height) -> bool`
  - Nos testes, `read_png_bgra(const std::wstring&, std::vector<uint8_t>&, UINT& w, UINT& h) -> bool`

- [ ] **Step 1: Escrever os headers e os testes**

`dll/src/image.hpp`:

```cpp
#pragma once
#include <d3d9.h>

#include <cstdint>
#include <vector>

namespace pxhd {

// Converte pixels de uma superfície D3D para BGRA 8 bits, com alpha sempre 255.
// Aceita A8R8G8B8, X8R8G8B8, R5G6B5, X1R5G5B5 e A1R5G5B5; outros formatos devolvem false e out vazio.
bool to_bgra8(D3DFORMAT format, const uint8_t* src, int pitch, int width, int height, std::vector<uint8_t>& out);

}  // namespace pxhd
```

`dll/src/png_writer.hpp`:

```cpp
#pragma once
#include <cstdint>
#include <string>

namespace pxhd {

// Grava BGRA 8 bits (largura*4 bytes por linha) como PNG usando o WIC do Windows.
bool write_png_bgra(const std::wstring& path, const uint8_t* bgra, int width, int height);

}  // namespace pxhd
```

`dll/tests/test_util.hpp` (completo, agora com a leitura de PNG):

```cpp
#pragma once
#include <windows.h>
#include <wincodec.h>

#include <cstdint>
#include <string>
#include <vector>

// Caminho de um arquivo temporário para os testes.
inline std::wstring temp_file(const wchar_t* name) {
    wchar_t dir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, dir);
    return std::wstring(dir) + name;
}

// Lê um PNG com o WIC e devolve BGRA 8 bits.
inline bool read_png_bgra(const std::wstring& path, std::vector<uint8_t>& out, UINT& width, UINT& height) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) &&
        SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom))) {
        out.resize(static_cast<size_t>(width) * height * 4);
        ok = SUCCEEDED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(out.size()), out.data()));
    }
    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (factory) factory->Release();
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}
```

`dll/tests/test_image.cpp`:

```cpp
#include "image.hpp"
#include "test.hpp"

TEST(image_r5g6b5_with_pitch) {
    // 2x2 com pitch 6: 2 bytes de sobra em cada linha
    const uint8_t src[] = {
        0x00, 0xF8, 0xE0, 0x07, 0xAA, 0xAA,  // vermelho, verde, sobra
        0x1F, 0x00, 0x00, 0x00, 0xAA, 0xAA,  // azul, preto, sobra
    };
    std::vector<uint8_t> out;
    CHECK(pxhd::to_bgra8(D3DFMT_R5G6B5, src, 6, 2, 2, out));
    const std::vector<uint8_t> expected = {
        0, 0, 255, 255, 0, 255, 0, 255,
        255, 0, 0, 255, 0, 0, 0, 255,
    };
    CHECK(out == expected);
}

TEST(image_x8r8g8b8_forces_alpha) {
    const uint8_t src[] = {10, 20, 30, 0};
    std::vector<uint8_t> out;
    CHECK(pxhd::to_bgra8(D3DFMT_X8R8G8B8, src, 4, 1, 1, out));
    CHECK((out == std::vector<uint8_t>{10, 20, 30, 255}));
}

TEST(image_x1r5g5b5) {
    const uint8_t src[] = {0x00, 0x7C, 0xE0, 0x03, 0x1F, 0x00, 0x10, 0x42};
    std::vector<uint8_t> out;
    CHECK(pxhd::to_bgra8(D3DFMT_X1R5G5B5, src, 8, 4, 1, out));
    const std::vector<uint8_t> expected = {
        0, 0, 255, 255, 0, 255, 0, 255, 255, 0, 0, 255, 132, 132, 132, 255,
    };
    CHECK(out == expected);
}

TEST(image_rejects_unsupported_format) {
    const uint8_t src[] = {0};
    std::vector<uint8_t> out{1, 2, 3};
    CHECK(!pxhd::to_bgra8(D3DFMT_A8, src, 1, 1, 1, out));
    CHECK(out.empty());
}
```

`dll/tests/test_png_writer.cpp`:

```cpp
#include <algorithm>

#include "png_writer.hpp"
#include "test.hpp"
#include "test_util.hpp"

TEST(png_roundtrip_2x2) {
    const uint8_t bgra[] = {
        255, 0, 0, 255, 0, 255, 0, 255,
        0, 0, 255, 255, 10, 20, 30, 255,
    };
    const std::wstring path = temp_file(L"pxhd_test.png");
    CHECK(pxhd::write_png_bgra(path, bgra, 2, 2));
    std::vector<uint8_t> back;
    UINT w = 0, h = 0;
    CHECK(read_png_bgra(path, back, w, h));
    DeleteFileW(path.c_str());
    CHECK(w == 2 && h == 2);
    CHECK(back.size() == sizeof(bgra) && std::equal(back.begin(), back.end(), bgra));
}

TEST(png_rejects_bad_input) {
    const uint8_t px[4] = {0, 0, 0, 255};
    CHECK(!pxhd::write_png_bgra(temp_file(L"pxhd_bad.png"), nullptr, 2, 2));
    CHECK(!pxhd::write_png_bgra(temp_file(L"pxhd_bad.png"), px, 0, 1));
}
```

- [ ] **Step 2: Atualizar `dll/CMakeLists.txt`**

Arquivo completo. Mudam a lista de `pxhd_core`, o link com `windowscodecs` e os testes:

```cmake
cmake_minimum_required(VERSION 3.20)
project(pickup_express_hd LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "O PickUp Express é 32 bits: configure com -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT estático: o d3d8.dll não depende do Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/d3d8to9)
set(UPSTREAM_SOURCES
  ${UPSTREAM}/source/d3d8to9.cpp
  ${UPSTREAM}/source/d3d8to9_base.cpp
  ${UPSTREAM}/source/d3d8to9_device.cpp
  ${UPSTREAM}/source/d3d8to9_index_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_surface.cpp
  ${UPSTREAM}/source/d3d8to9_swap_chain.cpp
  ${UPSTREAM}/source/d3d8to9_texture.cpp
  ${UPSTREAM}/source/d3d8to9_vertex_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_volume.cpp
  ${UPSTREAM}/source/d3d8types.cpp
  ${UPSTREAM}/source/interface_query.cpp
)

# Código nosso, testável sem o d3d8to9
add_library(pxhd_core STATIC
  src/config.cpp
  src/log.cpp
  src/image.cpp
  src/png_writer.cpp
)
target_include_directories(pxhd_core PUBLIC src)
target_compile_definitions(pxhd_core PUBLIC UNICODE _UNICODE)
target_compile_options(pxhd_core PUBLIC /utf-8 PRIVATE /W4)
target_link_libraries(pxhd_core PUBLIC windowscodecs)

# O d3d8.dll: d3d8to9 (e, a partir da Task 5, os ganchos do mod)
add_library(d3d8 SHARED ${UPSTREAM_SOURCES} ${UPSTREAM}/res/d3d8.def)
target_include_directories(d3d8 PRIVATE ${UPSTREAM}/source ${UPSTREAM}/res)
target_compile_definitions(d3d8 PRIVATE $<$<CONFIG:Release>:D3D8TO9NOLOG>)
target_link_libraries(d3d8 PRIVATE pxhd_core d3d9)

enable_testing()

add_executable(pxhd_tests
  tests/test_main.cpp
  tests/test_config.cpp
  tests/test_log.cpp
  tests/test_image.cpp
  tests/test_png_writer.cpp
)
target_link_libraries(pxhd_tests PRIVATE pxhd_core)
add_test(NAME pxhd_tests COMMAND pxhd_tests)
```

- [ ] **Step 3: Criar os `.cpp` vazios e ver os testes falharem**

Crie `dll/src/image.cpp` só com `#include "image.hpp"` e `dll/src/png_writer.cpp` só com `#include "png_writer.hpp"`.

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: `LNK2019` para `to_bgra8` e `write_png_bgra`.

- [ ] **Step 4: Implementar `dll/src/image.cpp`**

```cpp
#include "image.hpp"

namespace pxhd {
namespace {

inline uint8_t expand5(unsigned v) { return static_cast<uint8_t>((v << 3) | (v >> 2)); }
inline uint8_t expand6(unsigned v) { return static_cast<uint8_t>((v << 2) | (v >> 4)); }

bool supported(D3DFORMAT f) {
    return f == D3DFMT_A8R8G8B8 || f == D3DFMT_X8R8G8B8 || f == D3DFMT_R5G6B5 || f == D3DFMT_X1R5G5B5 ||
           f == D3DFMT_A1R5G5B5;
}

}  // namespace

bool to_bgra8(D3DFORMAT format, const uint8_t* src, int pitch, int width, int height, std::vector<uint8_t>& out) {
    out.clear();
    if (!src || width <= 0 || height <= 0 || !supported(format)) return false;
    out.resize(static_cast<size_t>(width) * height * 4);
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = src + static_cast<size_t>(y) * pitch;
        uint8_t* dst = out.data() + static_cast<size_t>(y) * width * 4;
        for (int x = 0; x < width; ++x, dst += 4) {
            if (format == D3DFMT_A8R8G8B8 || format == D3DFMT_X8R8G8B8) {
                dst[0] = row[x * 4 + 0];
                dst[1] = row[x * 4 + 1];
                dst[2] = row[x * 4 + 2];
            } else {
                const unsigned p = row[x * 2] | (row[x * 2 + 1] << 8);
                if (format == D3DFMT_R5G6B5) {
                    dst[0] = expand5(p & 0x1F);
                    dst[1] = expand6((p >> 5) & 0x3F);
                    dst[2] = expand5((p >> 11) & 0x1F);
                } else {  // X1R5G5B5 e A1R5G5B5
                    dst[0] = expand5(p & 0x1F);
                    dst[1] = expand5((p >> 5) & 0x1F);
                    dst[2] = expand5((p >> 10) & 0x1F);
                }
            }
            dst[3] = 255;
        }
    }
    return true;
}

}  // namespace pxhd
```

- [ ] **Step 5: Implementar `dll/src/png_writer.cpp`**

```cpp
#include "png_writer.hpp"

#include <windows.h>
#include <wincodec.h>

namespace pxhd {
namespace {

template <typename T>
struct ComPtr {
    T* p = nullptr;
    ~ComPtr() {
        if (p) p->Release();
    }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
};

}  // namespace

bool write_png_bgra(const std::wstring& path, const uint8_t* bgra, int width, int height) {
    if (!bgra || width <= 0 || height <= 0) return false;
    // S_OK/S_FALSE: iniciamos o COM e desfazemos no fim. RPC_E_CHANGED_MODE: já estava iniciado.
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> encoder;
        ComPtr<IWICBitmapFrameEncode> frame;
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        const UINT w = static_cast<UINT>(width);
        const UINT h = static_cast<UINT>(height);
        ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory.p))) &&
             SUCCEEDED(factory->CreateStream(&stream)) &&
             SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
             SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
             SUCCEEDED(encoder->Initialize(stream.p, WICBitmapEncoderNoCache)) &&
             SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
             SUCCEEDED(frame->SetSize(w, h)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
             IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA) &&
             SUCCEEDED(frame->WritePixels(h, w * 4, w * h * 4, const_cast<BYTE*>(bgra))) &&
             SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    }
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}

}  // namespace pxhd
```

- [ ] **Step 6: Compilar e ver os testes passarem**

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: `16 testes, 0 falharam` no `pxhd_tests`, e o CTest com `100% tests passed, 0 tests failed out of 1`.

- [ ] **Step 7: Commit**

```powershell
git add dll/CMakeLists.txt dll/src/image.hpp dll/src/image.cpp dll/src/png_writer.hpp dll/src/png_writer.cpp dll/tests
git commit -m "Conversão de pixels D3D para BGRA e PNG via WIC" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 5: Captura, ganchos e fork do d3d8to9

**Files:**
- Create: `dll/src/capture.hpp`, `dll/src/capture.cpp`, `dll/src/version.hpp`, `dll/src/pxhd.hpp`, `dll/src/pxhd.cpp`, `dll/tests/smoke_device.cpp`, `third_party/d3d8to9/PXHD-CHANGES.md`
- Modify: `third_party/d3d8to9/source/d3d8to9.cpp`, `third_party/d3d8to9/source/d3d8to9_base.cpp`, `third_party/d3d8to9/source/d3d8to9_device.cpp`, `dll/CMakeLists.txt`

**Interfaces:**
- Consumes: `parse_config`, `read_ini_section`, `log_*`, `to_utf8`, `to_bgra8`, `write_png_bgra` (Tasks 3 e 4); os ponteiros globais `D3DXAssembleShader`, `D3DXDisassembleShader` e `D3DXLoadSurfaceFromSurface` e os tipos `PFN_D3DX*` do `d3dx9.hpp` do d3d8to9.
- Produces (`dll/src/pxhd.hpp`, chamados pelo fork):
  - `pxhd::on_create8()`
  - `pxhd::before_create_device(const D3DPRESENT_PARAMETERS&, UINT adapter, DWORD behavior)`
  - `pxhd::on_device_created(IDirect3DDevice9*, const D3DPRESENT_PARAMETERS&)`
  - `pxhd::before_reset(const D3DPRESENT_PARAMETERS&)`
  - `pxhd::on_present(IDirect3DDevice9*)`
  - A classe `pxhd::Capture`.
  - **Linhas do log que a Task 8 procura:** `CreateDevice:`, `device criado` e `screenshot salvo: <caminho>`.
  - **Arquivos:** os screenshots `screenshots\autoshot_<N>s.png` e `screenshots\pxhd_<data-hora>_<n>.png`.

- [ ] **Step 1: Escrever os headers**

`dll/src/version.hpp`:

```cpp
#pragma once
#define PXHD_VERSION "0.1.0"
```

`dll/src/capture.hpp`:

```cpp
#pragma once
#include <d3d9.h>

#include <string>
#include <vector>

namespace pxhd {

// Screenshot do back buffer por tecla (só com a janela do jogo em foco) e em momentos fixos (autoshot).
// Enquanto configure() não for chamado, não faz nada (safe_mode).
class Capture {
public:
    void configure(unsigned screenshot_vk, std::vector<int> autoshot_seconds, std::wstring out_dir);
    void on_device_created();
    void on_present(IDirect3DDevice9* device);

private:
    bool save_backbuffer(IDirect3DDevice9* device, const std::wstring& path);
    std::wstring next_manual_name();

    bool enabled_ = false;
    unsigned vk_ = 0;
    std::vector<int> autoshot_;
    size_t next_autoshot_ = 0;
    std::wstring dir_;
    ULONGLONG device_tick_ = 0;
    bool key_was_down_ = false;
    int manual_count_ = 0;
};

}  // namespace pxhd
```

`dll/src/pxhd.hpp`:

```cpp
#pragma once
#include <d3d9.h>

// Ganchos que o fork do d3d8to9 chama (ver third_party/d3d8to9/PXHD-CHANGES.md).
namespace pxhd {

// Início do Direct3DCreate8 (vale só na primeira chamada): lê o pxhd.ini, abre o pxhd.log e,
// sem o d3dx9_43.dll, instala substitutos para o d3d8to9 não abortar.
void on_create8();
// Parâmetros D3D9 já convertidos, antes de criar o device.
void before_create_device(const D3DPRESENT_PARAMETERS& pp, UINT adapter, DWORD behavior);
// Device D3D9 criado com sucesso.
void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp);
// Antes de cada Reset, com os parâmetros já convertidos.
void before_reset(const D3DPRESENT_PARAMETERS& pp);
// Antes de cada Present.
void on_present(IDirect3DDevice9* device);

}  // namespace pxhd
```

- [ ] **Step 2: Escrever o smoke test (falha primeiro)**

`dll/tests/smoke_device.cpp`:

```cpp
#include <windows.h>
#include <d3d9.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "d3dx9.hpp"
#include "pxhd.hpp"
#include "test.hpp"
#include "test_util.hpp"

// No d3d8.dll esses ponteiros são definidos pelo d3d8to9.cpp; o smoke test não usa o d3d8to9.
PFN_D3DXAssembleShader D3DXAssembleShader = nullptr;
PFN_D3DXDisassembleShader D3DXDisassembleShader = nullptr;
PFN_D3DXLoadSurfaceFromSurface D3DXLoadSurfaceFromSurface = nullptr;

namespace {

std::wstring exe_dir() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring s(path, n);
    return s.substr(0, s.find_last_of(L"\\/"));
}

std::string read_all(const std::wstring& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

}  // namespace

// Cria um device D3D9 de verdade, passa pelos ganchos e confere log e autoshot.
TEST(smoke_device_autoshot_and_log) {
    const std::wstring dir = exe_dir();
    const std::wstring shot = dir + L"\\screenshots\\autoshot_1s.png";
    DeleteFileW(shot.c_str());
    {
        std::ofstream ini(dir + L"\\pxhd.ini", std::ios::binary);
        ini << "[pxhd]\r\nautoshot=1\r\nlog_level=debug\r\n";
    }
    pxhd::on_create8();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"pxhd_smoke";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowW(L"pxhd_smoke", L"pxhd smoke", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr,
                              wc.hInstance, nullptr);
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    CHECK(hwnd != nullptr);
    CHECK(d3d != nullptr);
    if (!hwnd || !d3d) return;

    D3DPRESENT_PARAMETERS pp = {};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth = 320;
    pp.BackBufferHeight = 240;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.hDeviceWindow = hwnd;
    pxhd::before_create_device(pp, D3DADAPTER_DEFAULT, D3DCREATE_SOFTWARE_VERTEXPROCESSING);
    IDirect3DDevice9* dev = nullptr;
    const HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
    CHECK(SUCCEEDED(hr));
    if (SUCCEEDED(hr)) {
        pxhd::on_device_created(dev, pp);
        const ULONGLONG start = GetTickCount64();
        while (GetTickCount64() - start < 1600) {
            dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 128, 255), 1.0f, 0);
            pxhd::on_present(dev);
            dev->Present(nullptr, nullptr, nullptr, nullptr);
            Sleep(16);
        }
        dev->Release();
    }
    d3d->Release();
    DestroyWindow(hwnd);

    std::vector<uint8_t> px;
    UINT w = 0, h = 0;
    CHECK(read_png_bgra(shot, px, w, h));
    CHECK(w == 320 && h == 240);
    if (px.size() == static_cast<size_t>(w) * h * 4 && w && h) {
        const size_t center = (static_cast<size_t>(h / 2) * w + w / 2) * 4;
        CHECK(px[center + 0] == 255 && px[center + 1] == 128 && px[center + 2] == 0);  // B, G, R
    }
    const std::string log = read_all(dir + L"\\pxhd.log");
    CHECK(log.find("CreateDevice:") != std::string::npos);
    CHECK(log.find("device criado") != std::string::npos);
    CHECK(log.find("autoshot_1s.png") != std::string::npos);
}
```

- [ ] **Step 3: Atualizar `dll/CMakeLists.txt` (versão final da fase 1)**

```cmake
cmake_minimum_required(VERSION 3.20)
project(pickup_express_hd LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "O PickUp Express é 32 bits: configure com -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT estático: o d3d8.dll não depende do Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/d3d8to9)
set(UPSTREAM_SOURCES
  ${UPSTREAM}/source/d3d8to9.cpp
  ${UPSTREAM}/source/d3d8to9_base.cpp
  ${UPSTREAM}/source/d3d8to9_device.cpp
  ${UPSTREAM}/source/d3d8to9_index_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_surface.cpp
  ${UPSTREAM}/source/d3d8to9_swap_chain.cpp
  ${UPSTREAM}/source/d3d8to9_texture.cpp
  ${UPSTREAM}/source/d3d8to9_vertex_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_volume.cpp
  ${UPSTREAM}/source/d3d8types.cpp
  ${UPSTREAM}/source/interface_query.cpp
)

# Código nosso, testável sem o d3d8to9
add_library(pxhd_core STATIC
  src/config.cpp
  src/log.cpp
  src/image.cpp
  src/png_writer.cpp
  src/capture.cpp
)
target_include_directories(pxhd_core PUBLIC src)
target_compile_definitions(pxhd_core PUBLIC UNICODE _UNICODE)
target_compile_options(pxhd_core PUBLIC /utf-8 PRIVATE /W4)
target_link_libraries(pxhd_core PUBLIC d3d9 windowscodecs)

# O d3d8.dll: d3d8to9 + os ganchos do mod
add_library(d3d8 SHARED ${UPSTREAM_SOURCES} ${UPSTREAM}/res/d3d8.def src/pxhd.cpp)
target_include_directories(d3d8 PRIVATE ${UPSTREAM}/source ${UPSTREAM}/res)
target_compile_definitions(d3d8 PRIVATE $<$<CONFIG:Release>:D3D8TO9NOLOG>)
target_link_libraries(d3d8 PRIVATE pxhd_core)

enable_testing()

add_executable(pxhd_tests
  tests/test_main.cpp
  tests/test_config.cpp
  tests/test_log.cpp
  tests/test_image.cpp
  tests/test_png_writer.cpp
)
target_link_libraries(pxhd_tests PRIVATE pxhd_core)
add_test(NAME pxhd_tests COMMAND pxhd_tests)

# Cria um device D3D9 de verdade: precisa de GPU e de uma sessão com área de trabalho
add_executable(pxhd_smoke tests/test_main.cpp tests/smoke_device.cpp src/pxhd.cpp)
target_include_directories(pxhd_smoke PRIVATE ${UPSTREAM}/source)
target_link_libraries(pxhd_smoke PRIVATE pxhd_core)
add_test(NAME pxhd_smoke COMMAND pxhd_smoke)
```

- [ ] **Step 4: Criar `.cpp` vazios e ver falhar**

Crie `dll/src/capture.cpp` só com `#include "capture.hpp"` e `dll/src/pxhd.cpp` só com `#include "pxhd.hpp"`.

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: o link do `pxhd_smoke` falha com `LNK2019` para `pxhd::on_create8` e as outras funções do gancho.

- [ ] **Step 5: Implementar `dll/src/capture.cpp`**

```cpp
#include "capture.hpp"

#include <windows.h>

#include "image.hpp"
#include "log.hpp"
#include "png_writer.hpp"
#include "text.hpp"

namespace pxhd {
namespace {

bool our_window_has_focus() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

}  // namespace

void Capture::configure(unsigned screenshot_vk, std::vector<int> autoshot_seconds, std::wstring out_dir) {
    enabled_ = true;
    vk_ = screenshot_vk;
    autoshot_ = std::move(autoshot_seconds);
    next_autoshot_ = 0;
    dir_ = std::move(out_dir);
}

void Capture::on_device_created() {
    device_tick_ = GetTickCount64();
    next_autoshot_ = 0;
}

void Capture::on_present(IDirect3DDevice9* device) {
    if (!enabled_ || !device) return;
    const bool down = (GetAsyncKeyState(static_cast<int>(vk_)) & 0x8000) != 0;
    if (down && !key_was_down_ && our_window_has_focus()) {
        save_backbuffer(device, next_manual_name());
    }
    key_was_down_ = down;
    if (next_autoshot_ < autoshot_.size() && device_tick_ != 0) {
        const ULONGLONG due = static_cast<ULONGLONG>(autoshot_[next_autoshot_]) * 1000;
        if (GetTickCount64() - device_tick_ >= due) {
            save_backbuffer(device, dir_ + L"\\autoshot_" + std::to_wstring(autoshot_[next_autoshot_]) + L"s.png");
            ++next_autoshot_;
        }
    }
}

std::wstring Capture::next_manual_name() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf_s(name, L"\\pxhd_%04u%02u%02u-%02u%02u%02u_%d.png", static_cast<unsigned>(t.wYear), static_cast<unsigned>(t.wMonth),
               static_cast<unsigned>(t.wDay), static_cast<unsigned>(t.wHour), static_cast<unsigned>(t.wMinute),
               static_cast<unsigned>(t.wSecond), ++manual_count_);
    return dir_ + name;
}

bool Capture::save_backbuffer(IDirect3DDevice9* device, const std::wstring& path) {
    CreateDirectoryW(dir_.c_str(), nullptr);
    IDirect3DSurface9* back = nullptr;
    IDirect3DSurface9* resolved = nullptr;
    IDirect3DSurface9* sysmem = nullptr;
    D3DSURFACE_DESC desc = {};
    bool ok = false;
    if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && SUCCEEDED(back->GetDesc(&desc))) {
        IDirect3DSurface9* source = back;
        if (desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
            // Com MSAA o back buffer precisa ser resolvido antes de ser lido
            source = nullptr;
            if (SUCCEEDED(device->CreateRenderTarget(desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE,
                                                     &resolved, nullptr)) &&
                SUCCEEDED(device->StretchRect(back, nullptr, resolved, nullptr, D3DTEXF_NONE))) {
                source = resolved;
            }
        }
        if (source &&
            SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &sysmem, nullptr)) &&
            SUCCEEDED(device->GetRenderTargetData(source, sysmem))) {
            D3DLOCKED_RECT lr = {};
            if (SUCCEEDED(sysmem->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
                std::vector<uint8_t> bgra;
                const int w = static_cast<int>(desc.Width);
                const int h = static_cast<int>(desc.Height);
                if (to_bgra8(desc.Format, static_cast<const uint8_t*>(lr.pBits), lr.Pitch, w, h, bgra)) {
                    ok = write_png_bgra(path, bgra.data(), w, h);
                }
                sysmem->UnlockRect();
            }
        }
    }
    if (sysmem) sysmem->Release();
    if (resolved) resolved->Release();
    if (back) back->Release();
    if (ok) {
        PXHD_INFO("screenshot salvo: %s (%ux%u, formato %d)", to_utf8(path).c_str(), desc.Width, desc.Height,
                  static_cast<int>(desc.Format));
    } else {
        PXHD_ERROR("falha ao salvar o screenshot %s (formato %d)", to_utf8(path).c_str(), static_cast<int>(desc.Format));
    }
    return ok;
}

}  // namespace pxhd
```

- [ ] **Step 6: Implementar `dll/src/pxhd.cpp`**

```cpp
#include "pxhd.hpp"

#include <windows.h>

#include <mutex>
#include <string>

#include "capture.hpp"
#include "config.hpp"
#include "d3dx9.hpp"  // do d3d8to9: tipos PFN_D3DX* e os três ponteiros globais
#include "log.hpp"
#include "text.hpp"
#include "version.hpp"

namespace pxhd {
namespace {

std::once_flag g_once;
Capture g_capture;

std::wstring exe_dir() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring s(path, n);
    const size_t slash = s.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring(L".") : s.substr(0, slash);
}

// Substitutos para quando o d3dx9_43.dll não existe: o d3d8to9 deixa de abortar e só o que
// depende dele (shaders programáveis, CopyRects) falha. Em 32 bits, todos esses parâmetros têm 4 bytes.
HRESULT WINAPI d3dx_stub4(void*, void*, void*, void*) { return E_NOTIMPL; }
HRESULT WINAPI d3dx_stub7(void*, void*, void*, void*, void*, void*, void*) { return E_NOTIMPL; }
HRESULT WINAPI d3dx_stub8(void*, void*, void*, void*, void*, void*, void*, void*) { return E_NOTIMPL; }

void log_params(const char* what, const D3DPRESENT_PARAMETERS& pp) {
    PXHD_INFO("%s: %ux%u formato=%d buffers=%u msaa=%d swap=%d janela=%d refresh=%u intervalo=0x%X zbuffer=%d formato_z=%d",
              what, pp.BackBufferWidth, pp.BackBufferHeight, static_cast<int>(pp.BackBufferFormat), pp.BackBufferCount,
              static_cast<int>(pp.MultiSampleType), static_cast<int>(pp.SwapEffect), pp.Windowed ? 1 : 0,
              pp.FullScreen_RefreshRateInHz, pp.PresentationInterval, pp.EnableAutoDepthStencil ? 1 : 0,
              static_cast<int>(pp.AutoDepthStencilFormat));
}

}  // namespace

void on_create8() {
    std::call_once(g_once, [] {
        const std::wstring dir = exe_dir();
        const ConfigResult cfg = parse_config(read_ini_section(dir + L"\\pxhd.ini", L"pxhd"));
        const Config& c = cfg.config;
        log_open(dir + L"\\pxhd.log", c.log_level);
        PXHD_INFO("PickUp Express HD %s (d3d8.dll)", PXHD_VERSION);
        PXHD_INFO("pasta do jogo: %s", to_utf8(dir).c_str());
        for (const std::string& w : cfg.warnings) PXHD_ERROR("pxhd.ini: %s", w.c_str());
        PXHD_INFO("config: screenshot_key=0x%02X autoshot=%u item(ns) log_level=%d safe_mode=%d", c.screenshot_vk,
                  static_cast<unsigned>(c.autoshot_seconds.size()), static_cast<int>(c.log_level), c.safe_mode ? 1 : 0);
        if (c.safe_mode) {
            PXHD_INFO("safe_mode=1: recursos do mod desligados, só a conversão D3D8->D3D9");
        } else {
            g_capture.configure(c.screenshot_vk, c.autoshot_seconds, dir + L"\\screenshots");
        }
        if (!LoadLibraryW(L"d3dx9_43.dll")) {
            D3DXAssembleShader = reinterpret_cast<PFN_D3DXAssembleShader>(&d3dx_stub7);
            D3DXDisassembleShader = reinterpret_cast<PFN_D3DXDisassembleShader>(&d3dx_stub4);
            D3DXLoadSurfaceFromSurface = reinterpret_cast<PFN_D3DXLoadSurfaceFromSurface>(&d3dx_stub8);
            PXHD_ERROR("d3dx9_43.dll não encontrado: shaders programáveis e CopyRects ficam desativados");
        }
    });
}

void before_create_device(const D3DPRESENT_PARAMETERS& pp, UINT adapter, DWORD behavior) {
    PXHD_INFO("CreateDevice no adaptador %u, flags=0x%X", adapter, behavior);
    log_params("CreateDevice", pp);
}

void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp) {
    (void)device;  // a fase 2 usa
    PXHD_INFO("device criado (%ux%u)", pp.BackBufferWidth, pp.BackBufferHeight);
    g_capture.on_device_created();
}

void before_reset(const D3DPRESENT_PARAMETERS& pp) {
    log_params("Reset", pp);
}

void on_present(IDirect3DDevice9* device) {
    g_capture.on_present(device);
}

}  // namespace pxhd
```

- [ ] **Step 7: Compilar e ver o smoke test passar**

Run: `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`
Esperado: `pxhd_smoke` com `1 testes, 0 falharam` e o CTest com `100% tests passed, 0 tests failed out of 2`.

O `d3d8.dll` também compila, porque o `pxhd.cpp` já está no target, mas o upstream ainda não chama os ganchos.

- [ ] **Step 8: Aplicar as mudanças no fork do d3d8to9**

São seis linhas e três `#include`. Cada edição é feita **dentro da função indicada**:

1. **`third_party/d3d8to9/source/d3d8to9.cpp`**
   - Logo depois de `#include "d3d8to9.hpp"`, acrescente `#include "pxhd.hpp"`.
   - Em `extern "C" IDirect3D8 *WINAPI Direct3DCreate8(UINT SDKVersion)`, insira como **primeira instrução do corpo**, logo após a `{`:

     ```cpp
     	pxhd::on_create8();
     ```

2. **`third_party/d3d8to9/source/d3d8to9_base.cpp`**
   - Logo depois de `#include "d3d8to9.hpp"`, acrescente `#include "pxhd.hpp"`.
   - Em `Direct3D8::CreateDevice`, na linha seguinte a `ConvertPresentParameters(*pPresentationParameters, PresentParams);`:

     ```cpp
     	pxhd::before_create_device(PresentParams, Adapter, BehaviorFlags);
     ```

   - Ainda em `Direct3D8::CreateDevice`, na linha anterior a `*ppReturnedDeviceInterface = new Direct3DDevice8(`:

     ```cpp
     	pxhd::on_device_created(DeviceInterface, PresentParams);
     ```

3. **`third_party/d3d8to9/source/d3d8to9_device.cpp`**
   - Logo depois de `#include "d3d8to9.hpp"`, acrescente `#include "pxhd.hpp"`.
   - Em `Direct3DDevice8::Present`, na linha anterior a `return ProxyInterface->Present(pSourceRect, pDestRect, hDestWindowOverride, nullptr);`:

     ```cpp
     	pxhd::on_present(ProxyInterface);
     ```

   - Em `Direct3DDevice8::Reset`, na linha seguinte a `ConvertPresentParameters(*pPresentationParameters, PresentParams);`. Só dentro do `Reset`: se a mesma linha aparecer em outra função, como `CreateAdditionalSwapChain`, deixe essa outra como está.

     ```cpp
     	pxhd::before_reset(PresentParams);
     ```

Confira:

```powershell
Select-String -Path third_party/d3d8to9/source/*.cpp -Pattern 'pxhd' | Select-Object Filename, LineNumber, Line
```

Esperado: 9 linhas, sendo 3 `#include "pxhd.hpp"` e as 6 chamadas acima, nos arquivos indicados.

- [ ] **Step 9: Documentar o fork**

`third_party/d3d8to9/PXHD-CHANGES.md`:

```markdown
# Mudanças do PickUp Express HD sobre o d3d8to9

Origem e commit: ver `UPSTREAM.md`. Toda mudança só chama funções de `dll/src/pxhd.hpp`.

| Arquivo | Onde | Mudança |
|---|---|---|
| `source/d3d8to9.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9.cpp` | início de `Direct3DCreate8` | `pxhd::on_create8();` |
| `source/d3d8to9_base.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9_base.cpp` | `Direct3D8::CreateDevice`, depois de `ConvertPresentParameters` | `pxhd::before_create_device(PresentParams, Adapter, BehaviorFlags);` |
| `source/d3d8to9_base.cpp` | `Direct3D8::CreateDevice`, antes de `new Direct3DDevice8(` | `pxhd::on_device_created(DeviceInterface, PresentParams);` |
| `source/d3d8to9_device.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Present`, antes do `return` | `pxhd::on_present(ProxyInterface);` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Reset`, depois de `ConvertPresentParameters` | `pxhd::before_reset(PresentParams);` |

Sem o `d3dx9_43.dll`, o `pxhd::on_create8` preenche os três ponteiros D3DX com funções que devolvem `E_NOTIMPL`. Assim o upstream não mostra o `MessageBox` nem aborta.
```

- [ ] **Step 10: Compilar tudo e conferir a DLL**

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build.ps1
python -c "from tools.pe import pe_machine, pe_exports; p='build/Release/d3d8.dll'; print(hex(pe_machine(p)), sorted(pe_exports(p)))"
```

Esperado:
- `100% tests passed, 0 tests failed out of 2`.
- `0x14c ['DebugSetMute', 'Direct3DCreate8', 'ValidatePixelShader', 'ValidateVertexShader']`.

- [ ] **Step 11: Commit**

```powershell
git add dll third_party/d3d8to9
git commit -m "Ganchos no fork do d3d8to9: log, screenshot por tecla e autoshot" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 6: `setup.py`

**Files:**
- Create: `tools/setup.py`, `tests/test_setup.py`

**Interfaces:**
- Consumes: `tools.pe` (Task 2) e o `build/Release/d3d8.dll` (Task 5) como `--dll` padrão.
- Produces:
  - `tools.setup.run_setup(game_dir, out_dir, dll, force, expected=KNOWN_FILES) -> list[str]`
  - `tools.setup.main(argv) -> int`, que devolve 0 em caso de sucesso e 2 em erro de uso ou validação.
  - `SetupError`, `KNOWN_FILES`, `verify_game`, `check_paths`, `install_dll` e `launcher_text`.
  - **Na cópia:** `d3d8.dll`, `pxhd.ini`, `Jogar.bat`, `Jogar em janela.bat` e `setup-report.txt`.

- [ ] **Step 1: Escrever os testes (falham primeiro)**

`tests/test_setup.py`:

```python
import hashlib
import os
import stat
from pathlib import Path

import pytest

from tools import setup as hd

SYS_D3D8 = Path(r"C:\Windows\SysWOW64\d3d8.dll")  # DLL 32 bits que exporta Direct3DCreate8
needs_sys_dll = pytest.mark.skipif(not SYS_D3D8.exists(), reason="precisa do Windows 64 bits")
GAME = os.environ.get("PXHD_GAME_DIR")


def make_game(root: Path) -> tuple[Path, dict[str, str]]:
    game = root / "Pickup Express"
    (game / "Menu").mkdir(parents=True)
    files = {"Pickup.exe": b"exe", "Cc.dll": b"cc", "gtDirect3D8.dll": b"gt"}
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
    report = hd.run_setup(game, out, SYS_D3D8, force=False, expected=expected)
    assert {p: p.stat().st_mtime_ns for p in game.rglob("*")} == before
    assert (out / "Menu" / "back.gti").read_bytes() == b"gti"
    assert os.access(out / "Pickup.exe", os.W_OK)
    assert (out / "d3d8.dll").read_bytes() == SYS_D3D8.read_bytes()
    ini = (out / "pxhd.ini").read_bytes()
    assert ini[:2] == b"\xff\xfe"
    assert "screenshot_key=F12" in ini.decode("utf-16")
    assert (out / "Jogar.bat").is_file() and (out / "Jogar em janela.bat").is_file()
    assert (out / "setup-report.txt").is_file()
    assert any("d3d8.dll" in line for line in report)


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


@pytest.mark.skipif(not GAME, reason="defina PXHD_GAME_DIR com a pasta do jogo original")
def test_real_game_is_supported_version():
    assert hd.verify_game(Path(GAME)) == []
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `python -m pytest tests/test_setup.py -q`
Esperado: erro de coleta `ImportError: cannot import name 'setup' from 'tools'`.

- [ ] **Step 3: Implementar `tools/setup.py`**

```python
"""Cria a cópia "Pickup Express HD" a partir da pasta original do jogo.

Uso:
    python tools/setup.py --game "C:\\caminho\\Pickup Express" [--out PASTA] [--dll CAMINHO] [--force]

Nunca grava nada na pasta original.
"""
from __future__ import annotations

import argparse
import datetime as dt
import os
import shutil
import stat
import sys
from pathlib import Path

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from tools.pe import MACHINE_I386, pe_exports, pe_machine, sha256_file  # noqa: E402

REPO = Path(__file__).resolve().parent.parent
DEFAULT_DLL = REPO / "build" / "Release" / "d3d8.dll"
DEFAULT_OUT_NAME = "Pickup Express HD"
SPACE_MARGIN = 50 * 2**20

KNOWN_FILES = {
    "Pickup.exe": "d62ca4f0d9f9c671fa4cd14e65cc665ba6a86658d6614f119d3400652ae6ae61",
    "Cc.dll": "579eb6a3db00fdc7200e7e8350304fa317743871df2eca84fdb9bea97a18cee2",
    "gtDirect3D8.dll": "4ca03220adcc2c5e511ae0975af159efb2d6ed2c966017c4abf226dcb90cd46a",
}

DEFAULT_INI = """\
; PickUp Express HD: configuração do d3d8.dll do mod
[pxhd]
; tecla de screenshot: F1..F12, HOME, END, INSERT, PAUSE ou SCROLL
screenshot_key=F12
; screenshots automáticos, em segundos desde a criação do device (ex.: 5,20,60)
autoshot=
; quanto registrar no pxhd.log: error, info ou debug
log_level=info
; 1 = só a conversão D3D8->D3D9, com todos os recursos do mod desligados
safe_mode=0
"""


class SetupError(Exception):
    """Erro que interrompe o setup com uma mensagem para o usuário."""


def verify_game(game_dir: Path, expected: dict[str, str] = KNOWN_FILES) -> list[str]:
    problems = []
    for name, digest in expected.items():
        path = Path(game_dir) / name
        if not path.is_file():
            problems.append(f"{name}: não encontrado em {game_dir}")
        elif sha256_file(path) != digest:
            problems.append(f"{name}: versão desconhecida (SHA-256 esperado {digest})")
    return problems


def check_paths(game_dir: Path, out_dir: Path) -> None:
    game, out = Path(game_dir).resolve(), Path(out_dir).resolve()
    if game == out:
        raise SetupError("a pasta da cópia não pode ser a própria pasta do jogo")
    if game in out.parents:
        raise SetupError("a pasta da cópia não pode ficar dentro da pasta do jogo")
    if out in game.parents:
        raise SetupError("a pasta do jogo não pode ficar dentro da pasta da cópia")


def folder_size(path: Path) -> int:
    return sum(p.stat().st_size for p in Path(path).rglob("*") if p.is_file())


def check_space(out_dir: Path, needed: int) -> None:
    parent = Path(out_dir).resolve().parent
    if not parent.is_dir():
        raise SetupError(f"a pasta {parent} não existe")
    free = shutil.disk_usage(parent).free
    if Path(out_dir).exists():
        free += folder_size(out_dir)  # vai ser apagada antes da cópia
    if free < needed:
        raise SetupError(f"espaço insuficiente: precisa de {needed // 2**20} MB, tem {free // 2**20} MB")


def _make_writable_and_retry(func, path, _exc):
    os.chmod(path, stat.S_IREAD | stat.S_IWRITE)
    func(path)


def copy_game(game_dir: Path, out_dir: Path) -> None:
    shutil.copytree(game_dir, out_dir)
    for p in Path(out_dir).rglob("*"):
        if p.is_file():
            os.chmod(p, stat.S_IREAD | stat.S_IWRITE)  # os arquivos do CD vêm somente leitura


def install_dll(dll: Path, out_dir: Path) -> str:
    dll = Path(dll)
    if not dll.is_file():
        raise SetupError(f"d3d8.dll não encontrado em {dll} (rode scripts/build.ps1 antes)")
    try:
        machine, exports = pe_machine(dll), pe_exports(dll)
    except ValueError as e:
        raise SetupError(f"{dll}: {e}") from e
    if machine != MACHINE_I386:
        raise SetupError(f"{dll} não é uma DLL de 32 bits")
    if "Direct3DCreate8" not in exports:
        raise SetupError(f"{dll} não exporta Direct3DCreate8")
    target = Path(out_dir) / "d3d8.dll"
    shutil.copyfile(dll, target)
    return sha256_file(target)


def write_ini(out_dir: Path, preserved: bytes | None) -> None:
    path = Path(out_dir) / "pxhd.ini"
    if preserved is not None:
        path.write_bytes(preserved)
    else:
        path.write_text(DEFAULT_INI, encoding="utf-16")  # UTF-16 LE com BOM: o Windows lê os acentos certo


def launcher_text(extra_args: str) -> str:
    lines = [
        "@echo off",
        "rem PickUp Express HD: abre o jogo pelo renderizador Direct3D 8, onde o mod atua",
        'cd /d "%~dp0"',
        f'start "" Pickup.exe -driver gtDirect3D8{extra_args} %*',
    ]
    return "\r\n".join(lines) + "\r\n"


def write_launchers(out_dir: Path) -> list[str]:
    files = {"Jogar.bat": launcher_text(""), "Jogar em janela.bat": launcher_text(" -windowed")}
    for name, text in files.items():
        (Path(out_dir) / name).write_bytes(text.encode("ascii"))
    return list(files)


def run_setup(game_dir: Path, out_dir: Path, dll: Path, force: bool,
              expected: dict[str, str] = KNOWN_FILES) -> list[str]:
    """Cria a cópia e devolve as linhas do relatório. Levanta SetupError se algo impedir."""
    game_dir, out_dir = Path(game_dir), Path(out_dir)
    if not game_dir.is_dir():
        raise SetupError(f"pasta do jogo não encontrada: {game_dir}")
    check_paths(game_dir, out_dir)
    problems = verify_game(game_dir, expected)
    if problems:
        raise SetupError("o jogo não é a versão suportada:\n  " + "\n  ".join(problems))
    if out_dir.exists() and not force:
        raise SetupError(f"{out_dir} já existe; use --force para recriar (o pxhd.ini é mantido)")
    check_space(out_dir, folder_size(game_dir) + SPACE_MARGIN)
    preserved_ini = None
    if out_dir.exists():
        ini = out_dir / "pxhd.ini"
        preserved_ini = ini.read_bytes() if ini.is_file() else None
        shutil.rmtree(out_dir, onexc=_make_writable_and_retry)
    copy_game(game_dir, out_dir)
    dll_hash = install_dll(dll, out_dir)
    write_ini(out_dir, preserved_ini)
    launchers = write_launchers(out_dir)
    report = [
        f"PickUp Express HD: setup em {dt.datetime.now():%Y-%m-%d %H:%M:%S}",
        f"jogo: {game_dir.resolve()}",
        f"cópia: {out_dir.resolve()}",
        *(f"conferido {name}: {digest}" for name, digest in expected.items()),
        f"d3d8.dll: {Path(dll).resolve()} (SHA-256 {dll_hash})",
        "pxhd.ini: " + ("mantido da instalação anterior" if preserved_ini is not None else "padrão"),
        "atalhos: " + ", ".join(launchers),
    ]
    (out_dir / "setup-report.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
    return report


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Cria a cópia PickUp Express HD sem tocar na pasta original.")
    parser.add_argument("--game", required=True, type=Path, help="pasta do jogo original")
    parser.add_argument("--out", type=Path, help='pasta da cópia (padrão: "Pickup Express HD" ao lado da original)')
    parser.add_argument("--dll", type=Path, default=DEFAULT_DLL, help="d3d8.dll compilado (padrão: build/Release/d3d8.dll)")
    parser.add_argument("--force", action="store_true", help="recria a cópia se ela já existir (mantém o pxhd.ini)")
    args = parser.parse_args(argv)
    out_dir = args.out or args.game.resolve().parent / DEFAULT_OUT_NAME
    try:
        report = run_setup(args.game, out_dir, args.dll, args.force)
    except SetupError as e:
        print(f"ERRO: {e}", file=sys.stderr)
        return 2
    print("\n".join(report))
    print(f"\nPronto. Para jogar: {Path(out_dir) / 'Jogar.bat'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
```

- [ ] **Step 4: Rodar e ver passar (inclusive com o jogo real)**

```powershell
python -m pytest tests/test_setup.py -q
$env:PXHD_GAME_DIR = "C:\Users\voce\dev\Pickup Express"; python -m pytest tests/test_setup.py -q; Remove-Item Env:PXHD_GAME_DIR
```

Esperado:
- Primeira execução: `11 passed, 1 skipped`. O teste do jogo real é pulado.
- Segunda execução: `12 passed`.

- [ ] **Step 5: Commit**

```powershell
git add tools/setup.py tests/test_setup.py
git commit -m "setup.py: confere a versão, cria a cópia HD e instala o d3d8.dll" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 7: Harness de verificação (`run_game.py` e `compare_png.py`)

**Files:**
- Create: `tools/dev/run_game.py`, `tools/dev/compare_png.py`, `tests/test_run_game.py`, `tests/test_compare_png.py`

**Interfaces:**
- Consumes: Pillow (Task 1).
- Produces:
  - `tools.dev.run_game.parse_keys(str) -> list[str]`
  - `tools.dev.run_game.parse_script(str) -> list[tuple[str, object]]`
  - `tools.dev.run_game.main(argv) -> int`, com a CLI `--dir --out --script [--args] [--no-mod]`.
  - `tools.dev.compare_png.mean_abs_diff(Image, Image) -> float`
  - `tools.dev.compare_png.main(argv) -> int`: devolve 0 quando a diferença fica dentro de `--max` e 1 quando passa.

- [ ] **Step 1: Escrever os testes (falham primeiro)**

`tests/test_run_game.py`:

```python
import pytest

from tools.dev.run_game import parse_keys, parse_script


def test_parse_keys_repeats_and_normalizes():
    assert parse_keys("enter, down*3") == ["ENTER", "DOWN", "DOWN", "DOWN"]


def test_parse_keys_rejects_unknown():
    with pytest.raises(ValueError):
        parse_keys("ENTER,CTRL")


def test_parse_script():
    steps = parse_script("wait 8; shot menu; keys ENTER,DOWN*2; wait 0.5")
    assert steps == [("wait", 8.0), ("shot", "menu"), ("keys", ["ENTER", "DOWN", "DOWN"]), ("wait", 0.5)]


@pytest.mark.parametrize("bad", ["jump 3", "shot ../x", "shot", "wait x"])
def test_parse_script_rejects_bad_steps(bad):
    with pytest.raises(ValueError):
        parse_script(bad)
```

`tests/test_compare_png.py`:

```python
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
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `python -m pytest tests/test_run_game.py tests/test_compare_png.py -q`
Esperado: erros de coleta `ModuleNotFoundError` para `tools.dev.run_game` e `tools.dev.compare_png`.

- [ ] **Step 3: Implementar `tools/dev/compare_png.py`**

```python
"""Diz se duas imagens são praticamente iguais (diferença média por canal, de 0 a 255).

Uso: python tools/dev/compare_png.py A.png B.png [--max 2.0]
Se os tamanhos forem diferentes, B é redimensionada para o tamanho de A.
"""
from __future__ import annotations

import argparse
import sys

from PIL import Image, ImageChops, ImageStat


def mean_abs_diff(a: Image.Image, b: Image.Image) -> float:
    a, b = a.convert("RGB"), b.convert("RGB")
    if b.size != a.size:
        b = b.resize(a.size, Image.Resampling.BILINEAR)
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Compara duas imagens.")
    parser.add_argument("a")
    parser.add_argument("b")
    parser.add_argument("--max", type=float, default=2.0, help="diferença média máxima aceita (padrão 2.0)")
    args = parser.parse_args(argv)
    with Image.open(args.a) as a, Image.open(args.b) as b:
        diff = mean_abs_diff(a, b)
    same = diff <= args.max
    print(f"diferença média {diff:.2f} (limite {args.max}): {'IGUAIS' if same else 'DIFERENTES'}")
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
```

- [ ] **Step 4: Implementar `tools/dev/run_game.py`**

```python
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
        arg = arg.strip()
        if cmd == "wait":
            steps.append(("wait", float(arg)))
        elif cmd == "shot":
            if not arg or any(c in arg for c in '\\/:*?"<>| '):
                raise ValueError(f"nome de print inválido: {arg!r}")
            steps.append(("shot", arg))
        elif cmd == "keys":
            steps.append(("keys", parse_keys(arg)))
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


def send_key(name: str) -> None:
    scan, extended, vk = KEYS[name]
    flags = (KEYEVENTF_EXTENDEDKEY if extended else 0) | (0 if vk else KEYEVENTF_SCANCODE)
    for up in (False, True):
        event = INPUT(type=1)
        event.u.ki = KEYBDINPUT(vk, scan, flags | (KEYEVENTF_KEYUP if up else 0), 0, 0)
        user32.SendInput(1, ctypes.byref(event), ctypes.sizeof(INPUT))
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
```

- [ ] **Step 5: Rodar e ver passar**

Run: `python -m pytest -q`
Esperado: todos os testes Python passam (`test_pe`, `test_setup`, `test_run_game` e `test_compare_png`). Só o teste do jogo real é pulado.

- [ ] **Step 6: Commit**

```powershell
git add tools/dev/run_game.py tools/dev/compare_png.py tests/test_run_game.py tests/test_compare_png.py
git commit -m "Harness de verificação: roda o jogo, manda teclas e compara prints" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 8: Verificação no jogo (critério de pronto da fase 1) e README

**Files:**
- Modify: `README.md` (definitivo, abaixo)
- Nenhum código novo. Se algo falhar aqui, volte à task responsável e investigue a causa raiz antes de mudar código (no Claude Code, use superpowers:systematic-debugging).

**Interfaces:**
- Consumes: tudo das Tasks 2 a 7.
- Produces: a evidência do critério de pronto da fase 1 e o README.

- [ ] **Step 1: Build e todos os testes**

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build.ps1
$env:PXHD_GAME_DIR = "C:\Users\voce\dev\Pickup Express"; python -m pytest -q; Remove-Item Env:PXHD_GAME_DIR
```

Esperado:
- CTest com `100% tests passed, 0 tests failed out of 2`.
- pytest com todos os testes passando, nenhum pulado.

- [ ] **Step 2: Criar a cópia HD**

```powershell
python tools/setup.py --game "C:\Users\voce\dev\Pickup Express"
```

Esperado: o relatório termina com `Pronto. Para jogar: C:\Users\voce\dev\Pickup Express HD\Jogar.bat`. Se a pasta já existir de uma tentativa anterior, repita com `--force`.

- [ ] **Step 3: Ligar o autoshot aos 8 segundos**

```powershell
python -c "from pathlib import Path; p = Path(r'C:\Users\voce\dev\Pickup Express HD\pxhd.ini'); p.write_text(p.read_text(encoding='utf-16').replace('autoshot=\n', 'autoshot=8\n'), encoding='utf-16')"
python -c "from pathlib import Path; print([l for l in Path(r'C:\Users\voce\dev\Pickup Express HD\pxhd.ini').read_text(encoding='utf-16').splitlines() if l.startswith('autoshot')])"
```

Esperado: `['autoshot=8']`.

- [ ] **Step 4: Avisar o usuário**

Avise: "Vou abrir o jogo duas vezes, cerca de 40 segundos cada. A janela vai para o primeiro plano e recebe teclas, então não use o teclado nesse tempo." Espere ele confirmar.

- [ ] **Step 5: Linha de base, sem o mod**

```powershell
python tools/dev/run_game.py --dir "C:\Users\voce\dev\Pickup Express HD" --no-mod --out "$env:TEMP\pxhd-fase1\base" --script "wait 8; shot menu; keys ENTER; wait 1; keys ENTER; wait 1; keys DOWN,ENTER; wait 1; keys DOWN*6,ENTER; wait 14; shot race"
Test-Path "C:\Users\voce\dev\Pickup Express HD\d3d8.dll"
```

Esperado:
- Duas linhas `print ...menu.png` e `print ...race.png`, de 640x480 ou maiores se houver escala de DPI.
- Código 0, e `True` (o `d3d8.dll` voltou para o lugar).

- [ ] **Step 6: Com o mod, apertando F12 no fim**

```powershell
python tools/dev/run_game.py --dir "C:\Users\voce\dev\Pickup Express HD" --out "$env:TEMP\pxhd-fase1\mod" --script "wait 8; shot menu; keys ENTER; wait 1; keys ENTER; wait 1; keys DOWN,ENTER; wait 1; keys DOWN*6,ENTER; wait 14; shot race; keys F12; wait 2"
```

Esperado: as mesmas duas linhas de print e código 0.

- [ ] **Step 7: Comparar as imagens**

```powershell
python tools/dev/compare_png.py "$env:TEMP\pxhd-fase1\base\menu.png" "$env:TEMP\pxhd-fase1\mod\menu.png" --max 2
python tools/dev/compare_png.py "C:\Users\voce\dev\Pickup Express HD\screenshots\autoshot_8s.png" "$env:TEMP\pxhd-fase1\mod\menu.png" --max 3
python tools/dev/compare_png.py "$env:TEMP\pxhd-fase1\base\race.png" "$env:TEMP\pxhd-fase1\mod\race.png" --max 25
```

Esperado:
- **Menu, original × mod:** `IGUAIS`. O mod não muda a imagem.
- **Autoshot × print da tela:** `IGUAIS`. O screenshot do back buffer é o que aparece na tela.
- **Corrida:** pode dar `DIFERENTES` só por causa do movimento dos carros e do relógio. Abra `base\race.png` e `mod\race.png` e confira que é a mesma cena: cidade, carro, HUD com dinheiro, seta, relógio e mostradores, sem texturas faltando nem cores trocadas.

- [ ] **Step 8: Conferir o log e o F12**

```powershell
Select-String -Path "C:\Users\voce\dev\Pickup Express HD\pxhd.log" -Pattern "CreateDevice:", "device criado", "autoshot_8s.png", "pxhd_[0-9]" | Select-Object -ExpandProperty Line
Get-ChildItem "C:\Users\voce\dev\Pickup Express HD\screenshots\pxhd_*.png" | Select-Object Name, Length
```

Esperado:
- No log: a linha `CreateDevice: 640x480 ...` (ou a resolução configurada), `device criado`, `screenshot salvo: ...autoshot_8s.png` e `screenshot salvo: ...pxhd_<data-hora>_1.png`.
- Um arquivo `pxhd_*.png`.

- [ ] **Step 9: Desligar o autoshot de novo**

```powershell
python -c "from pathlib import Path; p = Path(r'C:\Users\voce\dev\Pickup Express HD\pxhd.ini'); p.write_text(p.read_text(encoding='utf-16').replace('autoshot=8\n', 'autoshot=\n'), encoding='utf-16')"
```

- [ ] **Step 10: Escrever o README definitivo**

`README.md`:

````markdown
# PickUp Express HD

Mod visual não oficial para a versão brasileira do *PickUp Express* (Gugu Games, 2002). Ele roda o `Pickup.exe` original de uma cópia do jogo, com um `d3d8.dll` próprio, um fork do [d3d8to9](https://github.com/crosire/d3d8to9).

> **Este repositório não contém arquivos do jogo.** Você precisa da sua própria cópia. O setup cria uma pasta `Pickup Express HD` ao lado dela e nunca mexe na original.

**Estado:** fase 1 de 5 (fundação). O jogo roda pelo nosso `d3d8.dll`, ainda sem mudanças visuais, com log e screenshots. As próximas fases trazem resolução HD, widescreen, texturas e efeitos ([design](docs/superpowers/specs/2026-11-27-pickup-express-hd-design.md)).

## Requisitos

- Windows 10 ou 11, 64 bits
- A versão brasileira do jogo (o setup confere os arquivos)
- Para compilar: Visual Studio 2022 Build Tools com C++ (x86) e CMake, e Python 3 com `pip install -r requirements-dev.txt`

## Compilar

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build.ps1
```

Gera `build/Release/d3d8.dll` e roda os testes C++. Os testes Python rodam com `python -m pytest`.

## Instalar e jogar

```powershell
python tools/setup.py --game "C:\caminho\para\Pickup Express"
```

Depois, abra `Jogar.bat` (tela cheia) ou `Jogar em janela.bat` na pasta `Pickup Express HD`.

- **Screenshot:** F12. Os arquivos ficam em `screenshots\`.
- **Log:** `pxhd.log`, na pasta da cópia.
- **Configuração:** `pxhd.ini`. As opções estão explicadas no próprio arquivo.
- **Progresso:** a cópia e o original usam o mesmo arquivo de progresso (`%LOCALAPPDATA%\PickupExpress.cfg`).

Para desinstalar, apague a pasta `Pickup Express HD`.

## Licenças

- Código do mod: MIT ([LICENSE](LICENSE)).
- `third_party/d3d8to9`: BSD-2-Clause, (C) Patrick Mours ([LICENSE.md](third_party/d3d8to9/LICENSE.md)).
````

- [ ] **Step 11: Commit**

```powershell
git add README.md
git commit -m "README da fase 1: compilar, instalar e jogar" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

- [ ] **Step 12: Relatar ao usuário**

Relate o resultado de cada comparação do Step 7, com os números, as linhas do log do Step 8 e onde estão os prints. Se algum critério falhou, diga qual e o que foi investigado. Não declare a fase pronta sem os três `IGUAIS`/conferências passarem.
