#pragma once
#include <cstdint>
#include <string>

namespace pxhd {

// Grava BGRA 8 bits (largura*4 bytes por linha) como PNG usando o WIC do Windows.
bool write_png_bgra(const std::wstring& path, const uint8_t* bgra, int width, int height);

}  // namespace pxhd
