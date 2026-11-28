#include "postfx.hpp"

#include <d3dcompiler.h>
#include <windows.h>

#include <cstring>

#include "log.hpp"

namespace pxhd {
namespace {

// Vértices em espaço de recorte; o meio pixel do D3D9 é corrigido no vertex shader (c0 = -1/w, 1/h).
const char kVS[] = R"(
float4 half_px : register(c0);
struct V { float4 p : POSITION; float2 t : TEXCOORD0; };
V main(float4 p : POSITION, float2 t : TEXCOORD0) {
    V o;
    o.p = float4(p.xy + half_px.xy, 0.0, 1.0);
    o.t = t;
    return o;
}
)";

// Áreas claras, reduzidas a 1/4: média de 4 amostras bilineares (16 pixels) e limiar suave.
const char kBright[] = R"(
sampler2D scene : register(s0);
float4 px : register(c0);  // 1/w, 1/h da cena
float4 main(float2 uv : TEXCOORD0) : COLOR {
    float3 c = tex2D(scene, uv + float2(-px.x, -px.y)).rgb + tex2D(scene, uv + float2(px.x, -px.y)).rgb +
               tex2D(scene, uv + float2(-px.x, px.y)).rgb + tex2D(scene, uv + float2(px.x, px.y)).rgb;
    c *= 0.25;
    float l = dot(c, float3(0.2126, 0.7152, 0.0722));
    float k = saturate((l - 0.62) * 2.5);
    return float4(c * k * k, 1.0);
}
)";

// Desfoque gaussiano separável (9 taps em 5 amostras bilineares).
const char kBlur[] = R"(
sampler2D src : register(s0);
float4 dir : register(c0);  // passo (1/w, 0) ou (0, 1/h)
float4 main(float2 uv : TEXCOORD0) : COLOR {
    float2 d1 = dir.xy * 1.3846153846, d2 = dir.xy * 3.2307692308;
    float3 c = tex2D(src, uv).rgb * 0.2270270270;
    c += (tex2D(src, uv + d1).rgb + tex2D(src, uv - d1).rgb) * 0.3162162162;
    c += (tex2D(src, uv + d2).rgb + tex2D(src, uv - d2).rgb) * 0.0702702703;
    return float4(c, 1.0);
}
)";

// Passe final: nitidez adaptativa (no estilo do AMD CAS), bloom, vibrância e curva de contraste.
const char kFinal[] = R"(
sampler2D scene : register(s0);
sampler2D bloom : register(s1);
float4 px : register(c0);  // 1/w, 1/h, nitidez, bloom
float4 k : register(c1);   // vibrância, contraste
float4 main(float2 uv : TEXCOORD0) : COLOR {
    float3 c = tex2D(scene, uv).rgb;
    float3 n = tex2D(scene, uv + float2(0.0, -px.y)).rgb;
    float3 s = tex2D(scene, uv + float2(0.0, px.y)).rgb;
    float3 e = tex2D(scene, uv + float2(px.x, 0.0)).rgb;
    float3 w = tex2D(scene, uv + float2(-px.x, 0.0)).rgb;
    float3 mn = min(c, min(min(n, s), min(e, w)));
    float3 mx = max(c, max(max(n, s), max(e, w)));
    float3 amp = sqrt(saturate(min(mn, 1.0 - mx) / max(mx, 0.0001)));
    float3 wgt = amp * (-1.0 / lerp(8.0, 5.0, px.z));
    float3 col = saturate((c + (n + s + e + w) * wgt) / (1.0 + 4.0 * wgt));
    col = lerp(c, col, saturate(px.z * 2.0));
    col += tex2D(bloom, uv).rgb * px.w;
    float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
    float sat = max(col.r, max(col.g, col.b)) - min(col.r, min(col.g, col.b));
    col = lerp(luma.xxx, col, 1.0 + k.x * (1.0 - sat));
    col = saturate(col);
    col = lerp(col, col * col * (3.0 - 2.0 * col), k.y);
    return float4(col, 1.0);
}
)";

