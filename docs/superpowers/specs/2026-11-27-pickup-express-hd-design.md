# PickUp Express HD: mod visual

- **Data:** 2026-11-27
- **Status:** fase 1 concluída; fase 2 implementada, faltando o teste de 15 minutos sem interferência e a LAN em 2 PCs; próximo passo é o plano da fase 3
- **Uso:** o repositório pode ir para o GitHub porque **não contém nenhum arquivo do jogo**. Tudo que vem do jogo é lido da cópia do usuário e processado na máquina dele.

## Objetivo

Deixar o *PickUp Express* (versão brasileira, Gugu Games, 2002) bonito num PC atual, **rodando o `Pickup.exe` original**: resolução nativa, widescreen sem esticar, HUD e menus no formato certo, bordas lisas, texturas mais nítidas e efeitos modernos de pós-processamento.

**Pronto quando:** uma partida de cada modo (Delivery Express, Thunder Race e Formula Express) roda na resolução nativa em 16:9, com MSAA, anisotrópico, texturas 2x e o preset do ReShade, sem crash e sem nada esticado. Uma partida em LAN contra uma cópia sem o mod também precisa funcionar.

### Fora de escopo

- Controle moderno (XInput), online sem VPN, música sem o CD, mudanças de gameplay.
- Iluminação nova (sombras, reflexos, faróis). Exigiria um renderizador próprio dentro do motor e fica para uma fase futura, fora desta spec.
- Outras versões do jogo além da brasileira.
- Recriar o jogo em outro motor ou distribuir arquivos do jogo.

## O jogo por dentro (levantado em 2026-11-27)

| Arquivo | Tamanho | SHA-256 |
|---|---|---|
| `Pickup.exe` | 286.720 | `d62ca4f0d9f9c671fa4cd14e65cc665ba6a86658d6614f119d3400652ae6ae61` |
| `Cc.dll` | 385.024 | `579eb6a3db00fdc7200e7e8350304fa317743871df2eca84fdb9bea97a18cee2` |
| `gtDirect3D8.dll` | 81.920 | `4ca03220adcc2c5e511ae0975af159efb2d6ed2c966017c4abf226dcb90cd46a` |

| Item | Valor |
|---|---|
| Motor | `Cc.dll`: 1.125 exports C++ (classes `Cc*` de cena/câmera, `Gt*` de imagem/textura/device) |
| Renderizador | Plugin escolhido na janela "Escolha a placa de vídeo": `gtDirect3D8.dll` (Direct3D 8), `gtDirect3D.dll` e `gtDirect3D2.dll` (DirectDraw), `gt3DFX.dll` (Glide), `gtSoftware.dll`. Cada plugin exporta só `dllCreate`, `dllName` e `dllVer`. |
| Direct3D | `gtDirect3D8.dll` importa de `d3d8.dll` apenas `Direct3DCreate8`. Um `d3d8.dll` na pasta do jogo é carregado no lugar do sistema. |
| Projeção 3D | Feita **na CPU pelo motor** (`CcPolyVertex::Project`, `GtDevice::ProcessPoly`, `GtDevice::ClipPoly`). O renderizador recebe vértices já em coordenadas de tela, então o aspecto não se corrige na matriz de projeção do Direct3D, só na câmera do motor. |
| HUD | Métodos virtuais `GtDevice::Blit*`, `BlitStretch*`, `BlitRotate*` e `Fill`, com fatores `GetXCorrection`/`GetYCorrection`. **Não escala com a resolução** (testado em 2026-11-27: em 1440x1080 o HUD fica com o tamanho em pixels de 640x480). As constantes 640/480 do exe são dos menus, que sempre rodam num device 640x480. |
| Câmera (IAT do exe) | `CcCamera::SetFov` em `0x0043D1AC`, `SetWindow` em `0x0043D264`, `SetCentre` em `0x0043D038`, `GtOpenDevice` em `0x0043D280` |
| Resoluções | Tabela no `Pickup.exe` em VA `0x0043D8A8` (offset `0x3D8A8` no arquivo): 3 entradas de 8 bytes (largura e altura em `uint32`): 320x240, 640x480, 800x600. O menu mostra `Menu\res_320x240.gti`, `res_640x480.gti` e `res_800x600.gti`. |
| Linha de comando | Formato `-opção valor` (parser em `0x004122E3`): `-driver <nome da DLL sem .dll>`, `-language <nome>`, `-windowed`, `-fullscreen`, `-disablemusic`, `-cdrun` e `-stdkeyboard`. Sem `-driver`, o jogo abre a janela "Escolha a placa de vídeo" e usa `gtSoftware` como padrão. |
| Escolha do renderizador | A janela "Escolha a placa de vídeo" oferece só `gt3DFX`, `gtDirect3D`, `gtDirect3D2`, `gtOpenGL` (ausente na pasta) e `gtSoftware`. **O `gtDirect3D8` só é usado com `-driver gtDirect3D8`.** Testado em 2026-11-27, em janela: menu e Corrida Express renderizam corretamente. |
| Janela | Classe `PickupExpressClass`, título `PickUp Express`. Com `-windowed`, a área do jogo é 640x480. |
| Memória | O exe **não** tem a flag Large Address Aware (Characteristics `0x010F`). |
| Progresso | `%LOCALAPPDATA%\PickupExpress.cfg`, com XOR. A cópia HD e a original **compartilham** esse arquivo (progresso e configurações). |
| Entrada, som e rede | DirectInput (`DINPUT.dll`), DirectSound, música do CD via MCI (`WINMM.dll`), UDP via `WSOCK32.dll`. Nada disso é mexido. |

