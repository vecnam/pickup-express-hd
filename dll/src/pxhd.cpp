#include "pxhd.hpp"

#include <mmsystem.h>
#include <windows.h>

#include <algorithm>
#include <mutex>
#include <string>

#include "capture.hpp"
#include "config.hpp"
#include "d3dx9.hpp"  // do d3d8to9: tipos PFN_D3DX* e os três ponteiros globais
#include "engine_hooks.hpp"
#include "postfx.hpp"
#include "log.hpp"
#include "text.hpp"
#include "version.hpp"
#include "video.hpp"

namespace pxhd {
namespace {

std::once_flag g_once;
Config g_config;
Capture g_capture;
PostFx g_postfx;
FramePacer g_pacer(0);

IDirect3D9* g_d3d9 = nullptr;
UINT g_adapter = D3DADAPTER_DEFAULT;
D3DDEVTYPE g_devtype = D3DDEVTYPE_HAL;

unsigned g_max_aniso = 1;
bool g_borderless_active = false;
bool g_borderless_verified = false;
bool g_windowed = true;
D3DMULTISAMPLE_TYPE g_msaa_type = D3DMULTISAMPLE_NONE;
DWORD g_msaa_rs = TRUE;  // último D3DRS_MULTISAMPLEANTIALIAS gravado no device
D3DSWAPEFFECT g_swap_effect = D3DSWAPEFFECT_DISCARD;
UINT g_src_w = 0;
UINT g_src_h = 0;
D3DFORMAT g_bb_format = D3DFMT_UNKNOWN;
DWORD g_present_interval = D3DPRESENT_INTERVAL_ONE;
HWND g_device_hwnd = nullptr;
RECT g_dest_rect = {};
int g_last_win_w = 0;
int g_last_win_h = 0;
RECT g_last_dest = {};

IDirect3DDevice9* g_aux_owner = nullptr;
IDirect3DSwapChain9* g_aux_swap = nullptr;
UINT g_aux_w = 0;
UINT g_aux_h = 0;

IDirect3DDevice9* g_msaa_owner = nullptr;
IDirect3DSurface9* g_msaa_resolved = nullptr;
IDirect3DSurface9* g_msaa_sys = nullptr;
IDirect3DTexture9* g_msaa_tex = nullptr;
UINT g_msaa_w = 0;
UINT g_msaa_h = 0;
D3DFORMAT g_msaa_fmt = D3DFMT_UNKNOWN;
IDirect3DSurface9* g_locked_surface = nullptr;
bool g_locked_readonly = false;
bool g_logged_msaa_lock = false;

struct TimerPeriodGuard {
    bool active = false;
    ~TimerPeriodGuard() {
        if (active) timeEndPeriod(1);
    }
} g_timer_period;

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

const char* window_mode_name(WindowMode m) {
    switch (m) {
        case WindowMode::Auto: return "auto";
        case WindowMode::Fullscreen: return "fullscreen";
        case WindowMode::Borderless: return "borderless";
        case WindowMode::Windowed: return "windowed";
    }
    return "auto";
}

void log_params(const char* what, const D3DPRESENT_PARAMETERS& pp) {
    PXHD_INFO("%s: %ux%u formato=%d buffers=%u msaa=%d swap=%d janela=%d refresh=%u intervalo=0x%X zbuffer=%d formato_z=%d",
              what, pp.BackBufferWidth, pp.BackBufferHeight, static_cast<int>(pp.BackBufferFormat), pp.BackBufferCount,
              static_cast<int>(pp.MultiSampleType), static_cast<int>(pp.SwapEffect), pp.Windowed ? 1 : 0,
              pp.FullScreen_RefreshRateInHz, pp.PresentationInterval, pp.EnableAutoDepthStencil ? 1 : 0,
              static_cast<int>(pp.AutoDepthStencilFormat));
}

double now_ms() {
    static const LARGE_INTEGER freq = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f;
    }();
    static const LARGE_INTEGER epoch = [] {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        return t;
    }();
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart - epoch.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
}

void release_aux_swap() {
    if (g_aux_swap) {
        g_aux_swap->Release();
        g_aux_swap = nullptr;
    }
    g_aux_owner = nullptr;
    g_aux_w = 0;
    g_aux_h = 0;
}

void release_msaa_staging() {
    g_locked_surface = nullptr;
    g_locked_readonly = false;
    if (g_msaa_tex) {
        g_msaa_tex->Release();
        g_msaa_tex = nullptr;
    }
    if (g_msaa_sys) {
        g_msaa_sys->Release();
        g_msaa_sys = nullptr;
    }
    if (g_msaa_resolved) {
        g_msaa_resolved->Release();
        g_msaa_resolved = nullptr;
    }
    g_msaa_owner = nullptr;
    g_msaa_w = 0;
    g_msaa_h = 0;
    g_msaa_fmt = D3DFMT_UNKNOWN;
}

D3DFORMAT resolve_bb_format(IDirect3D9* d3d, UINT adapter, D3DFORMAT fmt) {
    if (fmt != D3DFMT_UNKNOWN || !d3d) return fmt;
    D3DDISPLAYMODE dm = {};
    if (SUCCEEDED(d3d->GetAdapterDisplayMode(adapter, &dm))) return dm.Format;
    return D3DFMT_X8R8G8B8;
}

void apply_video_params(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, D3DPRESENT_PARAMETERS& pp) {
    if (g_config.safe_mode) return;

    if (g_config.window_mode == WindowMode::Fullscreen) {
        pp.Windowed = FALSE;
        pp.BackBufferFormat = resolve_bb_format(d3d, adapter, pp.BackBufferFormat);
        if (d3d && pp.BackBufferFormat == D3DFMT_A8R8G8B8 &&
            FAILED(d3d->CheckDeviceType(adapter, type, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, FALSE))) {
            pp.BackBufferFormat = D3DFMT_X8R8G8B8;
        }
    } else if (g_config.window_mode == WindowMode::Windowed || g_config.window_mode == WindowMode::Borderless) {
        pp.Windowed = TRUE;
        pp.FullScreen_RefreshRateInHz = 0;
    }

    pp.PresentationInterval = g_config.vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;

    if (g_config.msaa >= 2 && d3d) {
        const D3DFORMAT fmt = resolve_bb_format(d3d, adapter, pp.BackBufferFormat);
        bool supported[17] = {};
        for (int n = 2; n <= 16; ++n) {
            const auto ms = static_cast<D3DMULTISAMPLE_TYPE>(n);
            const bool color_ok = SUCCEEDED(d3d->CheckDeviceMultiSampleType(adapter, type, fmt, pp.Windowed, ms, nullptr));
            const bool depth_ok = pp.EnableAutoDepthStencil
                ? SUCCEEDED(d3d->CheckDeviceMultiSampleType(adapter, type, pp.AutoDepthStencilFormat, pp.Windowed, ms, nullptr))
                : (SUCCEEDED(d3d->CheckDeviceMultiSampleType(adapter, type, D3DFMT_D16, pp.Windowed, ms, nullptr)) ||
                   SUCCEEDED(d3d->CheckDeviceMultiSampleType(adapter, type, D3DFMT_D32, pp.Windowed, ms, nullptr)));
            supported[n] = color_ok && depth_ok;
        }
        const int picked = pick_msaa(g_config.msaa, supported);
        if (picked >= 2) {
            pp.MultiSampleType = static_cast<D3DMULTISAMPLE_TYPE>(picked);
            pp.MultiSampleQuality = 0;
            pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
            pp.Flags &= ~D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
        }
    }

    if (pp.MultiSampleType == D3DMULTISAMPLE_NONE && pp.Windowed && g_config.window_mode == WindowMode::Borderless) {
        // D3D9 só aceita pDestRect no Present quando o swap effect é COPY.
        pp.SwapEffect = D3DSWAPEFFECT_COPY;
    }
}

void setup_window(HWND hwnd, const D3DPRESENT_PARAMETERS& pp) {
    if (!hwnd || !pp.Windowed) return;
    MONITORINFO mi = {sizeof(mi)};
    const HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    const bool has_mon = GetMonitorInfoW(mon, &mi) != FALSE;

    if (g_config.window_mode == WindowMode::Borderless && has_mon) {
        SetClassLongPtrW(hwnd, GCLP_HBRBACKGROUND, reinterpret_cast<LONG_PTR>(GetStockObject(BLACK_BRUSH)));
        LONG style = GetWindowLongW(hwnd, GWL_STYLE);
        style = (style & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU)) | WS_POPUP;
        SetWindowLongW(hwnd, GWL_STYLE, style);
        LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
        ex &= ~(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE);
        SetWindowLongW(hwnd, GWL_EXSTYLE, ex);
        const int mon_w = mi.rcMonitor.right - mi.rcMonitor.left;
        const int mon_h = mi.rcMonitor.bottom - mi.rcMonitor.top;
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mon_w, mon_h,
                     SWP_FRAMECHANGED | SWP_NOACTIVATE);
        return;
    }

    if (pp.BackBufferWidth == 0 || pp.BackBufferHeight == 0) return;
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (g_config.window_mode == WindowMode::Windowed && (style & WS_CAPTION) == 0) {
        style = (style & ~WS_POPUP) | WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        SetWindowLongW(hwnd, GWL_STYLE, style);
    }
    const LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
    RECT wr = {0, 0, static_cast<LONG>(pp.BackBufferWidth), static_cast<LONG>(pp.BackBufferHeight)};
    AdjustWindowRectEx(&wr, static_cast<DWORD>(style), GetMenu(hwnd) != nullptr, static_cast<DWORD>(ex));
    const int win_w = wr.right - wr.left;
    const int win_h = wr.bottom - wr.top;

    RECT cur = {};
    GetWindowRect(hwnd, &cur);
    int x = cur.left;
    int y = cur.top;
    if (has_mon) {
        const int work_w = mi.rcWork.right - mi.rcWork.left;
        const int work_h = mi.rcWork.bottom - mi.rcWork.top;
        if (x + win_w > mi.rcWork.right || x < mi.rcWork.left) x = mi.rcWork.left + (std::max)(0, (work_w - win_w) / 2);
        if (y + win_h > mi.rcWork.bottom || y < mi.rcWork.top) y = mi.rcWork.top + (std::max)(0, (work_h - win_h) / 2);
    }
    SetWindowPos(hwnd, nullptr, x, y, win_w, win_h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void paint_black_bars(HWND hwnd, int win_w, int win_h, const RECT& r) {
    HDC hdc = GetDC(hwnd);
    if (!hdc) return;
    const auto black = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    if (r.left > 0) {
        RECT bar = {0, 0, r.left, win_h};
        FillRect(hdc, &bar, black);
    }
    if (r.right < win_w) {
        RECT bar = {r.right, 0, win_w, win_h};
        FillRect(hdc, &bar, black);
    }
    if (r.top > 0) {
        RECT bar = {r.left, 0, r.right, r.top};
        FillRect(hdc, &bar, black);
    }
    if (r.bottom < win_h) {
        RECT bar = {r.left, r.bottom, r.right, win_h};
        FillRect(hdc, &bar, black);
    }
    ReleaseDC(hwnd, hdc);
}

bool present_via_copy_swapchain(IDirect3DDevice9* device, const RECT& dest_rect) {
    if (!g_aux_swap || g_aux_owner != device || g_aux_w != g_src_w || g_aux_h != g_src_h) {
        release_aux_swap();
        D3DPRESENT_PARAMETERS copy_pp = {};
        copy_pp.BackBufferWidth = g_src_w;
        copy_pp.BackBufferHeight = g_src_h;
        copy_pp.BackBufferFormat = g_bb_format;
        copy_pp.BackBufferCount = 1;
        copy_pp.MultiSampleType = D3DMULTISAMPLE_NONE;
        copy_pp.SwapEffect = D3DSWAPEFFECT_COPY;
        copy_pp.hDeviceWindow = g_device_hwnd;
        copy_pp.Windowed = TRUE;
        copy_pp.PresentationInterval = g_present_interval;
        if (FAILED(device->CreateAdditionalSwapChain(&copy_pp, &g_aux_swap))) {
            return false;
        }
        g_aux_owner = device;
        g_aux_w = g_src_w;
        g_aux_h = g_src_h;
    }
    IDirect3DSurface9* src = nullptr;
    IDirect3DSurface9* dst = nullptr;
    bool ok = false;
    if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &src)) &&
        SUCCEEDED(g_aux_swap->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &dst)) &&
        SUCCEEDED(device->StretchRect(src, nullptr, dst, nullptr, D3DTEXF_NONE))) {
        ok = SUCCEEDED(g_aux_swap->Present(nullptr, &dest_rect, nullptr, nullptr, 0));
    }
    if (dst) dst->Release();
    if (src) src->Release();
    return ok;
}

