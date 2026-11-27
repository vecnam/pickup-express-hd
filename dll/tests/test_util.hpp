#pragma once
#include <windows.h>

#include <string>

// Caminho de um arquivo temporário para os testes.
inline std::wstring temp_file(const wchar_t* name) {
    wchar_t dir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, dir);
    return std::wstring(dir) + name;
}
