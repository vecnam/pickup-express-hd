#include "video.hpp"

#include <algorithm>
#include <cstdint>

namespace pxhd {

int pick_msaa(int wanted, const bool supported[17]) {
    if (!supported || wanted < 2) return 0;
    const int cap = (std::min)(wanted, 16);
    for (int n = cap; n >= 2; --n) {
        if (supported[n]) return n;
    }
    return 0;
}

DWORD min_filter_override(DWORD value, unsigned aniso) {
    if (aniso > 1 && value == D3DTEXF_LINEAR) {
        return D3DTEXF_ANISOTROPIC;
    }
    return value;
}

unsigned clamp_anisotropy(unsigned wanted, unsigned device_max) {
    return (std::min)(wanted, device_max);
}

RECT fit_rect(int src_w, int src_h, int dst_w, int dst_h) {
    if (dst_w <= 0 || dst_h <= 0) return RECT{0, 0, 0, 0};
    if (src_w <= 0 || src_h <= 0) return RECT{0, 0, dst_w, dst_h};

    const int64_t dst_by_src_h = static_cast<int64_t>(dst_w) * src_h;
    const int64_t dst_by_src_w = static_cast<int64_t>(dst_h) * src_w;
    if (dst_by_src_h > dst_by_src_w) {
        const int w = static_cast<int>((dst_by_src_w + src_h / 2) / src_h);
        const int left = (dst_w - w) / 2;
        return RECT{left, 0, left + w, dst_h};
    }
    const int h = static_cast<int>((dst_by_src_h + src_w / 2) / src_w);
    const int top = (dst_h - h) / 2;
    return RECT{0, top, dst_w, top + h};
}

FramePacer::FramePacer(int fps_limit)
    : period_ms_(fps_limit > 0 ? 1000.0 / static_cast<double>(fps_limit) : 0.0) {}

double FramePacer::wait_ms(double now_ms) {
    if (period_ms_ <= 0.0) return 0.0;
    if (!started_) {
        started_ = true;
        next_ms_ = now_ms + period_ms_;
        return 0.0;
    }
    if (now_ms >= next_ms_) {
        // Se o jogo atrasar mais de um quadro, recomeça sem tentar compensar quadros perdidos.
        if (now_ms - next_ms_ >= period_ms_) {
            next_ms_ = now_ms + period_ms_;
        } else {
            next_ms_ += period_ms_;
        }
        return 0.0;
    }
    const double wait = next_ms_ - now_ms;
    next_ms_ += period_ms_;
    return wait;
}

}  // namespace pxhd
