#include <cmath>

#include "hud_math.hpp"
#include "test.hpp"

using namespace pxhd;

TEST(hor_plus_keeps_4_3) {
    CHECK(std::fabs(hor_plus_fov(90.0f, 4.0f / 3.0f) - 90.0f) < 1e-4f);
    CHECK(std::fabs(hor_plus_fov(60.0f, 1.0f) - 60.0f) < 1e-4f);
}

TEST(hor_plus_widens_16_9) {
    // 90° em 4:3 -> tan(45°)=1 -> 2*atan(16/9 / (4/3)) = 2*atan(4/3) = 106.26°
    CHECK(std::fabs(hor_plus_fov(90.0f, 16.0f / 9.0f) - 106.260f) < 0.01f);
}

TEST(hor_plus_keeps_vertical_fov) {
    const float fov = 75.0f, aspect = 21.0f / 9.0f;
    const float wide = hor_plus_fov(fov, aspect);
    const float k = 3.14159265f / 360.0f;
    const float v43 = std::atan(std::tan(fov * k) * 0.75f);
    const float vwide = std::atan(std::tan(wide * k) / aspect);
    CHECK(std::fabs(v43 - vwide) < 1e-4f);
}

TEST(hud_anchor_thirds) {
    CHECK(hud_anchor(100.0f, 2560.0f) == 0.0f);
    CHECK(hud_anchor(1280.0f, 2560.0f) == 0.5f);
    CHECK(hud_anchor(2500.0f, 2560.0f) == 1.0f);
}

TEST(hud_scale_by_height) {
    CHECK(std::fabs(hud_scale_factor(2560.0f, 1440.0f) - 3.0f) < 1e-5f);
    CHECK(std::fabs(hud_scale_factor(640.0f, 480.0f) - 1.0f) < 1e-5f);
    CHECK(std::fabs(hud_scale_factor(320.0f, 240.0f) - 1.0f) < 1e-5f);  // nunca encolhe
}

TEST(hud_map_keeps_anchor_edge) {
    // elemento a 10 px da borda direita numa tela de 2560: com escala 3 fica a 30 px
    CHECK(std::fabs(hud_map(2550.0f, 1.0f, 2560.0f, 3.0f) - 2530.0f) < 1e-3f);
    CHECK(std::fabs(hud_map(10.0f, 0.0f, 2560.0f, 3.0f) - 30.0f) < 1e-3f);
    CHECK(std::fabs(hud_map(1290.0f, 0.5f, 2560.0f, 3.0f) - 1310.0f) < 1e-3f);
}
