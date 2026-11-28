#include "hud_math.hpp"

#include <algorithm>
#include <cmath>

namespace pxhd {

float hor_plus_fov(float fov_deg, float aspect) {
    constexpr float kBase = 4.0f / 3.0f;
    constexpr float kPi = 3.14159265358979f;
    if (!(aspect > kBase) || !(fov_deg > 0.0f) || fov_deg >= 179.0f) return fov_deg;
    const float half = fov_deg * kPi / 360.0f;
    const float wide = 2.0f * std::atan(std::tan(half) * aspect / kBase);
    return std::min(wide * 360.0f / (2.0f * kPi), 170.0f);
}

float hud_anchor(float center, float extent) {
    if (center < extent / 3.0f) return 0.0f;
    if (center > extent * 2.0f / 3.0f) return 1.0f;
    return 0.5f;
}

float hud_scale_factor(float width, float height) {
    if (width <= 0.0f || height <= 0.0f) return 1.0f;
    const float s = std::min(width / 640.0f, height / 480.0f);
    return s > 1.0f ? s : 1.0f;
}

}  // namespace pxhd
