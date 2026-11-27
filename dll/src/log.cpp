#include "log.hpp"

#include <share.h>
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace pxhd {
namespace {

std::mutex g_mutex;
FILE* g_file = nullptr;
LogLevel g_level = LogLevel::Info;
const char* const kNames[] = {"ERRO ", "INFO ", "DEBUG"};

}  // namespace

void log_open(const std::wstring& path, LogLevel level) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = _wfsopen(path.c_str(), L"wb", _SH_DENYWR);
    g_level = level;
}

void log_close() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = nullptr;
}

void log_write(LogLevel level, const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_file || static_cast<int>(level) > static_cast<int>(g_level)) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fprintf(g_file, "[%02u:%02u:%02u.%03u] %s ", static_cast<unsigned>(t.wHour), static_cast<unsigned>(t.wMinute),
                 static_cast<unsigned>(t.wSecond), static_cast<unsigned>(t.wMilliseconds), kNames[static_cast<int>(level)]);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(g_file, fmt, args);
    va_end(args);
    std::fputs("\r\n", g_file);
    std::fflush(g_file);
}

}  // namespace pxhd
