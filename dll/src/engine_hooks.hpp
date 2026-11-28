#pragma once
#include <d3d9.h>
#include <windows.h>

#include "config.hpp"

// Ganchos no motor do jogo (Cc.dll), instalados na tabela de importação do Pickup.exe e na vtable do GtDevice.
//  - Widescreen Hor+: CcCamera::SetFov/SetWindow recebem o FOV pedido pelo jogo e aplicam a versão Hor+
//    conforme a proporção da janela da câmera (o motor usa FOV horizontal: escala = (largura/2)/tan(fov/2)).
//  - HUD em escala: as chamadas GtDevice::Blit*/Fill vindas do Pickup.exe (e os textos de GtFont::Print*) são
//    marcadas; os triângulos que elas mandam ao renderizador (GtDevice vtable+0x50, DrawTriangle de GtVertex, com
//    x em +0x8 e y em +0xC) são ampliados em altura/480 a partir da âncora (canto, borda ou centro) do elemento.
namespace pxhd {

// Instala os ganchos (uma vez). Chamado no primeiro Direct3DCreate8, quando o Cc.dll já está carregado.
void install_engine_hooks(const Config& config);

// Tamanho da tela em que o jogo desenha o HUD (o backbuffer pedido pelo jogo).
void engine_set_screen(UINT width, UINT height);

}  // namespace pxhd
