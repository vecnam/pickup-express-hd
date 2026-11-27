#pragma once
#include <d3d9.h>

#include <string>
#include <vector>

namespace pxhd {

// Screenshot do back buffer por tecla (só com a janela do jogo em foco) e em momentos fixos (autoshot),
// contados a partir do primeiro device criado no processo.
// Enquanto configure() não for chamado, não faz nada (safe_mode).
class Capture {
public:
    void configure(unsigned screenshot_vk, std::vector<int> autoshot_seconds, std::wstring out_dir);
    void on_device_created();
    void on_present(IDirect3DDevice9* device);

private:
    bool save_backbuffer(IDirect3DDevice9* device, const std::wstring& path);
    std::wstring next_manual_name();

    bool enabled_ = false;
    unsigned vk_ = 0;
    std::vector<int> autoshot_;
    size_t next_autoshot_ = 0;
    std::wstring dir_;
    ULONGLONG device_tick_ = 0;
    bool key_was_down_ = false;
    int manual_count_ = 0;
};

}  // namespace pxhd
