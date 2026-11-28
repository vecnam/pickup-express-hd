#pragma once
#include <d3d9.h>

// Ganchos que o fork do d3d8to9 chama (ver third_party/d3d8to9/PXHD-CHANGES.md).
namespace pxhd {

// Início do Direct3DCreate8 (vale só na primeira chamada): lê o pxhd.ini, abre o pxhd.log e,
// sem o d3dx9_43.dll, instala substitutos para o d3d8to9 não abortar.
void on_create8();
// Ajusta e registra os parâmetros D3D9 antes de criar o device.
void before_create_device(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, DWORD behavior, D3DPRESENT_PARAMETERS& pp);
// Device D3D9 criado com sucesso: lê caps e ajusta janela/anisotropia/MSAA.
void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp);
// Antes de cada Reset: libera recursos dependentes e aplica as regras em pp.
void before_reset(D3DPRESENT_PARAMETERS& pp);
// Antes de cada Present: captura, limita FPS e, em borderless, preenche dest (ou apresenta via swapchain COPY).
// Devolve true se o próprio gancho já tiver chamado Present.
bool on_present(IDirect3DDevice9* device, const RECT*& dest);
// Sobrescreve D3DTSS_MINFILTER e D3DTSS_MAXANISOTROPY conforme configuração e caps.
DWORD min_filter(DWORD value);
DWORD max_anisotropy(DWORD value);
// Mantém D3DRS_MULTISAMPLEANTIALIAS ligado quando o backbuffer usa MSAA.
DWORD render_state(D3DRENDERSTATETYPE state, DWORD value);
// Antes de cada Draw*: desliga o MSAA enquanto o jogo desenha 2D (ver engine_drawing_2d) e religa no 3D.
void before_draw(IDirect3DDevice9* device);
// Cor do Clear: o verde puro do jogo vira preto (fundo da tela de carregamento).
D3DCOLOR clear_color(D3DCOLOR color);
// Depois de cada Present (também quando on_present já apresentou).
void after_present(IDirect3DDevice9* device);
// Formato do Z-buffer: os de 16 bits (ou menos) viram 24 bits. O motor grava z = 1 - 1/w, que junta tudo o que
// está longe perto de 1.0; com 16 bits, superfícies próximas (placa na frente da cerca viva) empatam na
// profundidade e aparece uma faixa do que está atrás. Se a placa de vídeo recusar, o d3d8to9 usa o pedido.
D3DFORMAT depth_format(D3DFORMAT requested);
// Ajusta o MultiSample de depth/stencil avulso para casar com o backbuffer.
D3DMULTISAMPLE_TYPE depth_stencil_msaa(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE requested);
// Emula LockRect/UnlockRect em backbuffer MSAA via staging + quad 1:1.
HRESULT lock_msaa_surface(IDirect3DDevice9* device, IDirect3DSurface9* surface, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags);
bool unlock_msaa_surface(IDirect3DDevice9* device, IDirect3DSurface9* surface);
// Referências extras mantidas pelo mod no IDirect3DDevice9 e liberação antes de destruir o device.
DWORD device_extra_refs(IDirect3DDevice9* device);
void on_device_releasing(IDirect3DDevice9* device);

}  // namespace pxhd
