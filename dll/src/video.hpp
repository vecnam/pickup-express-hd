#pragma once
#include <d3d9.h>
#include <windows.h>

namespace pxhd {

// Escolhe o maior nível de MSAA <= wanted que esteja marcado em supported[2..16], ou 0.
int pick_msaa(int wanted, const bool supported[17]);

// Troca LINEAR por ANISOTROPIC quando aniso > 1; outros filtros ficam intactos.
DWORD min_filter_override(DWORD value, unsigned aniso);

// Limita o nível anisotrópico pedido ao máximo suportado pela GPU.
unsigned clamp_anisotropy(unsigned wanted, unsigned device_max);

// Maior retângulo centralizado dentro de dst_w x dst_h mantendo a proporção src_w : src_h.
RECT fit_rect(int src_w, int src_h, int dst_w, int dst_h);

// Controla o ritmo de quadros pelo tempo em milissegundos, sem tentar compensar atrasos longos.
class FramePacer {
public:
    explicit FramePacer(int fps_limit);
    double wait_ms(double now_ms);

private:
    double period_ms_ = 0.0;
    double next_ms_ = 0.0;
    bool started_ = false;
};

}  // namespace pxhd
