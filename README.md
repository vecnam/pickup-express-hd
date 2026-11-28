# PickUp Express HD

Mod visual não oficial para a versão brasileira do *PickUp Express* (Gugu Games, 2002), para Windows 10 e 11. Ele roda o `Pickup.exe` original de uma cópia do jogo, com um `d3d8.dll` próprio (fork do [d3d8to9](https://github.com/crosire/d3d8to9)) e um `wsock32.dll` com correções.

> **Este repositório não contém arquivos do jogo.** Você precisa da sua própria cópia. O instalador cria uma pasta `Pickup Express HD` ao lado dela e nunca mexe na original.

## Antes e depois

À esquerda, o jogo original (no máximo 800x600); à direita, o PickUp Express HD em 2560x1440.

![Na corrida](docs/img/antes-depois-corrida.jpg)
![Na largada](docs/img/antes-depois-largada.jpg)
![Mostradores](docs/img/antes-depois-mostradores.jpg)
![Relógio da corrida](docs/img/antes-depois-relogio.jpg)
![Menu principal](docs/img/antes-depois-menu.jpg)

## Baixar e instalar

1. Baixe o `PickUp-Express-HD-v1.0.0.zip` em [**Releases**](https://github.com/vecnam/pickup-express-hd/releases/latest) e extraia.
2. Rode `Instalar PickUp Express HD.exe`. Se o Windows avisar "O Windows protegeu o computador", clique em **Mais informações → Executar assim mesmo**.
3. O instalador acha o jogo (ou pergunta a pasta do `Pickup.exe`), cria a cópia HD e os atalhos **PickUp Express HD** e **PickUp Express HD (janela)** na Área de Trabalho e no menu Iniciar.
4. No jogo, em **Configurações → Resolução**, escolha a última opção (a do seu monitor).

Opcional: para as texturas 2x, coloque o `realesrgan-ncnn-vulkan.exe` e a pasta `models` do [Real-ESRGAN ncnn Vulkan](https://github.com/xinntao/Real-ESRGAN/releases) ao lado do instalador antes de rodar.

Como jogar, teclas, multiplayer e solução de problemas: [docs/como-jogar.md](docs/como-jogar.md).

## O que muda

| | Original no Windows atual | PickUp Express HD |
|---|---|---|
| Resolução | até 800x600 | a do monitor (o menu de resolução mostra as novas) |
| Widescreen | imagem cortada em cima e embaixo | Hor+: mais visão para os lados, mesma altura do 4:3 |
| HUD | minúsculo em alta resolução | velocímetro, relógio e jogadores na escala da tela |
| Bordas e texturas | serrilhado, textura borrada de longe | MSAA, filtro anisotrópico 16x |
| Texturas do mundo | originais | 2x maiores com Real-ESRGAN (opcional) |
| Imagem | | nitidez, bloom leve, vibrância e contraste (F11 liga e desliga) |
| Fim da corrida / "Abortar o game" | o jogo fecha sozinho | corrigido |
| Relógio da corrida | dígitos com pedaços de outros | corrigido |
| Prévias do menu (cenário, resolução) | imagem repetida e cortada | corrigido |
| Multiplayer pela internet (Radmin) | quem entra fica preso no carregamento | corrigido |
| Tela de carregamento | fundo verde | fundo preto |
| Placas e paredes próximas | uma faixa do que está atrás "atravessa" (Z-buffer de 16 bits) | Z-buffer de 24 bits |

## Para desenvolvedores

### Requisitos

- Windows 10 ou 11, 64 bits, com placa de vídeo com Direct3D 9
- A versão brasileira do jogo (o setup confere os arquivos)
- Python 3 com `pip install -r requirements-dev.txt` (e `pip install pyinstaller` para gerar o instalador)
- Opcional, para as texturas 2x: o [Real-ESRGAN ncnn Vulkan](https://github.com/xinntao/Real-ESRGAN/releases) (`realesrgan-ncnn-vulkan.exe` com a pasta `models`)
- Para compilar: Visual Studio 2022 Build Tools com C++ (x86) e CMake

### Compilar

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build.ps1
cmake -S tools/netlog -B build-netlog -A Win32
cmake --build build-netlog --config Release
```

Geram `build/Release/d3d8.dll` (com os testes C++) e `build-netlog/Release/wsock32.dll`. Os testes Python rodam com `python -m pytest`.

O pacote da release (`Instalar PickUp Express HD.exe`, com as duas DLLs dentro, e o zip) sai de:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build_release.ps1 -Version 1.0.0
```

### Instalar pela linha de comando

```powershell
python tools/setup.py --game "C:\caminho\para\Pickup Express" --upscaler "C:\caminho\realesrgan-ncnn-vulkan.exe"
```

Sem `--upscaler`, as texturas ficam as originais e todo o resto funciona. O setup:

1. confere os arquivos do jogo e copia a pasta para `Pickup Express HD`;
2. troca as resoluções do menu pelas do seu monitor (com a nativa por último) e reescreve as imagens desse menu;
3. corrige as imagens 2D com tamanho fora de potência de 2 (prévias e fonte do relógio);
4. instala o `d3d8.dll`, o `wsock32.dll`, o `pxhd.ini` e os atalhos `Jogar.bat` e `Jogar em janela.bat`;
5. amplia as texturas do mundo 3D, se houver upscaler (cerca de 40 segundos numa GPU atual);
6. grava o relatório em `setup-report.txt`.

Rodar de novo com `--force` recria a cópia e mantém o `pxhd.ini`. Para desinstalar, apague a pasta `Pickup Express HD`.

### Configuração (`pxhd.ini`)

| Chave | Padrão | Valores |
|---|---|---|
| `window_mode` | `auto` | `auto` (segue o atalho), `fullscreen`, `borderless`, `windowed` |
| `msaa` | `4` | `0`, `2`, `4` ou `8` (cai para o maior nível suportado) |
| `anisotropy` | `16` | `0`, `2`, `4`, `8` ou `16` |
| `vsync` | `1` | `0` ou `1` |
| `fps_limit` | `0` | `0` (sem limite) ou de 30 a 1000. A velocidade do jogo não depende do FPS. |
| `widescreen` | `hor_plus` | `hor_plus` ou `off` |
| `hud` | `scale` | `scale` (HUD dos cantos na escala da tela) ou `off` |
| `effects` | `1` | `0` ou `1` |
| `effects_key` | `F11` | tecla que liga e desliga os efeitos durante o jogo |
| `sharpen`, `bloom`, `vibrance`, `contrast` | `60`, `25`, `20`, `15` | de 0 a 100 |
| `screenshot_key` | `F12` | tecla de screenshot (em `screenshots\`) |
| `log_level` | `info` | `error`, `info` ou `debug` (em `pxhd.log`) |
| `safe_mode` | `0` | `1` desliga tudo do mod e deixa só a conversão D3D8→D3D9 |

O `wsock32.dll` não tem configuração. Com um arquivo vazio `pxnet-log.txt` na pasta do jogo, ele grava o `pxnet.log` da rede (ver [`tools/netlog`](tools/netlog/README.md)).

### Como funciona

- **`d3d8.dll`** converte o Direct3D 8 do jogo em Direct3D 9 e aplica resolução, MSAA, anisotrópico, janela/borderless e os efeitos. No primeiro `Direct3DCreate8`, instala ganchos no motor (`Cc.dll`): `CcCamera::SetFov`/`SetWindow` para o Hor+, e a vtable do `GtDevice` (`Blit*`, `Fill`, `DrawTriangle`) para ampliar o HUD dos cantos. Detalhes em `dll/src/engine_hooks.hpp`.
- **`wsock32.dll`** (`tools/netlog`) é carregado por qualquer cópia do jogo, inclusive sem o mod. Ele junta o heap do renderizador `gtDirect3D8.dll` ao do motor (era a causa do crash ao sair da corrida) e faz o multiplayer usar sempre o IP onde o servidor foi encontrado.
- **Ferramentas Python:** `tools/gti.py` lê e grava as texturas `.gti`, `tools/upscale.py` amplia as do mundo 3D, `tools/pow2fix.py` corrige as imagens 2D e `tools/res_images.py` gera as do menu de resolução.

O desenho completo e o histórico das fases estão na [spec](docs/superpowers/specs/2026-11-27-pickup-express-hd-design.md).

### Problemas conhecidos

- A versão paletizada das texturas (usada só pelos outros renderizadores do jogo) não é ampliada nem corrigida; o mod atua só no renderizador Direct3D 8, que os atalhos já escolhem.
- Os textos e janelas do meio da tela (pausa, menus) ficam no tamanho original; só o HUD dos cantos é ampliado.
- O progresso e os recordes ficam em `%LOCALAPPDATA%\PickupExpress.cfg`, compartilhado entre a cópia HD e o jogo original.

## Licenças

- Código do mod: MIT ([LICENSE](LICENSE)).
- `third_party/d3d8to9`: BSD-2-Clause, (C) Patrick Mours ([LICENSE.md](third_party/d3d8to9/LICENSE.md)).
- Real-ESRGAN não faz parte do repositório; ele é baixado à parte, com a licença dele.