template <class T>
void safe_release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

using D3DCompile_fn = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR,
                                       UINT, UINT, ID3DBlob**, ID3DBlob**);

D3DCompile_fn compiler() {
    static D3DCompile_fn fn = [] {
        HMODULE m = LoadLibraryW(L"d3dcompiler_47.dll");
        return m ? reinterpret_cast<D3DCompile_fn>(GetProcAddress(m, "D3DCompile")) : nullptr;
    }();
    return fn;
}

ID3DBlob* compile_src(const char* src, const char* name, const char* target) {
    D3DCompile_fn fn = compiler();
    if (!fn) return nullptr;
    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    const HRESULT hr = fn(src, strlen(src), name, nullptr, nullptr, "main", target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                          &code, &errors);
    if (FAILED(hr)) {
        PXHD_ERROR("efeitos: shader %s não compilou: %s", name,
                   errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?");
        safe_release(errors);
        safe_release(code);
        return nullptr;
    }
    safe_release(errors);
    return code;
}

struct QuadVertex {
    float x, y, z;
    float u, v;
};

}  // namespace

void PostFx::configure(const PostFxSettings& s) {
    s_ = s;
    configured_ = true;
    active_ = s.enabled;
}

void PostFx::release() {
    safe_release(scene_);
    safe_release(small_a_);
    safe_release(small_b_);
    safe_release(state_);
    safe_release(vs_);
    safe_release(ps_bright_);
    safe_release(ps_blur_);
    safe_release(ps_final_);
    safe_release(decl_);
    owner_ = nullptr;
    w_ = h_ = 0;
}

DWORD PostFx::extra_refs(IDirect3DDevice9* device) const {
    if (device != owner_) return 0;
    DWORD n = 0;
    for (const void* p : {static_cast<const void*>(scene_), static_cast<const void*>(small_a_),
                          static_cast<const void*>(small_b_), static_cast<const void*>(state_),
                          static_cast<const void*>(vs_), static_cast<const void*>(ps_bright_),
                          static_cast<const void*>(ps_blur_), static_cast<const void*>(ps_final_),
                          static_cast<const void*>(decl_)})
        if (p) ++n;
    return n;
}

bool PostFx::compile(IDirect3DDevice9* device) {
    ID3DBlob* vs = compile_src(kVS, "pxhd_vs", "vs_3_0");
    ID3DBlob* bright = compile_src(kBright, "pxhd_bright", "ps_3_0");
    ID3DBlob* blur = compile_src(kBlur, "pxhd_blur", "ps_3_0");
    ID3DBlob* fin = compile_src(kFinal, "pxhd_final", "ps_3_0");
    bool ok = vs && bright && blur && fin &&
              SUCCEEDED(device->CreateVertexShader(static_cast<const DWORD*>(vs->GetBufferPointer()), &vs_)) &&
              SUCCEEDED(device->CreatePixelShader(static_cast<const DWORD*>(bright->GetBufferPointer()), &ps_bright_)) &&
              SUCCEEDED(device->CreatePixelShader(static_cast<const DWORD*>(blur->GetBufferPointer()), &ps_blur_)) &&
              SUCCEEDED(device->CreatePixelShader(static_cast<const DWORD*>(fin->GetBufferPointer()), &ps_final_));
    safe_release(vs);
    safe_release(bright);
    safe_release(blur);
    safe_release(fin);
    if (ok) {
        const D3DVERTEXELEMENT9 elems[] = {
            {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
            D3DDECL_END()};
        ok = SUCCEEDED(device->CreateVertexDeclaration(elems, &decl_));
    }
    if (!ok && !compiler()) PXHD_ERROR("efeitos: d3dcompiler_47.dll não encontrado");
    return ok;
}

bool PostFx::ensure(IDirect3DDevice9* device, UINT w, UINT h) {
    if (owner_ != device) {
        release();
        owner_ = device;
        if (!compile(device) || FAILED(device->CreateStateBlock(D3DSBT_ALL, &state_))) {
            PXHD_ERROR("efeitos: desligados (shaders ou state block indisponíveis)");
            release();
            broken_ = true;
            return false;
        }
    }
    if (w != w_ || h != h_) {
        safe_release(scene_);
        safe_release(small_a_);
        safe_release(small_b_);
        const UINT sw = w / 4 > 0 ? w / 4 : 1, sh = h / 4 > 0 ? h / 4 : 1;
        if (FAILED(device->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &scene_,
                                         nullptr)) ||
            FAILED(device->CreateTexture(sw, sh, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
                                         &small_a_, nullptr)) ||
            FAILED(device->CreateTexture(sw, sh, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
                                         &small_b_, nullptr))) {
            PXHD_ERROR("efeitos: não deu para criar as texturas de %ux%u", w, h);
            safe_release(scene_);
            safe_release(small_a_);
            safe_release(small_b_);
            w_ = h_ = 0;
            return false;
        }
        w_ = w;
        h_ = h;
        PXHD_INFO("efeitos: ligados em %ux%u (F%u liga/desliga)", w, h,
                  s_.toggle_vk >= 0x70 && s_.toggle_vk <= 0x7B ? s_.toggle_vk - 0x6F : 0);
    }
    return true;
}

