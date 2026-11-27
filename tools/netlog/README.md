# pxnet: correção e log do multiplayer

`wsock32.dll` para a pasta do jogo. Ele repassa toda a rede ao `wsock32.dll` do Windows e corrige a entrada em partidas pela internet ou por VPN (Radmin).

## O bug

O jogo usa só UDP. O servidor escuta na porta 19900, e quem procura partida manda broadcast para `255.255.255.255:19900`. Ao entrar, o cliente não usa o IP onde achou o servidor: faz `gethostbyaddr(IP)` para pegar o nome e depois `gethostbyname(nome)`. Pelo Radmin, o nome volta com todos os IPs do host, e o primeiro pode ser o da rede local dele, inalcançável de outra cidade. Essa tentativa falha, e numa entrada seguinte o cliente confirma a ordem de iniciar mas não carrega nunca. O host carrega e fica esperando até o cliente sair.

## A correção

`gethostbyaddr` devolve o próprio IP como nome, então o `gethostbyname` seguinte devolve exatamente esse IP. Ela precisa estar em quem **entra** na partida. Foi testada pelo Radmin com dois PCs em 2026-11-27.

## Opções (arquivos na pasta do jogo)

| Arquivo | Efeito |
|---|---|
| `pxnet-log.txt` | Grava `pxnet.log`: cada `socket`, `bind`, `sendto` e `recvfrom`, com endereço, porta, thread e o começo do pacote |
| `pxnet-so-radmin.txt` | Descarta tudo o que não for `26.x.x.x`, para simular um jogador em outra cidade com os dois PCs na mesma casa |

## Compilar

```powershell
cmake -S tools/netlog -B build-netlog -A Win32
cmake --build build-netlog --config Release
```

Resultado: `build-netlog/Release/wsock32.dll` (32 bits, sem depender do Visual C++ Redistributable).
