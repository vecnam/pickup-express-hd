#include "pxhd.hpp"

#include <windows.h>

#include <mutex>
#include <string>

#include "capture.hpp"
#include "config.hpp"
#include "d3dx9.hpp"  // do d3d8to9: tipos PFN_D3DX* e os três ponteiros globais
#include "log.hpp"
#include "text.hpp"
#include "version.hpp"

namespace pxhd {
namespace {

std::once_flag g_once;
Capture g_capture;

std::wstring exe_dir() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring s(path, n);
    const size_t slash = s.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring(L".") : s.substr(0, slash);
}

// Substitutos para quando o d3dx9_43.dll não existe: o d3d8to9 deixa de abortar e só o que
// depende dele (shaders programáveis, CopyRects) falha. Em 32 bits, todos esses parâmetros têm 4 bytes.
HRESULT WINAPI d3dx_stub4(void*, void*, void*, void*) { return E_NOTIMPL; }
HRESULT WINAPI d3dx_stub7(void*, void*, void*, void*, void*, void*, void*) { return E_NOTIMPL; }
HRESULT WINAPI d3dx_stub8(void*, void*, void*, void*, void*, void*, void*, void*) { return E_NOTIMPL; }

void log_params(const char* what, const D3DPRESENT_PARAMETERS& pp) {
    PXHD_INFO("%s: %ux%u formato=%d buffers=%u msaa=%d swap=%d janela=%d refresh=%u intervalo=0x%X zbuffer=%d formato_z=%d",
              what, pp.BackBufferWidth, pp.BackBufferHeight, static_cast<int>(pp.BackBufferFormat), pp.BackBufferCount,
              static_cast<int>(pp.MultiSampleType), static_cast<int>(pp.SwapEffect), pp.Windowed ? 1 : 0,
              pp.FullScreen_RefreshRateInHz, pp.PresentationInterval, pp.EnableAutoDepthStencil ? 1 : 0,
              static_cast<int>(pp.AutoDepthStencilFormat));
}

}  // namespace

void on_create8() {
    std::call_once(g_once, [] {
        const std::wstring dir = exe_dir();
        const ConfigResult cfg = parse_config(read_ini_section(dir + L"\\pxhd.ini", L"pxhd"));
        const Config& c = cfg.config;
        log_open(dir + L"\\pxhd.log", c.log_level);
        PXHD_INFO("PickUp Express HD %s (d3d8.dll)", PXHD_VERSION);
        PXHD_INFO("pasta do jogo: %s", to_utf8(dir).c_str());
        for (const std::string& w : cfg.warnings) PXHD_ERROR("pxhd.ini: %s", w.c_str());
        PXHD_INFO("config: screenshot_key=0x%02X autoshot=%u item(ns) log_level=%d safe_mode=%d", c.screenshot_vk,
                  static_cast<unsigned>(c.autoshot_seconds.size()), static_cast<int>(c.log_level), c.safe_mode ? 1 : 0);
        if (c.safe_mode) {
            PXHD_INFO("safe_mode=1: recursos do mod desligados, só a conversão D3D8->D3D9");
        } else {
            g_capture.configure(c.screenshot_vk, c.autoshot_seconds, dir + L"\\screenshots");
        }
        if (!LoadLibraryW(L"d3dx9_43.dll")) {
            D3DXAssembleShader = reinterpret_cast<PFN_D3DXAssembleShader>(&d3dx_stub7);
            D3DXDisassembleShader = reinterpret_cast<PFN_D3DXDisassembleShader>(&d3dx_stub4);
            D3DXLoadSurfaceFromSurface = reinterpret_cast<PFN_D3DXLoadSurfaceFromSurface>(&d3dx_stub8);
            PXHD_ERROR("d3dx9_43.dll não encontrado: shaders programáveis e CopyRects ficam desativados");
        }
    });
}

void before_create_device(const D3DPRESENT_PARAMETERS& pp, UINT adapter, DWORD behavior) {
    PXHD_INFO("CreateDevice no adaptador %u, flags=0x%X", adapter, behavior);
    log_params("CreateDevice", pp);
}

void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp) {
    (void)device;  // a fase 2 usa
    PXHD_INFO("device criado (%ux%u)", pp.BackBufferWidth, pp.BackBufferHeight);
    g_capture.on_device_created();
}

void before_reset(const D3DPRESENT_PARAMETERS& pp) {
    log_params("Reset", pp);
}

void on_present(IDirect3DDevice9* device) {
    g_capture.on_present(device);
}

}  // namespace pxhd