void PostFx::handle_key() {
    const bool down = (GetAsyncKeyState(static_cast<int>(s_.toggle_vk)) & 0x8000) != 0;
    if (down && !key_down_) {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (pid == GetCurrentProcessId()) {
            active_ = !active_;
            PXHD_INFO("efeitos: %s", active_ ? "ligados" : "desligados");
        }
    }
    key_down_ = down;
}

void PostFx::draw_quad(IDirect3DDevice9* device, UINT w, UINT h) {
    const QuadVertex q[4] = {
        {-1.0f, 1.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 0.0f, 1.0f, 0.0f},
        {-1.0f, -1.0f, 0.0f, 0.0f, 1.0f},
        {1.0f, -1.0f, 0.0f, 1.0f, 1.0f},
    };
    const float half[4] = {-1.0f / static_cast<float>(w), 1.0f / static_cast<float>(h), 0.0f, 0.0f};
    device->SetVertexShaderConstantF(0, half, 1);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(QuadVertex));
}

void PostFx::restore(IDirect3DDevice9* device) {
    if (!restore_pending_) return;
    restore_pending_ = false;
    if (!device || device != owner_ || !scene_ || !state_) return;
    IDirect3DSurface9* bb = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
    IDirect3DSurface9* rt0 = nullptr;
    IDirect3DSurface9* ds = nullptr;
    device->GetRenderTarget(0, &rt0);
    device->GetDepthStencilSurface(&ds);
    state_->Capture();
    if (SUCCEEDED(device->BeginScene())) {
        device->SetRenderTarget(0, bb);
        device->SetDepthStencilSurface(nullptr);
        device->SetVertexShader(nullptr);
        device->SetPixelShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        device->SetTexture(0, scene_);
        device->SetTexture(1, nullptr);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
        device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        device->SetRenderState(D3DRS_ZENABLE, FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_LIGHTING, FALSE);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
        const float r = static_cast<float>(w_) - 0.5f, b = static_cast<float>(h_) - 0.5f;
        struct V {
            float x, y, z, rhw, u, v;
        };
        const V q[4] = {{-0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f},
                        {r, -0.5f, 0.0f, 1.0f, 1.0f, 0.0f},
                        {-0.5f, b, 0.0f, 1.0f, 0.0f, 1.0f},
                        {r, b, 0.0f, 1.0f, 1.0f, 1.0f}};
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(V));
        device->SetTexture(0, nullptr);
        device->EndScene();
    }
    device->SetRenderTarget(0, rt0 ? rt0 : bb);
    device->SetDepthStencilSurface(ds);
    state_->Apply();
    if (ds) ds->Release();
    if (rt0) rt0->Release();
    bb->Release();
}

