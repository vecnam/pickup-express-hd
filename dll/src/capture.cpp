#include "capture.hpp"

#include <windows.h>

#include "image.hpp"
#include "log.hpp"
#include "png_writer.hpp"
#include "text.hpp"

namespace pxhd {
namespace {

bool our_window_has_focus() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

}  // namespace

void Capture::configure(unsigned screenshot_vk, std::vector<int> autoshot_seconds, std::wstring out_dir) {
    enabled_ = true;
    vk_ = screenshot_vk;
    autoshot_ = std::move(autoshot_seconds);
    next_autoshot_ = 0;
    dir_ = std::move(out_dir);
}

void Capture::on_device_created() {
    // O jogo cria um device novo ao entrar numa corrida: o relógio do autoshot conta do primeiro device,
    // senão cada autoshot seria regravado a cada troca de device.
    if (device_tick_ == 0) device_tick_ = GetTickCount64();
}

void Capture::on_present(IDirect3DDevice9* device) {
    if (!enabled_ || !device) return;
    const bool down = (GetAsyncKeyState(static_cast<int>(vk_)) & 0x8000) != 0;
    if (down && !key_was_down_ && our_window_has_focus()) {
        save_backbuffer(device, next_manual_name());
    }
    key_was_down_ = down;
    if (next_autoshot_ < autoshot_.size() && device_tick_ != 0) {
        const ULONGLONG due = static_cast<ULONGLONG>(autoshot_[next_autoshot_]) * 1000;
        if (GetTickCount64() - device_tick_ >= due) {
            save_backbuffer(device, dir_ + L"\\autoshot_" + std::to_wstring(autoshot_[next_autoshot_]) + L"s.png");
            ++next_autoshot_;
        }
    }
}

std::wstring Capture::next_manual_name() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf_s(name, L"\\pxhd_%04u%02u%02u-%02u%02u%02u_%d.png", static_cast<unsigned>(t.wYear), static_cast<unsigned>(t.wMonth),
               static_cast<unsigned>(t.wDay), static_cast<unsigned>(t.wHour), static_cast<unsigned>(t.wMinute),
               static_cast<unsigned>(t.wSecond), ++manual_count_);
    return dir_ + name;
}

bool Capture::save_backbuffer(IDirect3DDevice9* device, const std::wstring& path) {
    CreateDirectoryW(dir_.c_str(), nullptr);
    IDirect3DSurface9* back = nullptr;
    IDirect3DSurface9* resolved = nullptr;
    IDirect3DSurface9* sysmem = nullptr;
    D3DSURFACE_DESC desc = {};
    bool ok = false;
    if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && SUCCEEDED(back->GetDesc(&desc))) {
        IDirect3DSurface9* source = back;
        if (desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
            // Com MSAA o back buffer precisa ser resolvido antes de ser lido
            source = nullptr;
            if (SUCCEEDED(device->CreateRenderTarget(desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE,
                                                     &resolved, nullptr)) &&
                SUCCEEDED(device->StretchRect(back, nullptr, resolved, nullptr, D3DTEXF_NONE))) {
                source = resolved;
            }
        }
        if (source &&
            SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &sysmem, nullptr)) &&
            SUCCEEDED(device->GetRenderTargetData(source, sysmem))) {
            D3DLOCKED_RECT lr = {};
            if (SUCCEEDED(sysmem->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
                std::vector<uint8_t> bgra;
                const int w = static_cast<int>(desc.Width);
                const int h = static_cast<int>(desc.Height);
                if (to_bgra8(desc.Format, static_cast<const uint8_t*>(lr.pBits), lr.Pitch, w, h, bgra)) {
                    ok = write_png_bgra(path, bgra.data(), w, h);
                }
                sysmem->UnlockRect();
            }
        }
    }
    if (sysmem) sysmem->Release();
    if (resolved) resolved->Release();
    if (back) back->Release();
    if (ok) {
        PXHD_INFO("screenshot salvo: %s (%ux%u, formato %d)", to_utf8(path).c_str(), desc.Width, desc.Height,
                  static_cast<int>(desc.Format));
    } else {
        PXHD_ERROR("falha ao salvar o screenshot %s (formato %d)", to_utf8(path).c_str(), static_cast<int>(desc.Format));
    }
    return ok;
}

}  // namespace pxhd