bool ensure_msaa_staging(IDirect3DDevice9* device, UINT w, UINT h, D3DFORMAT fmt) {
    if (g_msaa_owner == device && g_msaa_resolved && g_msaa_sys && g_msaa_tex &&
        g_msaa_w == w && g_msaa_h == h && g_msaa_fmt == fmt) {
        return true;
    }
    release_msaa_staging();
    if (FAILED(device->CreateRenderTarget(w, h, fmt, D3DMULTISAMPLE_NONE, 0, FALSE, &g_msaa_resolved, nullptr)) ||
        FAILED(device->CreateOffscreenPlainSurface(w, h, fmt, D3DPOOL_SYSTEMMEM, &g_msaa_sys, nullptr)) ||
        FAILED(device->CreateTexture(w, h, 1, 0, fmt, D3DPOOL_DEFAULT, &g_msaa_tex, nullptr))) {
        release_msaa_staging();
        return false;
    }
    g_msaa_owner = device;
    g_msaa_w = w;
    g_msaa_h = h;
    g_msaa_fmt = fmt;
    return true;
}

}  // namespace

void on_create8() {
    std::call_once(g_once, [] {
        const std::wstring dir = exe_dir();
        const ConfigResult cfg = parse_config(read_ini_section(dir + L"\\pxhd.ini", L"pxhd"));
        g_config = cfg.config;
        const Config& c = g_config;
        log_open(dir + L"\\pxhd.log", c.log_level);
        PXHD_INFO("PickUp Express HD %s (d3d8.dll)", PXHD_VERSION);
        PXHD_INFO("pasta do jogo: %s", to_utf8(dir).c_str());
        for (const std::string& w : cfg.warnings) PXHD_ERROR("pxhd.ini: %s", w.c_str());
        PXHD_INFO("config: window_mode=%s msaa=%d anisotropy=%u vsync=%d fps_limit=%d screenshot_key=0x%02X autoshot=%u item(ns) log_level=%d widescreen=%s hud=%s safe_mode=%d",
                  window_mode_name(c.window_mode), c.msaa, c.anisotropy, c.vsync ? 1 : 0, c.fps_limit,
                  c.screenshot_vk, static_cast<unsigned>(c.autoshot_seconds.size()), static_cast<int>(c.log_level),
                  c.widescreen ? "hor_plus" : "off", c.hud_scale ? "scale" : "off", c.safe_mode ? 1 : 0);
        if (c.safe_mode) {
            PXHD_INFO("safe_mode=1: recursos do mod desligados, só a conversão D3D8->D3D9");
        } else {
            g_capture.configure(c.screenshot_vk, c.autoshot_seconds, dir + L"\\screenshots");
            g_pacer = FramePacer(c.fps_limit);
            install_engine_hooks(c);
            PostFxSettings fx;
            fx.enabled = c.effects;
            fx.toggle_vk = c.effects_vk;
            fx.sharpen = c.sharpen / 100.0f;
            fx.bloom = c.bloom / 100.0f;
            fx.vibrance = c.vibrance / 100.0f;
            fx.contrast = c.contrast / 100.0f;
            g_postfx.configure(fx);
            if (c.fps_limit > 0 && timeBeginPeriod(1) == TIMERR_NOERROR) {
                g_timer_period.active = true;
            }
        }
        if (!LoadLibraryW(L"d3dx9_43.dll")) {
            D3DXAssembleShader = reinterpret_cast<PFN_D3DXAssembleShader>(&d3dx_stub7);
            D3DXDisassembleShader = reinterpret_cast<PFN_D3DXDisassembleShader>(&d3dx_stub4);
            D3DXLoadSurfaceFromSurface = reinterpret_cast<PFN_D3DXLoadSurfaceFromSurface>(&d3dx_stub8);
            PXHD_ERROR("d3dx9_43.dll não encontrado: shaders programáveis e CopyRects ficam desativados");
        }
    });
}

