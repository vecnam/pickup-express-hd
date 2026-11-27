#pragma once
#include <d3d9.h>

#include <cstdint>
#include <vector>

namespace pxhd {

// Converte pixels de uma superfície D3D para BGRA 8 bits, com alpha sempre 255.
// Aceita A8R8G8B8, X8R8G8B8, R5G6B5, X1R5G5B5 e A1R5G5B5; outros formatos devolvem false e out vazio.
bool to_bgra8(D3DFORMAT format, const uint8_t* src, int pitch, int width, int height, std::vector<uint8_t>& out);

}  // namespace pxhd
