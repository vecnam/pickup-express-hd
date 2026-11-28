#include "engine_hooks.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "hud_math.hpp"
#include "log.hpp"

// --- pilha de chamadas Blit*/Fill marcadas (usada pelos stubs em assembly) ------------------------------------
namespace {

struct BlitFrame {
    void* ret;      // endereço de retorno de quem chamou o Blit
    bool hud;       // os desenhos desta chamada são HUD (ampliar)?
    bool anchored;  // âncora já decidida (no primeiro triângulo)
    float ax, ay;
};

constexpr int kMaxDepth = 256;
BlitFrame g_frames[kMaxDepth];
int g_depth = 0;

bool g_hud_on = false;
bool g_blit_depth_on = false;  // entre EnableBlitDepth e DisableBlitDepth: sprite no mundo 3D, não é HUD
int g_suppress = 0;            // dentro de GtFont::PrintDepth (nomes sobre os carros)
int g_text = 0;                // dentro de GtFont::Print/Printf: âncora única para o texto inteiro
float g_text_ax = 0.0f, g_text_ay = 0.0f;
uintptr_t g_exe_lo = 0, g_exe_hi = 0;

bool in_exe(void* p) {
    const uintptr_t a = reinterpret_cast<uintptr_t>(p);
    return a >= g_exe_lo && a < g_exe_hi;
}

}  // namespace

extern "C" void __cdecl pxhd_blit_enter(void* ret) {
    const bool outer = g_depth > 0 && g_depth <= kMaxDepth && g_frames[g_depth - 1].hud;
    const bool hud = g_hud_on && !g_blit_depth_on && g_suppress == 0 && (outer || g_text > 0 || in_exe(ret));
    if (g_depth < kMaxDepth) g_frames[g_depth] = {ret, hud, false, 0.0f, 0.0f};
    ++g_depth;
}

extern "C" void* __cdecl pxhd_blit_leave() {
    --g_depth;
    return g_depth < kMaxDepth ? g_frames[g_depth].ret : nullptr;
}

// Entradas da vtable do GtDevice envolvidas: 0x5C..0xA0 (Blit, BlitRotate, BlitStretch, BlitStretchRotate, Fill).
constexpr int kFirstSlot = 0x5C / 4;
constexpr int kLastSlot = 0xA0 / 4;
extern "C" void* g_pxhd_blit_orig[kLastSlot + 1] = {};

// Stub genérico: guarda o retorno, chama o original (que limpa os próprios argumentos: thiscall) e volta.
// ecx (this) é preservado em volta da chamada de pxhd_blit_enter.
#define PXHD_BLIT_STUB(N)                                              \
    extern "C" __declspec(naked) void pxhd_blit_stub_##N() {           \
        __asm pop eax                                                  \
        __asm push ecx                                                 \
        __asm push eax                                                 \
        __asm call pxhd_blit_enter                                     \
        __asm add esp, 4                                               \
        __asm pop ecx                                                  \
        __asm call dword ptr [g_pxhd_blit_orig + N * 4]                \
        __asm call pxhd_blit_leave                                     \
        __asm jmp eax                                                  \
    }

PXHD_BLIT_STUB(23)
PXHD_BLIT_STUB(24)
PXHD_BLIT_STUB(25)
PXHD_BLIT_STUB(26)
PXHD_BLIT_STUB(27)
PXHD_BLIT_STUB(28)
PXHD_BLIT_STUB(29)
PXHD_BLIT_STUB(30)
PXHD_BLIT_STUB(31)
PXHD_BLIT_STUB(32)
PXHD_BLIT_STUB(33)
PXHD_BLIT_STUB(34)
PXHD_BLIT_STUB(35)
PXHD_BLIT_STUB(36)
PXHD_BLIT_STUB(37)
PXHD_BLIT_STUB(38)
PXHD_BLIT_STUB(39)
PXHD_BLIT_STUB(40)