void before_create_device(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, DWORD behavior, D3DPRESENT_PARAMETERS& pp) {
    g_d3d9 = d3d;
    g_adapter = adapter;
    g_devtype = type;
    apply_video_params(d3d, adapter, type, pp);
    PXHD_INFO("CreateDevice no adaptador %u, flags=0x%X", adapter, behavior);
    log_params("CreateDevice", pp);
}

void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp) {
    release_aux_swap();
    release_msaa_staging();
    g_logged_msaa_lock = false;
    g_msaa_rs = TRUE;
    g_last_win_w = 0;
    g_last_win_h = 0;
    g_last_dest = {};
    PXHD_INFO("device criado (%ux%u, msaa=%d)", pp.BackBufferWidth, pp.BackBufferHeight, static_cast<int>(pp.MultiSampleType));
    g_capture.on_device_created();
    if (g_config.safe_mode || !device) return;
    engine_set_screen(pp.BackBufferWidth, pp.BackBufferHeight);

    D3DCAPS9 caps = {};
    if (SUCCEEDED(device->GetDeviceCaps(&caps)) && (caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC)) {
        g_max_aniso = clamp_anisotropy(g_config.anisotropy, caps.MaxAnisotropy);
    } else {
        g_max_aniso = g_config.anisotropy == 0 ? 0u : 1u;
    }

    D3DDEVICE_CREATION_PARAMETERS cp = {};
    if (SUCCEEDED(device->GetCreationParameters(&cp))) {
        g_adapter = cp.AdapterOrdinal;
        g_devtype = cp.DeviceType;
    }
    HWND hwnd = pp.hDeviceWindow ? pp.hDeviceWindow : cp.hFocusWindow;
    g_device_hwnd = hwnd;
    g_windowed = pp.Windowed != FALSE;
    g_msaa_type = pp.MultiSampleType;
    g_src_w = pp.BackBufferWidth;
    g_src_h = pp.BackBufferHeight;
    g_bb_format = resolve_bb_format(g_d3d9, g_adapter, pp.BackBufferFormat);
    g_swap_effect = pp.SwapEffect;
    g_present_interval = pp.PresentationInterval;
    g_borderless_active = (g_config.window_mode == WindowMode::Borderless) && pp.Windowed && hwnd != nullptr;
    g_borderless_verified = false;
    if (g_msaa_type != D3DMULTISAMPLE_NONE) {
        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
    }
    setup_window(hwnd, pp);
}

