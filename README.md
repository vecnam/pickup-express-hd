# PickUp Express HD

Mod visual não oficial para a versão brasileira do *PickUp Express* (Gugu Games, 2002). Ele roda o `Pickup.exe` original de uma cópia do jogo, com um `d3d8.dll` próprio, um fork do [d3d8to9](https://github.com/crosire/d3d8to9).

> **Este repositório não contém arquivos do jogo.** Você precisa da sua própria cópia. O setup cria uma pasta `Pickup Express HD` ao lado dela e nunca mexe na original.

**Estado:** fase 2 de 5 (HD). O jogo roda na resolução do monitor, com MSAA, filtro anisotrópico, modo janela ou borderless, vsync e limite de FPS opcional. As próximas fases trazem widescreen com HUD em escala, texturas e efeitos ([design](docs/superpowers/specs/2026-11-27-pickup-express-hd-design.md)).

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
- **Resolução:** o setup troca as 3 resoluções do menu Configurações → Resolução pelas maiores que o seu monitor aceita, com a nativa por último (em 2560x1440: 1600x900, 1920x1080 e 2560x1440). Até a fase 4 as imagens do menu ainda mostram os nomes antigos: a terceira opção (`800X600`) é a resolução nativa.
- **Configuração:** `pxhd.ini`. As opções estão explicadas no próprio arquivo. As principais:

  | Chave | Padrão | Valores |
  |---|---|---|
  | `window_mode` | `auto` | `auto` (segue o atalho), `fullscreen`, `borderless` (janela sem borda do tamanho do monitor), `windowed` |
  | `msaa` | `4` | `0`, `2`, `4` ou `8`. Se a GPU não suportar, usa o maior nível suportado. |
  | `anisotropy` | `16` | `0`, `2`, `4`, `8` ou `16` |
  | `vsync` | `1` | `0` ou `1` |
  | `fps_limit` | `0` | `0` (sem limite) ou de 30 a 1000. A velocidade do jogo não depende do FPS. |
  | `safe_mode` | `0` | `1` desliga tudo do mod e deixa só a conversão D3D8→D3D9 |
- **Progresso:** a cópia e o original usam o mesmo arquivo de progresso (`%LOCALAPPDATA%\PickupExpress.cfg`).

Para desinstalar, apague a pasta `Pickup Express HD`.

## Multiplayer pela internet (Radmin)

Pela internet ou por VPN (Radmin), quem entra na partida pode ficar preso no carregamento depois do "Iniciar". É um bug do jogo, e a correção é o `wsock32.dll` de [`tools/netlog`](tools/netlog/README.md): copie-o para a pasta do jogo de quem entra na partida. Ele funciona também no jogo sem o mod.

## Problema conhecido do jogo

Na pausa (ESC), **"Abortar o game" → "Sim" fecha o jogo** com erro de acesso à memória (0xC0000005). O crash é do próprio jogo: acontece também no `Pickup.exe` original, sem o mod, e o mod não o corrige.

## Licenças

- Código do mod: MIT ([LICENSE](LICENSE)).
- `third_party/d3d8to9`: BSD-2-Clause, (C) Patrick Mours ([LICENSE.md](third_party/d3d8to9/LICENSE.md)).
