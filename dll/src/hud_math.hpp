#pragma once

namespace pxhd {

// FOV horizontal (graus) que mantém a altura visível do 4:3 numa janela de proporção aspect (Hor+).
// Janelas de 4:3 ou mais estreitas ficam com o FOV original.
float hor_plus_fov(float fov_deg, float aspect);

// Âncora de um elemento do HUD: 0 = início (esquerda/topo), 0.5 = centro, 1 = fim (direita/baixo),
// escolhida pelo terço da tela em que o centro do elemento cai.
float hud_anchor(float center, float extent);

// Escala do HUD: o jogo desenha o HUD com tamanhos pensados para 640x480.
float hud_scale_factor(float width, float height);

// Leva uma coordenada do HUD para a escala nova, mantendo a distância relativa à âncora.
inline float hud_map(float v, float anchor, float extent, float scale) {
    const float a = anchor * extent;
    return a + (v - a) * scale;
}

}  // namespace pxhd
