# Como jogar o PickUp Express HD

## Abrir o jogo

Use os atalhos que o instalador cria na Área de Trabalho e no menu Iniciar:

- **PickUp Express HD**: tela cheia (do tamanho do monitor);
- **PickUp Express HD (janela)**: numa janela.

Na pasta `Pickup Express HD` também há `Jogar.bat` e `Jogar em janela.bat`, que fazem o mesmo.

Os atalhos escolhem sozinhos o renderizador Direct3D 8, que é onde o mod funciona. Abrir o `Pickup.exe` direto usa o renderizador salvo nas configurações do jogo (as mesmas do jogo original) e pode rodar **sem** o mod.

## Primeira vez

1. No menu, vá em **Configurações → Resolução** e escolha a última opção, que é a resolução nativa do seu monitor. As três opções mostram as resoluções novas.
2. Comece uma corrida. O HUD dos cantos já sai na escala da tela, e a visão é widescreen.

## Teclas do mod

| Tecla | Faz |
|---|---|
| F11 | liga e desliga os efeitos (nitidez, bloom, cor) |
| F12 | screenshot, salvo em `screenshots\` |

As teclas do jogo continuam as mesmas (ESC pausa).

## Multiplayer com amigos em outra cidade

1. Todos instalam o [Radmin VPN](https://www.radmin-vpn.com/) e entram na mesma rede.
2. Quem cria a partida usa **Multiplayer → criar servidor**; os outros veem o servidor na lista.
3. O `wsock32.dll` da pasta do jogo corrige o travamento no carregamento depois do "Iniciar". Ele precisa estar na pasta de **todos**: a cópia HD já vem com ele, e quem joga com o jogo sem o mod deve copiá-lo para a pasta do `Pickup.exe`.

Se alguém ficar preso no carregamento, crie um arquivo vazio `pxnet-log.txt` na pasta do jogo de cada um, jogue de novo e guarde os `pxnet.log` que aparecerem.

## Se algo der errado

- **Tela preta ou o jogo não abre:** em `pxhd.ini`, troque `window_mode` para `windowed`; se continuar, use `safe_mode=1`. O `pxhd.log` mostra o que aconteceu.
- **Lento:** diminua `msaa` para `2` ou `0`, ou desligue os efeitos com F11 (ou `effects=0`).
- **Quer o visual original:** `effects=0`, `widescreen=off` e `hud=off`.