namespace pxhd {
namespace {

void* const kStubs[kLastSlot - kFirstSlot + 1] = {
    reinterpret_cast<void*>(&pxhd_blit_stub_23), reinterpret_cast<void*>(&pxhd_blit_stub_24),
    reinterpret_cast<void*>(&pxhd_blit_stub_25), reinterpret_cast<void*>(&pxhd_blit_stub_26),
    reinterpret_cast<void*>(&pxhd_blit_stub_27), reinterpret_cast<void*>(&pxhd_blit_stub_28),
    reinterpret_cast<void*>(&pxhd_blit_stub_29), reinterpret_cast<void*>(&pxhd_blit_stub_30),
    reinterpret_cast<void*>(&pxhd_blit_stub_31), reinterpret_cast<void*>(&pxhd_blit_stub_32),
    reinterpret_cast<void*>(&pxhd_blit_stub_33), reinterpret_cast<void*>(&pxhd_blit_stub_34),
    reinterpret_cast<void*>(&pxhd_blit_stub_35), reinterpret_cast<void*>(&pxhd_blit_stub_36),
    reinterpret_cast<void*>(&pxhd_blit_stub_37), reinterpret_cast<void*>(&pxhd_blit_stub_38),
    reinterpret_cast<void*>(&pxhd_blit_stub_39), reinterpret_cast<void*>(&pxhd_blit_stub_40),
};

std::once_flag g_once;
Config g_cfg;
UINT g_screen_w = 0, g_screen_h = 0;
float g_scale = 1.0f;
unsigned g_logged_draws = 0;

// --- tabela de importação ----------------------------------------------------------------------------------

void* patch_import(HMODULE mod, const char* dll, const char* name, void* hook) {
    auto* base = reinterpret_cast<unsigned char*>(mod);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp(reinterpret_cast<char*>(base + imp->Name), dll) != 0) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + imp->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (names->u1.Ordinal & IMAGE_ORDINAL_FLAG32) continue;
            const char* n = reinterpret_cast<char*>(
                reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name);
            if (strcmp(n, name) != 0) continue;
            DWORD old;
            if (!VirtualProtect(&slots->u1.Function, 4, PAGE_READWRITE, &old)) return nullptr;
            void* prev = reinterpret_cast<void*>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<DWORD>(hook);
            VirtualProtect(&slots->u1.Function, 4, old, &old);
            return prev;
        }
    }
    return nullptr;
}

// --- câmera: Hor+ ------------------------------------------------------------------------------------------
// Campos do CcCamera (Cc.dll, levantados em 2026-11-27): FOV horizontal em graus em +0x930 (padrão 90),
// janela em +0x93C/+0x940/+0x944/+0x948 (x0, y0, x1, y1).
using SetFov_fn = void(__fastcall*)(void*, void*, float);
using SetWindow_fn = int(__fastcall*)(void*, void*, float, float, float, float);
using CameraCtor_fn = void*(__fastcall*)(void*, void*);
SetFov_fn g_SetFov = nullptr;
SetWindow_fn g_SetWindow = nullptr;
CameraCtor_fn g_CameraCtor = nullptr;
std::unordered_map<void*, float> g_requested_fov;
std::mutex g_cam_mutex;

float& cam_field(void* cam, int offset) { return *reinterpret_cast<float*>(static_cast<char*>(cam) + offset); }

void apply_hor_plus(void* cam, float requested) {
    const float w = cam_field(cam, 0x944) - cam_field(cam, 0x93C);
    const float h = cam_field(cam, 0x948) - cam_field(cam, 0x940);
    if (w <= 0.0f || h <= 0.0f) return;
    const float fov = hor_plus_fov(requested, w / h);
    cam_field(cam, 0x930) = fov;
    static float last_req = -1.0f, last_w = -1.0f, last_h = -1.0f;
    if (requested != last_req || w != last_w || h != last_h) {
        last_req = requested;
        last_w = w;
        last_h = h;
        PXHD_INFO("Hor+: janela da câmera %.0fx%.0f, FOV %.1f -> %.1f", w, h, requested, fov);
    }
}

