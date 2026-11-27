# wsock32.dll de debug de rede (pxnet.log). Compilar à parte:
#   cmake -S tools/netlog -B build-netlog -A Win32 && cmake --build build-netlog --config Release
cmake_minimum_required(VERSION 3.20)
project(pxnet LANGUAGES CXX)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "O PickUp Express é 32 bits: configure com -A Win32")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
add_library(wsock32 SHARED wsock32.cpp wsock32.def)
set_target_properties(wsock32 PROPERTIES OUTPUT_NAME wsock32)
target_compile_options(wsock32 PRIVATE /W3 /utf-8)
target_link_libraries(wsock32 PRIVATE ws2_32 iphlpapi)