void before_reset(D3DPRESENT_PARAMETERS& pp) {
    g_postfx.release();
    release_aux_swap();
    release_msaa_staging();
    g_last_win_w = 0;
    g_last_win_h = 0;
    g_last_dest = {};
    apply_video_params(g_d3d9, g_adapter, g_devtype, pp);
    g_windowed = pp.Windowed != FALSE;
    g_msaa_type = pp.MultiSampleType;
    g_src_w = pp.BackBufferWidth;
    g_src_h = pp.BackBufferHeight;
    g_bb_format = resolve_bb_format(g_d3d9, g_adapter, pp.BackBufferFormat);
    g_swap_effect = pp.SwapEffect;
    g_present_interval = pp.PresentationInterval;
    g_borderless_active = (g_config.window_mode == WindowMode::Borderless) && pp.Windowed && g_device_hwnd != nullptr;
    g_borderless_verified = false;
    log_params("Reset", pp);
}

// O jogo limpa a tela de verde puro (0x00FF00) e, na tela de carregamento da corrida, só desenha a barra e a
// prévia do cenário por cima: o fundo fica verde (também no jogo original). Aqui o fundo vira preto.
D3DCOLOR clear_color(D3DCOLOR color) {
    if (g_config.safe_mode || (color & 0x00FFFFFF) != 0x0000FF00) return color;
    return color & 0xFF000000;
}