void __fastcall hk_SetFov(void* cam, void*, float fov) {
    g_SetFov(cam, nullptr, fov);
    std::lock_guard<std::mutex> lock(g_cam_mutex);
    g_requested_fov[cam] = fov;
    apply_hor_plus(cam, fov);
}

int __fastcall hk_SetWindow(void* cam, void*, float x0, float y0, float x1, float y1) {
    const int r = g_SetWindow(cam, nullptr, x0, y0, x1, y1);
    std::lock_guard<std::mutex> lock(g_cam_mutex);
    auto it = g_requested_fov.find(cam);
    if (it == g_requested_fov.end()) it = g_requested_fov.emplace(cam, cam_field(cam, 0x930)).first;
    apply_hor_plus(cam, it->second);
    return r;
}

void* __fastcall hk_CameraCtor(void* cam, void*) {
    {
        std::lock_guard<std::mutex> lock(g_cam_mutex);
        g_requested_fov.erase(cam);  // memória reaproveitada de uma câmera antiga
    }
    return g_CameraCtor(cam, nullptr);
}

// --- HUD: vtable do GtDevice ---------------------------------------------------------------------------------
using EnableBlitDepth_fn = void(__fastcall*)(void*, void*, float, float);
using DisableBlitDepth_fn = void(__fastcall*)(void*, void*);
EnableBlitDepth_fn g_EnableBlitDepth = nullptr;
DisableBlitDepth_fn g_DisableBlitDepth = nullptr;

void __fastcall hk_EnableBlitDepth(void* dev, void*, float a, float b) {
    g_blit_depth_on = true;
    g_EnableBlitDepth(dev, nullptr, a, b);
}

void __fastcall hk_DisableBlitDepth(void* dev, void*) {
    g_blit_depth_on = false;
    g_DisableBlitDepth(dev, nullptr);
}

// Primitiva final de todo desenho 2D e 3D do motor: GtDevice vtable+0x50, DrawTriangle(GtVertex*, GtVertex*,
// GtVertex*). GtVertex tem 72 bytes, com x da tela em +0x8 e y em +0xC.
using DrawTriangle_fn = void(__fastcall*)(void*, void*, void*, void*, void*);
DrawTriangle_fn g_DrawTriangle = nullptr;
constexpr size_t kGtVertexSize = 0x48;

float& vx(unsigned char* v) { return *reinterpret_cast<float*>(v + 0x8); }
float& vy(unsigned char* v) { return *reinterpret_cast<float*>(v + 0xC); }

// Primitivas que o Pickup.exe manda direto ao GtDevice, sem Blit: as agulhas do velocímetro, do giro e da gasolina
// (0x437A7E..0x43829A no Pickup.exe) são um triângulo cada, entre BeginPrims (vtable+0x40) e EndPrims (+0x44).
// Cada bloco aberto pelo exe vira um quadro com âncora própria, decidida pela primeira primitiva.
// Só as primitivas chamadas pelo próprio exe são ampliadas: dentro de um bloco do exe, o motor também desenha
// (ex.: o efeito de distorção da tela, via CcClippingRect::ProcessPoly), e isso fica como está.
using BeginPrims_fn = int(__fastcall*)(void*, void*, void*, int, int);
using EndPrims_fn = int(__fastcall*)(void*, void*);
using DrawLine_fn = int(__fastcall*)(void*, void*, void*, void*);
BeginPrims_fn g_BeginPrims = nullptr;
EndPrims_fn g_EndPrims = nullptr;
DrawLine_fn g_DrawLine = nullptr;
BlitFrame g_direct = {};
bool g_direct_open = false;

int __fastcall hk_BeginPrims(void* dev, void*, void* states, int a, int b) {
    if (in_exe(_ReturnAddress())) {
        g_direct = {nullptr, g_hud_on && !g_blit_depth_on && g_suppress == 0, false, 0.0f, 0.0f};
        g_direct_open = true;
    }
    return g_BeginPrims(dev, nullptr, states, a, b);
}

