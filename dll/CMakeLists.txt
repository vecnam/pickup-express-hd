cmake_minimum_required(VERSION 3.20)
project(pickup_express_hd LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "O PickUp Express é 32 bits: configure com -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT estático: o d3d8.dll não depende do Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/d3d8to9)
set(UPSTREAM_SOURCES
  ${UPSTREAM}/source/d3d8to9.cpp
  ${UPSTREAM}/source/d3d8to9_base.cpp
  ${UPSTREAM}/source/d3d8to9_device.cpp
  ${UPSTREAM}/source/d3d8to9_index_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_surface.cpp
  ${UPSTREAM}/source/d3d8to9_swap_chain.cpp
  ${UPSTREAM}/source/d3d8to9_texture.cpp
  ${UPSTREAM}/source/d3d8to9_vertex_buffer.cpp
  ${UPSTREAM}/source/d3d8to9_volume.cpp
  ${UPSTREAM}/source/d3d8types.cpp
  ${UPSTREAM}/source/interface_query.cpp
)

# Código nosso, testável sem o d3d8to9
add_library(pxhd_core STATIC
  src/config.cpp
  src/log.cpp
  src/image.cpp
  src/png_writer.cpp
  src/capture.cpp
  src/video.cpp
  src/hud_math.cpp
  src/engine_hooks.cpp
  src/postfx.cpp
)
target_include_directories(pxhd_core PUBLIC src)
target_compile_definitions(pxhd_core PUBLIC UNICODE _UNICODE)
target_compile_options(pxhd_core PUBLIC /utf-8 PRIVATE /W4)
target_link_libraries(pxhd_core PUBLIC d3d9 windowscodecs winmm)

# O d3d8.dll: d3d8to9 + os ganchos do mod
add_library(d3d8 SHARED ${UPSTREAM_SOURCES} ${UPSTREAM}/res/d3d8.def src/pxhd.cpp)
target_include_directories(d3d8 PRIVATE ${UPSTREAM}/source ${UPSTREAM}/res)
target_compile_definitions(d3d8 PRIVATE $<$<CONFIG:Release>:D3D8TO9NOLOG>)
target_link_libraries(d3d8 PRIVATE pxhd_core)

enable_testing()

add_executable(pxhd_tests
  tests/test_main.cpp
  tests/test_config.cpp
  tests/test_log.cpp
  tests/test_image.cpp
  tests/test_png_writer.cpp
  tests/test_video.cpp
  tests/test_hud_math.cpp
)
target_link_libraries(pxhd_tests PRIVATE pxhd_core)
add_test(NAME pxhd_tests COMMAND pxhd_tests)

# Cria um device D3D9 de verdade: precisa de GPU e de uma sessão com área de trabalho
add_executable(pxhd_smoke tests/test_main.cpp tests/smoke_device.cpp src/pxhd.cpp)
target_include_directories(pxhd_smoke PRIVATE ${UPSTREAM}/source)
target_link_libraries(pxhd_smoke PRIVATE pxhd_core)
add_test(NAME pxhd_smoke COMMAND pxhd_smoke)
