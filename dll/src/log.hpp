#pragma once
#include <string>

#include "config.hpp"

namespace pxhd {

// Abre (e zera) o arquivo de log. Antes disso, as mensagens são descartadas.
void log_open(const std::wstring& path, LogLevel level);
void log_close();
void log_write(LogLevel level, const char* fmt, ...);

}  // namespace pxhd

#define PXHD_ERROR(...) ::pxhd::log_write(::pxhd::LogLevel::Error, __VA_ARGS__)
#define PXHD_INFO(...) ::pxhd::log_write(::pxhd::LogLevel::Info, __VA_ARGS__)
#define PXHD_DEBUG(...) ::pxhd::log_write(::pxhd::LogLevel::Debug, __VA_ARGS__)