int __fastcall hk_EndPrims(void* dev, void*) {
    if (in_exe(_ReturnAddress())) g_direct_open = false;
    return g_EndPrims(dev, nullptr);
}

// Quadro de HUD que vale para uma primitiva: o do Blit em curso, ou o bloco direto do exe. nullptr = não ampliar.
BlitFrame* hud_frame(void* caller) {
    if (!g_hud_on || g_scale <= 1.0f || !g_screen_w || !g_screen_h) return nullptr;
    if (g_depth > 0) return g_depth <= kMaxDepth && g_frames[g_depth - 1].hud ? &g_frames[g_depth - 1] : nullptr;
    if (g_direct_open && g_direct.hud && in_exe(caller)) return &g_direct;
    return nullptr;
}

// Amplia n vértices (cópias) a partir da âncora do quadro. Devolve false se o elemento não for HUD de canto.
bool scale_prim(BlitFrame& f, unsigned char (*v)[kGtVertexSize], int n) {
    const float W = static_cast<float>(g_screen_w), H = static_cast<float>(g_screen_h);
    if (!f.anchored) {
        f.anchored = true;
        if (g_text > 0) {
            f.ax = g_text_ax;
            f.ay = g_text_ay;
        } else {
            float x0 = vx(v[0]), x1 = x0, y0 = vy(v[0]), y1 = y0;
            for (int i = 0; i < n; ++i) {
                x0 = vx(v[i]) < x0 ? vx(v[i]) : x0;
                x1 = vx(v[i]) > x1 ? vx(v[i]) : x1;
                y0 = vy(v[i]) < y0 ? vy(v[i]) : y0;
                y1 = vy(v[i]) > y1 ? vy(v[i]) : y1;
            }
            if (x1 - x0 >= W * 0.95f && y1 - y0 >= H * 0.95f) {
                f.hud = false;  // cobre a tela inteira (fade, fundo): fica como está
                return false;
            }
            f.ax = hud_anchor((x0 + x1) * 0.5f, W);
            f.ay = hud_anchor((y0 + y1) * 0.5f, H);
        }
        // Elementos do meio da tela (pausa, menus, mensagens) são posicionados em proporção à tela e espaçados em
        // pixels fixos: ampliar desarruma o conjunto. Só o HUD encostado nas bordas é ampliado.
        if (f.ax == 0.5f || f.ay == 0.5f) {
            f.hud = false;
            return false;
        }
        if (g_logged_draws < 16) {
            ++g_logged_draws;
            PXHD_DEBUG("HUD: elemento em (%.0f, %.0f) ampliado %.2fx, âncora %.1f/%.1f%s", vx(v[0]), vy(v[0]), g_scale,
                       f.ax, f.ay, g_text > 0 ? " (texto)" : (&f == &g_direct ? " (primitiva do exe)" : ""));
        }
    }
    if (!f.hud) return false;
    for (int i = 0; i < n; ++i) {
        vx(v[i]) = hud_map(vx(v[i]), f.ax, W, g_scale);
        vy(v[i]) = hud_map(vy(v[i]), f.ay, H, g_scale);
    }
    return true;
}

void __fastcall hk_DrawTriangle(void* dev, void*, void* a, void* b, void* c) {
    BlitFrame* f = hud_frame(_ReturnAddress());
    if (!f) {
        g_DrawTriangle(dev, nullptr, a, b, c);
        return;
    }
    unsigned char v[3][kGtVertexSize];
    memcpy(v[0], a, kGtVertexSize);
    memcpy(v[1], b, kGtVertexSize);
    memcpy(v[2], c, kGtVertexSize);
    if (scale_prim(*f, v, 3))
        g_DrawTriangle(dev, nullptr, v[0], v[1], v[2]);
    else
        g_DrawTriangle(dev, nullptr, a, b, c);
}