// Depois do Present: devolve ao backbuffer o quadro sem os efeitos, para o jogo continuar de onde desenhou.
void after_present(IDirect3DDevice9* device) {
    if (!g_config.safe_mode) g_postfx.restore(device);
}

bool on_present(IDirect3DDevice9* device, const RECT*& dest) {
    if (!g_config.safe_mode && g_msaa_type != D3DMULTISAMPLE_NONE && device && g_msaa_rs != TRUE) {
        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);  // o quadro seguinte começa como o jogo espera
        g_msaa_rs = TRUE;
    }
    if (!g_config.safe_mode) g_postfx.apply(device);
    g_capture.on_present(device);
    if (g_config.safe_mode) return false;

    const double t0 = now_ms();
    const double wait = g_pacer.wait_ms(t0);
    if (wait > 0.0) {
        const double target = t0 + wait;
        if (wait > 2.0) {
            Sleep(static_cast<DWORD>(wait - 1.5));
        }
        while (now_ms() < target) {
            YieldProcessor();
        }
    }

    if (g_borderless_active && device && g_device_hwnd && g_src_w > 0 && g_src_h > 0) {
        if (!g_borderless_verified && !IsIconic(g_device_hwnd)) {
            g_borderless_verified = true;
            MONITORINFO mi = {sizeof(mi)};
            RECT cur_client = {};
            if (GetMonitorInfoW(MonitorFromWindow(g_device_hwnd, MONITOR_DEFAULTTONEAREST), &mi) &&
                GetClientRect(g_device_hwnd, &cur_client)) {
                const int mon_w = mi.rcMonitor.right - mi.rcMonitor.left;
                const int mon_h = mi.rcMonitor.bottom - mi.rcMonitor.top;
                if (cur_client.right != mon_w || cur_client.bottom != mon_h) {
                    D3DPRESENT_PARAMETERS tmp = {};
                    tmp.Windowed = TRUE;
                    setup_window(g_device_hwnd, tmp);
                }
            }
        }
        RECT client = {};
        if (GetClientRect(g_device_hwnd, &client) && client.right > 0 && client.bottom > 0) {
            const RECT fitted = fit_rect(static_cast<int>(g_src_w), static_cast<int>(g_src_h), client.right, client.bottom);
            const bool full = (fitted.left == 0 && fitted.top == 0 && fitted.right == client.right && fitted.bottom == client.bottom);
            if (!full) {
                if (client.right != g_last_win_w || client.bottom != g_last_win_h ||
                    fitted.left != g_last_dest.left || fitted.top != g_last_dest.top ||
                    fitted.right != g_last_dest.right || fitted.bottom != g_last_dest.bottom) {
                    paint_black_bars(g_device_hwnd, client.right, client.bottom, fitted);
                    g_last_win_w = client.right;
                    g_last_win_h = client.bottom;
                    g_last_dest = fitted;
                }
                g_dest_rect = fitted;
                if (g_swap_effect == D3DSWAPEFFECT_COPY) {
                    dest = &g_dest_rect;
                    return false;
                }
                if (present_via_copy_swapchain(device, g_dest_rect)) {
                    return true;
                }
            }
        }
    }
    return false;
}

