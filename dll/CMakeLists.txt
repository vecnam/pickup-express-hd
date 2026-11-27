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

add_library(d3d8 SHARED ${UPSTREAM_SOURCES} ${UPSTREAM}/res/d3d8.def)
target_include_directories(d3d8 PRIVATE ${UPSTREAM}/source ${UPSTREAM}/res)
target_compile_definitions(d3d8 PRIVATE UNICODE _UNICODE $<$<CONFIG:Release>:D3D8TO9NOLOG>)
target_compile_options(d3d8 PRIVATE /utf-8)
target_link_libraries(d3d8 PRIVATE d3d9)

enable_testing()