int __fastcall hk_DrawLine(void* dev, void*, void* a, void* b) {
    BlitFrame* f = hud_frame(_ReturnAddress());
    if (!f) return g_DrawLine(dev, nullptr, a, b);
    unsigned char v[2][kGtVertexSize];
    memcpy(v[0], a, kGtVertexSize);
    memcpy(v[1], b, kGtVertexSize);
    if (scale_prim(*f, v, 2)) return g_DrawLine(dev, nullptr, v[0], v[1]);
    return g_DrawLine(dev, nullptr, a, b);
}

std::mutex g_vt_mutex;
std::vector<void**> g_patched_vtables;

void hook_device(void* device) {
    if (!device) return;
    void** vt = *static_cast<void***>(device);
    std::lock_guard<std::mutex> lock(g_vt_mutex);
    for (void** done : g_patched_vtables)
        if (done == vt) return;
    DWORD old;
    if (!VirtualProtect(vt, sizeof(void*) * (kLastSlot + 1), PAGE_READWRITE, &old)) {
        PXHD_ERROR("HUD: não deu para alterar a vtable do GtDevice (%lu)", GetLastError());
        return;
    }
    for (int i = kFirstSlot; i <= kLastSlot; ++i) {
        g_pxhd_blit_orig[i] = vt[i];
        vt[i] = kStubs[i - kFirstSlot];
    }
    g_DrawTriangle = reinterpret_cast<DrawTriangle_fn>(vt[0x50 / 4]);
    vt[0x50 / 4] = reinterpret_cast<void*>(&hk_DrawTriangle);
    g_BeginPrims = reinterpret_cast<BeginPrims_fn>(vt[0x40 / 4]);
    g_EndPrims = reinterpret_cast<EndPrims_fn>(vt[0x44 / 4]);
    g_DrawLine = reinterpret_cast<DrawLine_fn>(vt[0x4C / 4]);
    vt[0x40 / 4] = reinterpret_cast<void*>(&hk_BeginPrims);
    vt[0x44 / 4] = reinterpret_cast<void*>(&hk_EndPrims);
    vt[0x4C / 4] = reinterpret_cast<void*>(&hk_DrawLine);
    g_EnableBlitDepth = reinterpret_cast<EnableBlitDepth_fn>(vt[0x54 / 4]);
    g_DisableBlitDepth = reinterpret_cast<DisableBlitDepth_fn>(vt[0x58 / 4]);
    vt[0x54 / 4] = reinterpret_cast<void*>(&hk_EnableBlitDepth);
    vt[0x58 / 4] = reinterpret_cast<void*>(&hk_DisableBlitDepth);
    VirtualProtect(vt, sizeof(void*) * (kLastSlot + 1), old, &old);
    FlushInstructionCache(GetCurrentProcess(), vt, sizeof(void*) * (kLastSlot + 1));
    g_patched_vtables.push_back(vt);
    g_hud_on = g_cfg.hud_scale;
    PXHD_INFO("vtable do GtDevice %p: %d entradas Blit/Fill marcadas (HUD em escala: %s)", vt, kLastSlot - kFirstSlot + 1,
              g_cfg.hud_scale ? "sim" : "não");
}

// Pontos em que o Pickup.exe entrega um GtDevice*.
using SetDevice_fn = void(__fastcall*)(void*, void*, void*);
using FontCtor_fn = void*(__fastcall*)(void*, void*, void*, const char*);
SetDevice_fn g_SetDevice = nullptr;
FontCtor_fn g_FontCtor = nullptr;

void __fastcall hk_SetDevice(void* cam, void*, void* device) {
    hook_device(device);
    g_SetDevice(cam, nullptr, device);
}

void* __fastcall hk_FontCtor(void* font, void*, void* device, const char* name) {
    hook_device(device);
    return g_FontCtor(font, nullptr, device, name);
}

// --- HUD: textos ---------------------------------------------------------------------------------------------
using Print_fn = void(__fastcall*)(void*, void*, float, float, const char*);
using Printf_fn = void(__cdecl*)(void*, float, float, const char*, ...);
using PrintDepth_fn = void(__fastcall*)(void*, void*, float, float, float, float, const char*);
Print_fn g_Print = nullptr;
Printf_fn g_Printf = nullptr;
PrintDepth_fn g_PrintDepth = nullptr;