DWORD min_filter(DWORD value) {
    if (g_config.safe_mode) return value;
    return min_filter_override(value, g_max_aniso);
}

DWORD max_anisotropy(DWORD value) {
    if (g_config.safe_mode || g_config.anisotropy <= 1) return value;
    return g_max_aniso > 0 ? g_max_aniso : 1;
}

DWORD render_state(D3DRENDERSTATETYPE state, DWORD value) {
    if (!g_config.safe_mode && g_msaa_type != D3DMULTISAMPLE_NONE && state == D3DRS_MULTISAMPLEANTIALIAS) {
        g_msaa_rs = TRUE;
        return TRUE;
    }
    return value;
}

// MSAA só no 3D. Nas imagens 2D (menu, HUD, textos), as emendas entre os pedaços de 256 px de uma imagem grande
// ficam com amostras parciais, e a textura lida no centro do pixel cai fora do pedaço: com endereçamento WRAP, vem
// a cor do lado oposto e aparece uma linha fina (no menu, nas colunas 256 e 512). Sem MSAA no 2D não há emenda.
void before_draw(IDirect3DDevice9* device) {
    if (g_config.safe_mode || g_msaa_type == D3DMULTISAMPLE_NONE || !device) return;
    const DWORD want = engine_drawing_2d() ? FALSE : TRUE;
    if (want != g_msaa_rs) {
        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, want);
        g_msaa_rs = want;
    }
}

