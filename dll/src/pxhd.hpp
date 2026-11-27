#pragma once
#include <d3d9.h>

// Ganchos que o fork do d3d8to9 chama (ver third_party/d3d8to9/PXHD-CHANGES.md).
namespace pxhd {

// Início do Direct3DCreate8 (vale só na primeira chamada): lê o pxhd.ini, abre o pxhd.log e,
// sem o d3dx9_43.dll, instala substitutos para o d3d8to9 não abortar.
void on_create8();
// Ajusta e registra os parâmetros D3D9 antes de criar o device.
void before_create_device(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, DWORD behavior, D3DPRESENT_PARAMETERS& pp);
// Device D3D9 criado com sucesso: lê caps e ajusta janela/anisotropia.
void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp);
// Antes de cada Reset: libera recursos dependentes e aplica as regras em pp.
void before_reset(D3DPRESENT_PARAMETERS& pp);
// Antes de cada Present: captura, limita FPS e, em borderless, preenche dest (ou apresenta via swapchain COPY).
// Devolve true se o próprio gancho já tiver chamado Present.
bool on_present(IDirect3DDevice9* device, const RECT*& dest);
// Sobrescreve D3DTSS_MINFILTER e D3DTSS_MAXANISOTROPY conforme configuração e caps.
DWORD min_filter(DWORD value);
DWORD max_anisotropy(DWORD value);
// Referências extras mantidas pelo mod no IDirect3DDevice9 e liberação antes de destruir o device.
DWORD device_extra_refs(IDirect3DDevice9* device);
void on_device_releasing(IDirect3DDevice9* device);

}  // namespace pxhd
