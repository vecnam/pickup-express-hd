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