void PostFx::apply(IDirect3DDevice9* device) {
    if (!configured_ || broken_ || !device) return;
    handle_key();
    if (!active_) return;

    IDirect3DSurface9* bb = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
    IDirect3DSurface9* rt0 = nullptr;
    device->GetRenderTarget(0, &rt0);
    D3DSURFACE_DESC desc = {};
    bb->GetDesc(&desc);
    if (!ensure(device, desc.Width, desc.Height)) {
        if (rt0) rt0->Release();
        bb->Release();
        return;
    }

    IDirect3DSurface9* ds = nullptr;
    device->GetDepthStencilSurface(&ds);
    state_->Capture();

    IDirect3DSurface9 *scene = nullptr, *sa = nullptr, *sb = nullptr;
    scene_->GetSurfaceLevel(0, &scene);
    small_a_->GetSurfaceLevel(0, &sa);
    small_b_->GetSurfaceLevel(0, &sb);
    const bool copied = SUCCEEDED(device->StretchRect(bb, nullptr, scene, nullptr, D3DTEXF_NONE));

    if (copied && SUCCEEDED(device->BeginScene())) {
        device->SetDepthStencilSurface(nullptr);
        device->SetRenderState(D3DRS_ZENABLE, FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
        for (DWORD i = 0; i < 2; ++i) {
            device->SetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            device->SetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            device->SetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            device->SetSamplerState(i, D3DSAMP_SRGBTEXTURE, FALSE);
        }
        device->SetVertexDeclaration(decl_);
        device->SetVertexShader(vs_);
        const UINT sw = w_ / 4 > 0 ? w_ / 4 : 1, sh = h_ / 4 > 0 ? h_ / 4 : 1;
        if (s_.bloom > 0.0f) {
            // claro + redução
            device->SetRenderTarget(0, sa);
            device->SetPixelShader(ps_bright_);
            device->SetTexture(0, scene_);
            const float px[4] = {1.0f / static_cast<float>(w_), 1.0f / static_cast<float>(h_), 0.0f, 0.0f};
            device->SetPixelShaderConstantF(0, px, 1);
            draw_quad(device, sw, sh);
            // desfoque horizontal e vertical
            device->SetPixelShader(ps_blur_);
            const float dh[4] = {1.0f / static_cast<float>(sw), 0.0f, 0.0f, 0.0f};
            const float dv[4] = {0.0f, 1.0f / static_cast<float>(sh), 0.0f, 0.0f};
            device->SetRenderTarget(0, sb);
            device->SetTexture(0, small_a_);
            device->SetPixelShaderConstantF(0, dh, 1);
            draw_quad(device, sw, sh);
            device->SetRenderTarget(0, sa);
            device->SetTexture(0, small_b_);
            device->SetPixelShaderConstantF(0, dv, 1);
            draw_quad(device, sw, sh);
        }
        // final
        device->SetRenderTarget(0, bb);
        device->SetPixelShader(ps_final_);
        device->SetTexture(0, scene_);
        device->SetTexture(1, small_a_);
        const float c0[4] = {1.0f / static_cast<float>(w_), 1.0f / static_cast<float>(h_), s_.sharpen,
                             s_.bloom > 0.0f ? s_.bloom : 0.0f};
        const float c1[4] = {s_.vibrance, s_.contrast, 0.0f, 0.0f};
        device->SetPixelShaderConstantF(0, c0, 1);
        device->SetPixelShaderConstantF(1, c1, 1);
        draw_quad(device, w_, h_);
        device->SetTexture(0, nullptr);
        device->SetTexture(1, nullptr);
        device->EndScene();
        restore_pending_ = true;
    }

    if (scene) scene->Release();
    if (sa) sa->Release();
    if (sb) sb->Release();
    device->SetRenderTarget(0, rt0 ? rt0 : bb);
    device->SetDepthStencilSurface(ds);
    state_->Apply();
    if (ds) ds->Release();
    if (rt0) rt0->Release();
    bb->Release();
}

}  // namespace pxhd
