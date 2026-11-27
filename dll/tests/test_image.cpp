#include "image.hpp"
#include "test.hpp"

TEST(image_r5g6b5_with_pitch) {
    // 2x2 com pitch 6: 2 bytes de sobra em cada linha
    const uint8_t src[] = {
        0x00, 0xF8, 0xE0, 0x07, 0xAA, 0xAA,  // vermelho, verde, sobra
        0x1F, 0x00, 0x00, 0x00, 0xAA, 0xAA,  // azul, preto, sobra
    };
    std::vector<uint8_t> out;
    CHECK(pxhd::to_bgra8(D3DFMT_R5G6B5, src, 6, 2, 2, out));
    const std::vector<uint8_t> expected = {
        0, 0, 255, 255, 0, 255, 0, 255,
        255, 0, 0, 255, 0, 0, 0, 255,
    };
    CHECK(out == expected);
}

TEST(image_x8r8g8b8_forces_alpha) {
    const uint8_t src[] = {10, 20, 30, 0};
    std::vector<uint8_t> out;
    CHECK(pxhd::to_bgra8(D3DFMT_X8R8G8B8, src, 4, 1, 1, out));
    CHECK((out == std::vector<uint8_t>{10, 20, 30, 255}));
}

TEST(image_x1r5g5b5) {
    const uint8_t src[] = {0x00, 0x7C, 0xE0, 0x03, 0x1F, 0x00, 0x10, 0x42};
    std::vector<uint8_t> out;
    CHECK(pxhd::to_bgra8(D3DFMT_X1R5G5B5, src, 8, 4, 1, out));
    const std::vector<uint8_t> expected = {
        0, 0, 255, 255, 0, 255, 0, 255, 255, 0, 0, 255, 132, 132, 132, 255,
    };
    CHECK(out == expected);
}

TEST(image_rejects_unsupported_format) {
    const uint8_t src[] = {0};
    std::vector<uint8_t> out{1, 2, 3};
    CHECK(!pxhd::to_bgra8(D3DFMT_A8, src, 1, 1, 1, out));
    CHECK(out.empty());
}