D3DFORMAT depth_format(D3DFORMAT requested) {
    if (g_config.safe_mode) return requested;
    D3DFORMAT out = requested;
    switch (requested) {
    case D3DFMT_D16:
    case D3DFMT_D16_LOCKABLE:
    case D3DFMT_D24X8:
        out = D3DFMT_D24X8;
        break;
    case D3DFMT_D15S1:
    case D3DFMT_D24X4S4:
        out = D3DFMT_D24S8;
        break;
    default:
        break;
    }
    static D3DFORMAT last_in = D3DFMT_UNKNOWN;
    if (requested != last_in) {
        last_in = requested;
        PXHD_INFO("Z-buffer: formato pedido %d, usado %d", static_cast<int>(requested), static_cast<int>(out));
    }
    return out;
}

D3DMULTISAMPLE_TYPE depth_stencil_msaa(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE requested) {
    (void)format;
    if (g_config.safe_mode || requested != D3DMULTISAMPLE_NONE || g_msaa_type == D3DMULTISAMPLE_NONE) {
        return requested;
    }
    // Em windowed/borderless o gtDirect3D8 cria o Z-buffer com o tamanho do desktop (>= backbuffer).
    if (width >= g_src_w && height >= g_src_h) {
        return g_msaa_type;
    }
    return requested;
}

HRESULT lock_msaa_surface(IDirect3DDevice9* device, IDirect3DSurface9* surface, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) {
    if (!device || !surface || !locked) return D3DERR_INVALIDCALL;
    D3DSURFACE_DESC desc = {};
    if (FAILED(surface->GetDesc(&desc)) || desc.MultiSampleType == D3DMULTISAMPLE_NONE) {
        return D3DERR_INVALIDCALL;
    }
    if (!ensure_msaa_staging(device, desc.Width, desc.Height, desc.Format)) {
        return D3DERR_INVALIDCALL;
    }
    if (FAILED(device->StretchRect(surface, nullptr, g_msaa_resolved, nullptr, D3DTEXF_NONE)) ||
        FAILED(device->GetRenderTargetData(g_msaa_resolved, g_msaa_sys))) {
        return D3DERR_INVALIDCALL;
    }
    const DWORD sys_flags = flags & D3DLOCK_READONLY;
    const HRESULT hr = g_msaa_sys->LockRect(locked, rect, sys_flags);
    if (SUCCEEDED(hr)) {
        g_locked_surface = surface;
        g_locked_readonly = (flags & D3DLOCK_READONLY) != 0;
        if (!g_logged_msaa_lock) {
            g_logged_msaa_lock = true;
            PXHD_DEBUG("LockRect em surface MSAA emulado (%ux%u, formato=%d)", desc.Width, desc.Height, static_cast<int>(desc.Format));
        }
    }
    return hr;
}

