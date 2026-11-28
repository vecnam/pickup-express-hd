#include <windows.h>
#include <d3d9.h>

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "d3dx9.hpp"
#include "pxhd.hpp"
#include "test.hpp"
#include "test_util.hpp"

// No d3d8.dll esses ponteiros são definidos pelo d3d8to9.cpp; o smoke test não usa o d3d8to9.
PFN_D3DXAssembleShader D3DXAssembleShader = nullptr;
PFN_D3DXDisassembleShader D3DXDisassembleShader = nullptr;
PFN_D3DXLoadSurfaceFromSurface D3DXLoadSurfaceFromSurface = nullptr;

namespace {

std::wstring exe_dir() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring s(path, n);
    return s.substr(0, s.find_last_of(L"\\/"));
}

std::string read_all(const std::wstring& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

}  // namespace

// Cria um device D3D9 de verdade, passa pelos ganchos e confere log e autoshot.
TEST(smoke_device_autoshot_and_log) {
    const std::wstring dir = exe_dir();
    const std::wstring shot = dir + L"\\screenshots\\autoshot_1s.png";
    DeleteFileW(shot.c_str());
    {
        std::ofstream ini(dir + L"\\pxhd.ini", std::ios::binary);
        // effects=0: o teste confere a cor exata de pixels no screenshot
        ini << "[pxhd]\r\nmsaa=4\r\nfps_limit=30\r\nautoshot=1\r\nlog_level=debug\r\neffects=0\r\n";
    }
    pxhd::on_create8();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"pxhd_smoke";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowW(L"pxhd_smoke", L"pxhd smoke", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr,
                              wc.hInstance, nullptr);
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    CHECK(hwnd != nullptr);
    CHECK(d3d != nullptr);
    if (!hwnd || !d3d) return;

    D3DPRESENT_PARAMETERS pp = {};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth = 320;
    pp.BackBufferHeight = 240;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.hDeviceWindow = hwnd;
    pxhd::before_create_device(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DCREATE_SOFTWARE_VERTEXPROCESSING, pp);
    IDirect3DDevice9* dev = nullptr;
    const HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
    CHECK(SUCCEEDED(hr));
    int presents = 0;
    if (SUCCEEDED(hr)) {
        pxhd::on_device_created(dev, pp);
        // Z-buffer avulso (gtDirect3D8 usa o tamanho do modo do monitor, maior que o backbuffer em windowed/borderless).
        const D3DMULTISAMPLE_TYPE ds_ms = pxhd::depth_stencil_msaa(640, 480, D3DFMT_D16, D3DMULTISAMPLE_NONE);
        // Com MSAA divergente o D3D9 descarta os DrawPrimitive em alguns drivers; aqui o tipo precisa ser o do device.
        CHECK(ds_ms == pp.MultiSampleType);
        IDirect3DSurface9* zs = nullptr;
        CHECK(SUCCEEDED(dev->CreateDepthStencilSurface(640, 480, D3DFMT_D16, ds_ms, 0, TRUE, &zs, nullptr)));
        if (zs) {
            CHECK(SUCCEEDED(dev->SetDepthStencilSurface(zs)));
        }
        dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 128, 255), 1.0f, 0);
        IDirect3DSurface9* back = nullptr;
        if (pp.MultiSampleType != D3DMULTISAMPLE_NONE && SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && back) {
            D3DLOCKED_RECT lr = {};
            CHECK(SUCCEEDED(pxhd::lock_msaa_surface(dev, back, &lr, nullptr, 0)));
            CHECK(pxhd::unlock_msaa_surface(dev, back));
            back->Release();
        }
        // Reproduz o caminho do gtDirect3D8.dll: VB dinâmico (0x144) + Texture + DrawPrimitive após LockRect.
        struct V0144 {
            float x, y, z, rhw;
            D3DCOLOR diffuse;
            float u, v;
        };
        IDirect3DVertexBuffer9* vb = nullptr;
        IDirect3DTexture9* tex = nullptr;
        CHECK(SUCCEEDED(dev->CreateVertexBuffer(6 * sizeof(V0144), D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC,
                                                D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DPOOL_DEFAULT, &vb, nullptr)));
        CHECK(SUCCEEDED(dev->CreateTexture(8, 8, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr)));
        if (tex) {
            D3DLOCKED_RECT tlr = {};
            if (SUCCEEDED(tex->LockRect(0, &tlr, nullptr, 0))) {
                for (int row = 0; row < 8; ++row) {
                    auto* dst = reinterpret_cast<DWORD*>(static_cast<BYTE*>(tlr.pBits) + row * tlr.Pitch);
                    for (int col = 0; col < 8; ++col) dst[col] = 0xFFFFFFFFu;
                }
                tex->UnlockRect(0);
            }
        }
        auto draw_test_quad = [&]() {
            if (!vb || !tex) return;
            void* vp = nullptr;
            if (SUCCEEDED(vb->Lock(0, 6 * sizeof(V0144), &vp, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK))) {
                const V0144 q[6] = {
                    {10.0f, 10.0f, 0.5f, 1.0f, D3DCOLOR_ARGB(255, 255, 255, 0), 0.0f, 0.0f},
                    {70.0f, 10.0f, 0.5f, 1.0f, D3DCOLOR_ARGB(255, 255, 255, 0), 1.0f, 0.0f},
                    {10.0f, 70.0f, 0.5f, 1.0f, D3DCOLOR_ARGB(255, 255, 255, 0), 0.0f, 1.0f},
                    {70.0f, 10.0f, 0.5f, 1.0f, D3DCOLOR_ARGB(255, 255, 255, 0), 1.0f, 0.0f},
                    {70.0f, 70.0f, 0.5f, 1.0f, D3DCOLOR_ARGB(255, 255, 255, 0), 1.0f, 1.0f},
                    {10.0f, 70.0f, 0.5f, 1.0f, D3DCOLOR_ARGB(255, 255, 255, 0), 0.0f, 1.0f},
                };
                memcpy(vp, q, sizeof(q));
                vb->Unlock();
            }
            dev->SetRenderState(D3DRS_ZENABLE, TRUE);
            dev->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
            dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            dev->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, pxhd::render_state(D3DRS_MULTISAMPLEANTIALIAS, FALSE));
            dev->SetTexture(0, tex);
            dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            dev->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            dev->SetStreamSource(0, vb, 0, sizeof(V0144));
            dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
            CHECK(SUCCEEDED(dev->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 2)));
        };
        const ULONGLONG start = GetTickCount64();
        while (GetTickCount64() - start < 1600) {
            dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 128, 255), 1.0f, 0);
            if (SUCCEEDED(dev->BeginScene())) {
                draw_test_quad();
                dev->EndScene();
            }
            const RECT* dest = nullptr;
            if (!pxhd::on_present(dev, dest)) {
                dev->Present(nullptr, dest, nullptr, nullptr);
            }
            ++presents;
        }
        if (tex) tex->Release();
        if (vb) vb->Release();
        if (zs) {
            dev->SetDepthStencilSurface(nullptr);
            zs->Release();
        }
        pxhd::on_device_releasing(dev);
        CHECK(presents <= 52);
        dev->Release();
    }
    d3d->Release();
    DestroyWindow(hwnd);

    std::vector<uint8_t> px;
    UINT w = 0, h = 0;
    CHECK(read_png_bgra(shot, px, w, h));
    CHECK(w == 320 && h == 240);
    if (px.size() == static_cast<size_t>(w) * h * 4 && w && h) {
        const size_t center = (static_cast<size_t>(h / 2) * w + w / 2) * 4;
        CHECK(px[center + 0] == 255 && px[center + 1] == 128 && px[center + 2] == 0);  // B, G, R
        const size_t quad = (40u * w + 40u) * 4;
        CHECK(px[quad + 0] == 0 && px[quad + 1] == 255 && px[quad + 2] == 255);  // quad amarelo do DrawPrimitive
    }
    const std::string log = read_all(dir + L"\\pxhd.log");
    const std::string expected_msaa = "msaa=" + std::to_string(static_cast<int>(pp.MultiSampleType));
    CHECK(log.find("CreateDevice:") != std::string::npos);
    CHECK(log.find(expected_msaa) != std::string::npos);
    CHECK(log.find("device criado") != std::string::npos);
    CHECK(log.find("autoshot_1s.png") != std::string::npos);
}
