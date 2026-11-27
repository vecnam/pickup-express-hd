#include <algorithm>

#include "png_writer.hpp"
#include "test.hpp"
#include "test_util.hpp"

TEST(png_roundtrip_2x2) {
    const uint8_t bgra[] = {
        255, 0, 0, 255, 0, 255, 0, 255,
        0, 0, 255, 255, 10, 20, 30, 255,
    };
    const std::wstring path = temp_file(L"pxhd_test.png");
    CHECK(pxhd::write_png_bgra(path, bgra, 2, 2));
    std::vector<uint8_t> back;
    UINT w = 0, h = 0;
    CHECK(read_png_bgra(path, back, w, h));
    DeleteFileW(path.c_str());
    CHECK(w == 2 && h == 2);
    CHECK(back.size() == sizeof(bgra) && std::equal(back.begin(), back.end(), bgra));
}

TEST(png_rejects_bad_input) {
    const uint8_t px[4] = {0, 0, 0, 255};
    CHECK(!pxhd::write_png_bgra(temp_file(L"pxhd_bad.png"), nullptr, 2, 2));
    CHECK(!pxhd::write_png_bgra(temp_file(L"pxhd_bad.png"), px, 0, 1));
}