bool unlock_msaa_surface(IDirect3DDevice9* device, IDirect3DSurface9* surface) {
    if (!surface || surface != g_locked_surface) return false;
    g_locked_surface = nullptr;
    const bool readonly = g_locked_readonly;
    g_locked_readonly = false;
    if (!g_msaa_sys || !device) return true;
    g_msaa_sys->UnlockRect();
    if (readonly || !g_msaa_tex) return true;

    IDirect3DSurface9* tex_surf = nullptr;
    if (SUCCEEDED(g_msaa_tex->GetSurfaceLevel(0, &tex_surf))) {
        if (SUCCEEDED(device->UpdateSurface(g_msaa_sys, nullptr, tex_surf, nullptr))) {
            IDirect3DStateBlock9* sb = nullptr;
            IDirect3DSurface9* old_rt = nullptr;
            IDirect3DSurface9* old_ds = nullptr;
            D3DVIEWPORT9 old_vp = {};
            const bool has_vp = SUCCEEDED(device->GetViewport(&old_vp));
            device->GetRenderTarget(0, &old_rt);
            device->GetDepthStencilSurface(&old_ds);
            device->CreateStateBlock(D3DSBT_ALL, &sb);

            if (old_rt != surface) device->SetRenderTarget(0, surface);
            if (old_ds != nullptr) device->SetDepthStencilSurface(nullptr);
            D3DVIEWPORT9 vp = {0, 0, g_msaa_w, g_msaa_h, 0.0f, 1.0f};
            device->SetViewport(&vp);

            device->SetVertexShader(nullptr);
            device->SetPixelShader(nullptr);
            device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
            device->SetTexture(0, g_msaa_tex);
            device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            device->SetRenderState(D3DRS_ZENABLE, FALSE);
            device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            device->SetRenderState(D3DRS_LIGHTING, FALSE);
            device->SetRenderState(D3DRS_FOGENABLE, FALSE);
            device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
            device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
            device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);

            const float l = -0.5f;
            const float t = -0.5f;
            const float r = static_cast<float>(g_msaa_w) - 0.5f;
            const float b = static_cast<float>(g_msaa_h) - 0.5f;
            struct QuadV {
                float x, y, z, rhw, u, v;
            };
            const QuadV q[4] = {
                {l, t, 0.0f, 1.0f, 0.0f, 0.0f},
                {r, t, 0.0f, 1.0f, 1.0f, 0.0f},
                {l, b, 0.0f, 1.0f, 0.0f, 1.0f},
                {r, b, 0.0f, 1.0f, 1.0f, 1.0f},
            };
            const bool started_scene = SUCCEEDED(device->BeginScene());
            device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(QuadV));
            if (started_scene) device->EndScene();

            if (sb) {
                sb->Apply();
                sb->Release();
            }
            if (old_rt != surface) device->SetRenderTarget(0, old_rt);
            if (old_ds != nullptr) device->SetDepthStencilSurface(old_ds);
            if (has_vp) device->SetViewport(&old_vp);
            if (old_rt) old_rt->Release();
            if (old_ds) old_ds->Release();
        }
        tex_surf->Release();
    }
    return true;
}

DWORD device_extra_refs(IDirect3DDevice9* device) {
    DWORD refs = 0;
    if (g_aux_swap && g_aux_owner == device) ++refs;
    refs += g_postfx.extra_refs(device);
    if (g_msaa_owner == device) {
        if (g_msaa_resolved) ++refs;
        if (g_msaa_sys) ++refs;
        if (g_msaa_tex) ++refs;
    }
    return refs;
}

void on_device_releasing(IDirect3DDevice9* device) {
    if (g_postfx.owner() == device) g_postfx.release();
    if (g_aux_owner == device) release_aux_swap();
    if (g_msaa_owner == device) release_msaa_staging();
}

}  // namespace pxhd
