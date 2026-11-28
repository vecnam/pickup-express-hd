# Mudanças do PickUp Express HD sobre o d3d8to9

Origem e commit: ver `UPSTREAM.md`. Toda mudança só chama funções de `dll/src/pxhd.hpp`.

| Arquivo | Onde | Mudança |
|---|---|---|
| `source/d3d8to9.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9.cpp` | início de `Direct3DCreate8` | `pxhd::on_create8();` |
| `source/d3d8to9_base.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9_base.cpp` | `Direct3D8::CreateDevice`, depois de `ConvertPresentParameters` | `pxhd::before_create_device(ProxyInterface, Adapter, DeviceType, BehaviorFlags, PresentParams);` + nova tentativa sem MSAA se `CreateDevice` falhar |
| `source/d3d8to9_base.cpp` | `Direct3D8::CreateDevice`, antes de `new Direct3DDevice8(` | `pxhd::on_device_created(DeviceInterface, PresentParams);` |
| `source/d3d8to9_device.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::AddRef` e `Release` | contabiliza `pxhd::device_extra_refs(ProxyInterface)` e chama `pxhd::on_device_releasing(ProxyInterface)` antes da destruição |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Reset`, depois de `ConvertPresentParameters` | `pxhd::before_reset(PresentParams);` + nova tentativa sem MSAA se `Reset` falhar e `pxhd::on_device_created` se suceder |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Present` | `pxhd::on_present(ProxyInterface, pDestRect)` antes (se devolver true, não chama o Present) e `pxhd::after_present(ProxyInterface)` depois |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Clear` | cor passa por `pxhd::clear_color(Color)` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::CreateDepthStencilSurface` | `MultiSample = pxhd::depth_stencil_msaa(Width, Height, Format, MultiSample);` e formato `pxhd::depth_format(Format)` (24 bits), com nova tentativa no formato pedido se falhar |
| `source/d3d8to9_device.cpp` | `DrawPrimitive`, `DrawIndexedPrimitive`, `DrawPrimitiveUP`, `DrawIndexedPrimitiveUP`, depois de `ApplyClipPlanes()` | `pxhd::before_draw(ProxyInterface);` (MSAA desligado no 2D) |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::SetRenderState` (`default`) | `pxhd::render_state(State, Value)` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::SetTextureStageState` (`MINFILTER` e `MAXANISOTROPY`) | `pxhd::min_filter(Value)` (gravando `D3DSAMP_MAXANISOTROPY` se virar `ANISOTROPIC`) e `pxhd::max_anisotropy(Value)` |
| `source/d3d8to9_surface.cpp` | includes, `LockRect` e `UnlockRect` | `#include "pxhd.hpp"` e fallback `pxhd::lock_msaa_surface` / `pxhd::unlock_msaa_surface` quando `LockRect` falha em surface MSAA |

Sem o `d3dx9_43.dll`, o `pxhd::on_create8` preenche os três ponteiros D3DX com funções que devolvem `E_NOTIMPL`. Assim o upstream não mostra o `MessageBox` nem aborta.
