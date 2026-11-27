#pragma once
#include <d3d9.h>

// Ganchos que o fork do d3d8to9 chama (ver third_party/d3d8to9/PXHD-CHANGES.md).
namespace pxhd {

// Início do Direct3DCreate8 (vale só na primeira chamada): lê o pxhd.ini, abre o pxhd.log e,
// sem o d3dx9_43.dll, instala substitutos para o d3d8to9 não abortar.
void on_create8();
// Parâmetros D3D9 já convertidos, antes de criar o device.
void before_create_device(const D3DPRESENT_PARAMETERS& pp, UINT adapter, DWORD behavior);
// Device D3D9 criado com sucesso.
void on_device_created(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& pp);
// Antes de cada Reset, com os parâmetros já convertidos.
void before_reset(const D3DPRESENT_PARAMETERS& pp);
// Antes de cada Present.
void on_present(IDirect3DDevice9* device);

}  // namespace pxhd
