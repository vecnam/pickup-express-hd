#include "image.hpp"

namespace pxhd {
namespace {

inline uint8_t expand5(unsigned v) { return static_cast<uint8_t>((v << 3) | (v >> 2)); }
inline uint8_t expand6(unsigned v) { return static_cast<uint8_t>((v << 2) | (v >> 4)); }

bool supported(D3DFORMAT f) {
    return f == D3DFMT_A8R8G8B8 || f == D3DFMT_X8R8G8B8 || f == D3DFMT_R5G6B5 || f == D3DFMT_X1R5G5B5 ||
           f == D3DFMT_A1R5G5B5;
}

}  // namespace

bool to_bgra8(D3DFORMAT format, const uint8_t* src, int pitch, int width, int height, std::vector<uint8_t>& out) {
    out.clear();
    if (!src || width <= 0 || height <= 0 || !supported(format)) return false;
    out.resize(static_cast<size_t>(width) * height * 4);
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = src + static_cast<size_t>(y) * pitch;
        uint8_t* dst = out.data() + static_cast<size_t>(y) * width * 4;
        for (int x = 0; x < width; ++x, dst += 4) {
            if (format == D3DFMT_A8R8G8B8 || format == D3DFMT_X8R8G8B8) {
                dst[0] = row[x * 4 + 0];
                dst[1] = row[x * 4 + 1];
                dst[2] = row[x * 4 + 2];
            } else {
                const unsigned p = row[x * 2] | (row[x * 2 + 1] << 8);
                if (format == D3DFMT_R5G6B5) {
                    dst[0] = expand5(p & 0x1F);
                    dst[1] = expand6((p >> 5) & 0x3F);
                    dst[2] = expand5((p >> 11) & 0x1F);
                } else {  // X1R5G5B5 e A1R5G5B5
                    dst[0] = expand5(p & 0x1F);
                    dst[1] = expand5((p >> 5) & 0x1F);
                    dst[2] = expand5((p >> 10) & 0x1F);
                }
            }
            dst[3] = 255;
        }
    }
    return true;
}

}  // namespace pxhd