### Texturas `.gti`

- **Quantidade:** 830 arquivos, 85,4 MB e 17,2 milhões de pixels no total.
- **Formato:** blocos `GtIm`, `CRC0` (4 bytes) e `Imag` (formato, largura, altura, entradas de paleta, níveis de mipmap, paleta RGBA e pixels).
- **Formatos observados:** `3` e `4`, paletizados com 256 cores, com 1 a 5 níveis de mipmap.
- **Tamanhos:**
  - Os mais comuns são 128x128 (242), 128x64 (141), 256x128 (95), 64x64 (70) e 256x256 (52).
  - O maior é 600x600 (`Vehicles\Cars\Textures\corolla.gti`).
  - As telas de menu têm 640x480.
- **Suporte no motor:** ele tem `GtImage::ConvertToARGB8888` e um enum de formatos `GT_FMT`.
- **Memória em ARGB, com todas as texturas carregadas ao mesmo tempo (pior caso).** Nesta spec, "2x" e "4x" são sempre por dimensão: uma textura 128x128 vira 256x256 no 2x.

  | Upscale | Memória |
  |---|---|
  | 1x | ≈ 66 MB |
  | 2x | ≈ 262 MB |
  | 4x | ≈ 1 GB |

## Abordagem escolhida

Um **`d3d8.dll` próprio**, fork do [d3d8to9](https://github.com/crosire/d3d8to9), colocado numa **cópia** do jogo criada pelo setup:

```
Jogando:   Pickup.exe ─▶ gtDirect3D8.dll ─▶ d3d8.dll (nosso) ─▶ d3d9.dll (ReShade) ─▶ GPU
                │                               │
                └──────── hooks no motor ◀──────┘   (Hor+ na câmera, HUD em 4:3)

No setup:  pasta original ─▶ tools/setup.py ─▶ "Pickup Express HD" (exe patcheado + DLL + texturas 2x)
```

| Decisão | Escolha | Por quê |
|---|---|---|
| Caminho | Mod do original | Roda a cópia do usuário; recriar o jogo está fora |
| Base | Fork do d3d8to9 | Controle total sobre device, texturas e hooks; open-source |
| Efeitos | ReShade sobre o D3D9 | Efeitos maduros prontos, sem reimplementar |
| Entrega | `setup.py` cria uma cópia separada | O original fica intocado e desinstalar é apagar a pasta; mesmo esquema do port do Bounty Hunter |
| Linguagens | C++ (DLL x86) e Python 3 (ferramentas) | A DLL precisa ser nativa de 32 bits; o Python já está instalado |
| Toolchain C++ | Visual Studio 2022 Build Tools, x86 | O d3d8to9 é um projeto do Visual Studio |
| Upscale | Real-ESRGAN (`realesrgan-ncnn-vulkan`), 2x por padrão | Roda local na GPU; 2x cabe na memória de um processo de 32 bits |
| Docs | Português | |
| Licença | MIT para o nosso código; o fork mantém a licença do d3d8to9 | |

**Descartadas:**
- *dgVoodoo2 + ReShade só com configuração:* de código fechado, não corrige o HUD no widescreen nem troca texturas.
- *Renderizador próprio dentro do motor (`gtModern.dll`):* exige engenharia reversa da interface interna do motor antes da primeira imagem. É o caminho para a iluminação nova, numa fase futura.

## Componentes

### `d3d8.dll`

| Módulo | Faz | Depende de |
|---|---|---|
| `third_party/d3d8to9` | Converte D3D8 em D3D9. Nossas mudanças se limitam a pontos de chamada para os módulos abaixo. | `d3d9.dll` |
| `config` | Lê o `pxhd.ini`. Valor inválido vira o padrão, com aviso no log. | - |
| `device` | Na criação e no reset do device: resolução pedida pelo jogo, tela cheia, janela ou borderless, MSAA (cai para o maior nível suportado), vsync, limite de FPS e anisotrópico quando o jogo pede filtro linear. | `config` |
| `engine_hooks` | Instala os hooks no motor no primeiro `Direct3DCreate8`: IAT para `SetFov`/`SetWindow`, e vtable ou inline para `GtDevice::Blit*`/`Fill`. Cada hook confere os bytes esperados antes de mexer e é desligado sozinho se não baterem. | `hud_math`, `config` |
| `hud_math` | Funções puras: FOV Hor+ e mapeamento do espaço 640x480 para 4:3 centralizado. | - |
| `capture` | Escreve o `pxhd.log`, salva screenshot PNG na tecla configurada e faz o `autoshot`. | `config` |

**Contas do `hud_math`**, com aspecto `A = W/H` e base `4/3`:
- **FOV Hor+:** `fov_h' = 2·atan(tan(fov_h/2) · A/(4/3))`. A altura visível fica igual à do 4:3. Se o motor trabalhar com FOV vertical, o spike da fase 3 confirma e a conta muda para manter o vertical.
- **HUD 4:3:**
  - `x_tela = x_640 · (H·4/3)/640 + (W − H·4/3)/2`
  - `y_tela = y_480 · H/480`
  - Telas de menu em 640x480 ficam com faixas pretas nas laterais.

**`pxhd.ini`**, gravado pelo setup com os padrões:

| Chave | Padrão | Valores |
|---|---|---|
| `window_mode` | `auto` | `auto` (segue o atalho), `fullscreen`, `borderless`, `windowed` |
| `msaa` | `4` | `0`, `2`, `4`, `8` |
| `anisotropy` | `16` | `0`, `2`, `4`, `8`, `16` |
| `vsync` | `1` | `0`, `1` |
| `fps_limit` | `0` | `0` (sem limite) ou de 30 a 1000. A fase 2 mediu que FPS alto não acelera o jogo: o relógio da corrida segue o tempo real e a aceleração é igual sem limite e a 60 FPS. |
| `widescreen` | `hor_plus` | `hor_plus`, `off` |
| `hud` | `center43` | `center43`, `stretch` |
| `screenshot_key` | `F12` | Nome de tecla virtual |
| `autoshot` | (vazio) | Lista de segundos contados a partir do primeiro device criado (o jogo cria outro ao entrar numa corrida), por exemplo `5,20,60`: tira screenshot nesses momentos |
| `log_level` | `info` | `error`, `info`, `debug` |
| `safe_mode` | `0` | `1` deixa só a conversão D3D8→D3D9 |

### Patches no exe da cópia

- **Resolução:** a terceira entrada é sempre a resolução nativa do monitor. As duas primeiras são as duas maiores da lista `1280x720, 1600x900, 1920x1080, 2560x1440, 3840x2160` que cabem no monitor (largura e altura menores ou iguais às da nativa) e são diferentes dela, em ordem crescente. Se sobrar só uma ou nenhuma, completa com 800x600 e 640x480 do original. Por exemplo:

  | Monitor | Entradas |
  |---|---|
  | 1920x1080 | 1280x720, 1600x900, 1920x1080 |
  | 2560x1440 | 1600x900, 1920x1080, 2560x1440 |
  | 3440x1440 (21:9) | 1920x1080, 2560x1440, 3440x1440 |

- **Imagens do menu:** o setup gera novos `res_320x240.gti`, `res_640x480.gti` e `res_800x600.gti` (mesmos nomes) com o texto da resolução nova de cada entrada.
- **Large Address Aware:** `Characteristics |= 0x0020` no cabeçalho PE.
- **Conferência:** o hash do exe original precisa bater com a tabela acima, e o hash depois do patch vai para o relatório do setup.

### Ferramentas Python (`tools/`)

- **`gti.py`:**
  - `read(path)` devolve `GtiImage` (formato, largura, altura, paleta, mipmaps).
  - `to_rgba()` devolve um array RGBA.
  - `write(path, rgba)` grava ARGB8888 com mipmaps e o CRC.
  - O id do formato ARGB8888 em `GT_FMT` e o algoritmo do CRC (`GtImage::GetCRC`) são levantados no começo da fase 4.
- **`upscale.py`:**
  - Converte `.gti` → PNG → Real-ESRGAN → `.gti`.
  - O alpha é ampliado separado e recombinado.
  - Os mipmaps são refeitos a partir da imagem ampliada.
  - Gera um relatório com o que falhou, e o que falhou fica com a textura original.
- **`patch_exe.py`:** aplica o patch da resolução e o LAA sobre bytes, com conferência de hash antes e depois.
- **`setup.py`:**
  - **Uso:** `python tools/setup.py --game "<pasta do jogo>" [--out "<pasta>"] [--upscale 2|4|off] [--upscaler "<realesrgan-ncnn-vulkan.exe>"] [--force]`
  - **Passos:**
    1. Confere os hashes e o espaço em disco.
    2. Copia o jogo para `<out>` (padrão: `Pickup Express HD` ao lado da original).
    3. Aplica os patches no exe.
    4. Gera as imagens de resolução.
    5. Instala o `d3d8.dll`, o `pxhd.ini`, o `Jogar.bat` e o `Jogar em janela.bat`.
    6. Faz o upscale das texturas, se pedido.
    7. Grava o `setup-report.txt`.
  - Cada passo pode ser repetido sem estragar nada.

### ReShade

- O usuário instala pelo instalador oficial apontando para o `Pickup.exe` da cópia HD e escolhe **Direct3D 9**. O `d3d9.dll` do ReShade é carregado pelo nosso `d3d8.dll`, porque a pasta do jogo tem prioridade na busca de DLLs.
- O repo entrega o preset `reshade/PickupHD.ini`: bloom, cor/vibrância, nitidez (CAS) e SSAO, se o buffer de profundidade for acessível. Ele tem uma tecla para ligar e desligar tudo.
- Só entram shaders com licença permissiva.

### `Jogar.bat` e `Jogar em janela.bat`

Rodam `Pickup.exe -driver gtDirect3D8` (o segundo acrescenta `-windowed`). O `-driver` pula a janela "Escolha a placa de vídeo" e escolhe o único renderizador que passa pelo nosso `d3d8.dll`.

## Estrutura do repo

```
pickup-express-hd/
  README.md
  LICENSE
  .gitignore              exclui arquivos do jogo, build/, saídas do setup e binários de terceiros
  dll/                    d3d8.dll: src/ (config, device, engine_hooks, hud_math, capture), tests/, projeto do VS
  third_party/d3d8to9/    fork, com a licença original
  tools/                  setup.py, patch_exe.py, gti.py, upscale.py
  tests/                  pytest
  reshade/PickupHD.ini
  docs/                   specs, planos e como-jogar.md
```

## Testes e verificação

- **Python (pytest):**
  - `gti.py` é testado lendo e gravando de novo imagens sintéticas, criadas pelo próprio teste.
  - `patch_exe.py` é testado em bytes fabricados.
  - Testes com arquivos reais do jogo só rodam se `PXHD_GAME_DIR` estiver definido. Sem ele, são pulados.
- **C++:** testes unitários de `hud_math` e `config` num executável pequeno compilado junto com a DLL.
- **Dentro do jogo:** o `autoshot` e o `pxhd.log` registram a resolução, o MSAA, os hooks instalados e o formato de cada textura carregada. Com isso dá para rodar o jogo em janela e conferir o resultado sem depender de alguém olhando.
- **Teste final, feito pelo usuário:** jogar uma partida de cada modo e uma partida em LAN contra uma cópia sem o mod.

## Tratamento de erros

| Onde | Situação | Comportamento |
|---|---|---|
| Setup | Exe com hash desconhecido | Para antes de gravar qualquer coisa e mostra os hashes esperados |
| Setup | Pasta de saída já existe | Só sobrescreve com `--force` |
| Setup | Pouco espaço em disco | Para antes de copiar |
| Setup | Sem upscaler ou GPU sem Vulkan | Pula as texturas avisando; o mod funciona sem elas |
| DLL | Valor inválido no ini | Usa o padrão e avisa no log |
| DLL | Bytes do hook diferentes do esperado | Desliga só aquele recurso, registra no log e o jogo continua |
| DLL | MSAA não suportado | Usa o maior nível suportado |
| DLL | Problema para diagnosticar | `safe_mode=1` deixa só a conversão D3D8→D3D9 |
| Texturas | Uma textura falha | Fica a original e ela entra no relatório |

## Fases

Cada fase tem o seu plano de implementação e termina com algo jogável.

1. **Fundação.** Instalar o toolchain. Compilar o fork do d3d8to9 como `d3d8.dll`, com `config` e `capture`. Escrever o `setup.py` mínimo (conferir, copiar, instalar a DLL, o `pxhd.ini` e os atalhos).
   *Pronto quando:* o jogo roda pelo nosso DLL, na resolução já configurada no jogo, com imagem igual à do Direct3D 8 do Windows (screenshots comparados no menu e numa corrida), o F12 salva PNG e o `pxhd.log` mostra a criação do device.
2. **HD.** Patch da resolução e do LAA, MSAA, anisotrópico, janela/borderless, vsync e limite de FPS. As imagens do menu de resolução foram para a fase 4 e o HUD em escala para a fase 3 (ver o plano 2).
   *Pronto quando:* o jogo roda na resolução nativa com MSAA e anisotrópico, aguenta 15 minutos de partida sem crash, a velocidade do jogo com e sem limite de FPS está medida e a LAN contra uma cópia sem mod funciona.
   *Resultado (2026-11-27):* corrida em 2560x1440, borderless, `msaa=4` e `anisotropy=16`, ocupando a tela inteira. Em windowed/borderless o `gtDirect3D8.dll` cria o Z-buffer no tamanho do monitor, então a DLL aplica o MSAA do backbuffer a qualquer Z-buffer do mesmo tamanho ou maior (sem isso o D3D9 descartava o 3D). O `LockRect` no backbuffer com MSAA é emulado. FPS alto não acelera o jogo, por isso `fps_limit` passou a `0`. O primeiro teste de 15 minutos parou com 0xC0000005 ao usar Pausa → "Abortar o game" → "Sim". Esse crash é do jogo original: acontece com o `Pickup.exe` original (sem o patch de resoluções e sem LAA) e sem o `d3d8.dll` do mod, e também com o mod em `safe_mode=1`, com `msaa=0` e em 1920x1080. O mod não corrige esse crash. No segundo teste (jogando, com o mod) o jogo fechou da mesma forma por volta dos 3 minutos de corrida, sem usar o "Abortar". Uma corrida sem o mod, com o exe original e sem apertar nenhuma tecla, também fechou com 0xC0000005 antes de chegar a 3 minutos. Então o jogo cai também no fim natural da corrida, e os "15 minutos de partida" não são possíveis nem no jogo original neste Windows. Próximo passo: descobrir o módulo e o endereço do crash. **Pendente:** refazer os 15 minutos sem usar o "Abortar o game" e a LAN contra uma cópia sem o mod (precisa de 2 PCs).
   *Defeitos visuais vistos e ainda abertos:* (1) os dígitos do tempo da corrida aparecem com pedaços de outros caracteres embaixo. É igual sem o mod (exe original, D3D8 do Windows), então vem do jogo em GPU e driver atuais; candidato à fase 3, que mexe no HUD. (2) Um flash de tela verde no carregamento da corrida, rápido demais para os prints de 1 em 1 segundo; não se sabe se acontece sem o mod. (3) No menu de cenário, a prévia ("COUNTRY") aparece duplicada e cortada à direita, visto com o mod e ainda não conferido sem ele.
3. **Widescreen e HUD.** Spike curto: instrumentar `SetFov`, `SetWindow`, `SetCentre` e `GtDevice::Blit*` para entender como o motor monta a câmera e o HUD. Depois implementar o Hor+, o HUD **em escala proporcional à resolução** e os menus em 4:3.
   *Pronto quando:* em 16:9 a altura visível é igual à do 4:3 com mais largura, o velocímetro e o minimapa continuam redondos e as telas de menu não esticam.
4. **Texturas.** Levantar o id do ARGB8888 e o CRC do `.gti`. Escrever `gti.py` e `upscale.py` e integrar ao setup, incluindo as imagens do menu de resolução (vindas da fase 2).
   *Pronto quando:* as 830 texturas são convertidas, o log mostra que o jogo as carregou em ARGB8888 e o processo fica abaixo de ~1,5 GB de memória numa partida.
5. **Efeitos e release.** Preset do ReShade, `docs/como-jogar.md`, README e primeira release no GitHub.
   *Pronto quando:* o preset liga e desliga por tecla, o jogo se mantém a 60 FPS ou mais (vsync ligado, sem limite por padrão) na resolução nativa com o preset ligado e o README explica a instalação do zero.

## Riscos e planos B

| Risco | Plano A | Plano B |
|---|---|---|
| O motor recusa `.gti` ARGB8888 ou maior | Trocar os arquivos no disco | A DLL troca a textura pelo hash do conteúdo na hora do `UnlockRect` |
| O aspecto não é controlado pelo `SetFov` | Hook no IAT do `SetFov` | Patch no cálculo de projeção dentro do `Cc.dll` (na cópia) |
| O HUD não passa pelos `Blit*` da forma esperada | Hooks em `GtDevice::Blit*`/`Fill` | Separar o HUD na DLL pelos vértices (sem teste de profundidade, desenhado depois do 3D) |
| A lógica do jogo depende do FPS | Medido na fase 2: não depende, `fps_limit=0` por padrão | Se aparecer efeito em FPS muito alto, `fps_limit=60` no `pxhd.ini` |
| Memória com texturas 4x | 2x por padrão e LAA | 4x só para as texturas de interface |
| ReShade não acha o buffer de profundidade | Configuração do ReShade para D3D9 | Preset sem SSAO |

## Conteúdo de terceiros

- **Nada do jogo entra no git:** nem exe, nem DLLs, nem texturas, nem as saídas do setup.
- **d3d8to9:** é um fork vendorizado em `third_party/`, com a licença original. A licença é conferida no dia do fork.
- **ReShade e Real-ESRGAN:** não entram no repo. O usuário instala ou baixa pelos links oficiais do README, e o setup recebe o caminho do upscaler por `--upscaler`.
