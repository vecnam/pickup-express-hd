#include <cmath>

#include "test.hpp"
#include "video.hpp"

using namespace pxhd;

TEST(video_pick_msaa) {
    bool all[17] = {};
    all[2] = all[4] = all[8] = true;
    CHECK(pick_msaa(8, all) == 8);
    CHECK(pick_msaa(0, all) == 0);

    bool up_to_4[17] = {};
    up_to_4[2] = up_to_4[4] = true;
    CHECK(pick_msaa(8, up_to_4) == 4);

    bool none[17] = {};
    CHECK(pick_msaa(4, none) == 0);
}

TEST(video_min_filter_and_anisotropy) {
    CHECK(min_filter_override(D3DTEXF_LINEAR, 16) == D3DTEXF_ANISOTROPIC);
    CHECK(min_filter_override(D3DTEXF_POINT, 16) == D3DTEXF_POINT);
    CHECK(min_filter_override(D3DTEXF_LINEAR, 0) == D3DTEXF_LINEAR);
    CHECK(min_filter_override(D3DTEXF_LINEAR, 1) == D3DTEXF_LINEAR);

    CHECK(clamp_anisotropy(16, 8) == 8u);
    CHECK(clamp_anisotropy(4, 16) == 4u);
    CHECK(clamp_anisotropy(0, 16) == 0u);
}

TEST(video_fit_rect) {
    const RECT pillar = fit_rect(640, 480, 2560, 1440);
    CHECK(pillar.left == 320 && pillar.top == 0 && pillar.right == 2240 && pillar.bottom == 1440);

    const RECT full = fit_rect(2560, 1440, 2560, 1440);
    CHECK(full.left == 0 && full.top == 0 && full.right == 2560 && full.bottom == 1440);

    const RECT letter = fit_rect(1920, 1080, 1280, 1024);
    CHECK(letter.left == 0 && letter.top == 152 && letter.right == 1280 && letter.bottom == 872);
}

TEST(video_frame_pacer) {
    FramePacer p60(60);
    CHECK(p60.wait_ms(0.0) == 0.0);
    const double w1 = p60.wait_ms(0.0);
    CHECK(std::fabs(w1 - 1000.0 / 60.0) < 0.05);

    FramePacer hitch(60);
    CHECK(hitch.wait_ms(0.0) == 0.0);
    CHECK(hitch.wait_ms(100.0) == 0.0);
    const double after_hitch = hitch.wait_ms(100.0);
    CHECK(std::fabs(after_hitch - 1000.0 / 60.0) < 0.05);

    FramePacer unlimited(0);
    CHECK(unlimited.wait_ms(0.0) == 0.0);
    CHECK(unlimited.wait_ms(5.0) == 0.0);
    CHECK(unlimited.wait_ms(5.0) == 0.0);
}