void begin_text(float x, float y) {
    if (g_text++ == 0 && g_screen_w && g_screen_h) {
        g_text_ax = hud_anchor(x, static_cast<float>(g_screen_w));
        g_text_ay = hud_anchor(y, static_cast<float>(g_screen_h));
    }
}

void __fastcall hk_Print(void* font, void*, float x, float y, const char* text) {
    begin_text(x, y);
    g_Print(font, nullptr, x, y, text);
    --g_text;
}

void __cdecl hk_Printf(void* font, float x, float y, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt ? fmt : "", ap);
    va_end(ap);
    begin_text(x, y);
    g_Printf(font, x, y, "%s", buf);
    --g_text;
}

void __fastcall hk_PrintDepth(void* font, void*, float x, float y, float a, float b, const char* text) {
    ++g_suppress;
    g_PrintDepth(font, nullptr, x, y, a, b, text);
    --g_suppress;
}

template <class T>
void hook(HMODULE exe, const char* name, T replacement, T& original, int& count) {
    if (void* prev = patch_import(exe, "Cc.dll", name, reinterpret_cast<void*>(replacement))) {
        original = reinterpret_cast<T>(prev);
        ++count;
    } else {
        PXHD_ERROR("gancho não instalado: %s", name);
    }
}

}  // namespace

void install_engine_hooks(const Config& config) {
    std::call_once(g_once, [&] {
        g_cfg = config;
        HMODULE exe = GetModuleHandleW(nullptr);
        auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(reinterpret_cast<unsigned char*>(exe) +
                                                         reinterpret_cast<IMAGE_DOS_HEADER*>(exe)->e_lfanew);
        g_exe_lo = reinterpret_cast<uintptr_t>(exe);
        g_exe_hi = g_exe_lo + nt->OptionalHeader.SizeOfImage;
        int n = 0;
        if (config.widescreen) {
            hook(exe, "?SetFov@CcCamera@@QAEXM@Z", &hk_SetFov, g_SetFov, n);
            hook(exe, "?SetWindow@CcCamera@@QAEHMMMM@Z", &hk_SetWindow, g_SetWindow, n);
            hook(exe, "??0CcCamera@@QAE@XZ", &hk_CameraCtor, g_CameraCtor, n);
        }
        // Os pontos que entregam o GtDevice são ligados sempre: a marcação dos Blit também serve para o MSAA
        // (engine_drawing_2d), mesmo com hud=off.
        hook(exe, "?SetDevice@CcCamera@@QAEXPAVGtDevice@@@Z", &hk_SetDevice, g_SetDevice, n);
        hook(exe, "??0GtFont@@QAE@PAVGtDevice@@PAD@Z", &hk_FontCtor, g_FontCtor, n);
        if (config.hud_scale) {
            hook(exe, "?Print@GtFont@@QAEXMMPAD@Z", &hk_Print, g_Print, n);
            hook(exe, "?Printf@GtFont@@QAAXMMPADZZ", &hk_Printf, g_Printf, n);
            hook(exe, "?PrintDepth@GtFont@@QAEXMMMMPAD@Z", &hk_PrintDepth, g_PrintDepth, n);
        }
        PXHD_INFO("ganchos no motor: %d instalados (widescreen=%s, hud=%s)", n,
                  config.widescreen ? "hor_plus" : "off", config.hud_scale ? "scale" : "off");
    });
}

bool engine_drawing_2d() { return g_depth > 0 || g_direct_open; }

void engine_set_screen(UINT width, UINT height) {
    g_screen_w = width;
    g_screen_h = height;
    g_scale = hud_scale_factor(static_cast<float>(width), static_cast<float>(height));
    PXHD_INFO("HUD: tela %ux%u, escala %.2f", width, height, g_scale);
}

}  // namespace pxhd
