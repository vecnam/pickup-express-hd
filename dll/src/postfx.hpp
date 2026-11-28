#pragma once
#include <d3d9.h>

// Pós-processamento próprio do mod, aplicado no Present (sem ReShade): nitidez adaptativa (no estilo do CAS),
// bloom leve nas áreas claras, vibrância e uma curva de contraste suave. Os shaders são compilados na hora com o
// d3dcompiler_47.dll do Windows. Liga e desliga por tecla.
namespace pxhd {

struct PostFxSettings {
    bool enabled = true;
    unsigned toggle_vk = 0x7A;  // F11
    float sharpen = 0.6f;       // 0..1
    float bloom = 0.25f;        // 0..1
    float vibrance = 0.2f;      // 0..1
    float contrast = 0.15f;     // 0..1
};

class PostFx {
public:
    void configure(const PostFxSettings& s);
    // Aplica os efeitos no backbuffer atual (chamado antes do Present).
    void apply(IDirect3DDevice9* device);
    // Depois do Present: copia de volta para o backbuffer o quadro de antes dos efeitos. O jogo nem sempre
    // redesenha a tela inteira (a tela de carregamento só redesenha a barra); sem isso, os efeitos se acumulam
    // quadro a quadro e as partes não redesenhadas vão ficando brancas.
    void restore(IDirect3DDevice9* device);
    // Libera os recursos (antes de Reset ou ao destruir o device).
    void release();
    DWORD extra_refs(IDirect3DDevice9* device) const;
    IDirect3DDevice9* owner() const { return owner_; }

private:
    bool ensure(IDirect3DDevice9* device, UINT w, UINT h);
    bool compile(IDirect3DDevice9* device);
    void handle_key();
    void draw_quad(IDirect3DDevice9* device, UINT w, UINT h);

    PostFxSettings s_;
    bool configured_ = false;
    bool active_ = true;
    bool broken_ = false;
    bool key_down_ = false;
    bool restore_pending_ = false;  // apply desenhou os efeitos e scene_ tem o quadro limpo
    IDirect3DDevice9* owner_ = nullptr;
    UINT w_ = 0, h_ = 0;
    IDirect3DTexture9* scene_ = nullptr;
    IDirect3DTexture9* small_a_ = nullptr;
    IDirect3DTexture9* small_b_ = nullptr;
    IDirect3DStateBlock9* state_ = nullptr;
    IDirect3DVertexShader9* vs_ = nullptr;
    IDirect3DPixelShader9* ps_bright_ = nullptr;
    IDirect3DPixelShader9* ps_blur_ = nullptr;
    IDirect3DPixelShader9* ps_final_ = nullptr;
    IDirect3DVertexDeclaration9* decl_ = nullptr;
};

}  // namespace pxhd
