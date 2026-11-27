# Mudanças do PickUp Express HD sobre o d3d8to9

Origem e commit: ver `UPSTREAM.md`. Toda mudança só chama funções de `dll/src/pxhd.hpp`.

| Arquivo | Onde | Mudança |
|---|---|---|
| `source/d3d8to9.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9.cpp` | início de `Direct3DCreate8` | `pxhd::on_create8();` |
| `source/d3d8to9_base.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9_base.cpp` | `Direct3D8::CreateDevice`, depois de `ConvertPresentParameters` | `pxhd::before_create_device(PresentParams, Adapter, BehaviorFlags);` |
| `source/d3d8to9_base.cpp` | `Direct3D8::CreateDevice`, antes de `new Direct3DDevice8(` | `pxhd::on_device_created(DeviceInterface, PresentParams);` |
| `source/d3d8to9_device.cpp` | includes | `#include "pxhd.hpp"` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Present`, antes do `return` | `pxhd::on_present(ProxyInterface);` |
| `source/d3d8to9_device.cpp` | `Direct3DDevice8::Reset`, depois de `ConvertPresentParameters` | `pxhd::before_reset(PresentParams);` |

Sem o `d3dx9_43.dll`, o `pxhd::on_create8` preenche os três ponteiros D3DX com funções que devolvem `E_NOTIMPL`. Assim o upstream não mostra o `MessageBox` nem aborta.
