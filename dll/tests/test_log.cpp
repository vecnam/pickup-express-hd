#include <windows.h>

#include <fstream>
#include <sstream>

#include "log.hpp"
#include "test.hpp"
#include "test_util.hpp"

TEST(log_filters_by_level_and_writes_lines) {
    const std::wstring path = temp_file(L"pxhd_test.log");
    pxhd::log_open(path, pxhd::LogLevel::Info);
    PXHD_INFO("linha %d", 1);
    PXHD_DEBUG("não deve aparecer");
    PXHD_ERROR("erro %s", "x");
    pxhd::log_close();
    std::string text;
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream s;
        s << f.rdbuf();
        text = s.str();
    }
    DeleteFileW(path.c_str());
    CHECK(text.find("INFO  linha 1\r\n") != std::string::npos);
    CHECK(text.find("ERRO  erro x\r\n") != std::string::npos);
    CHECK(text.find("não deve") == std::string::npos);
}

TEST(log_ignores_writes_when_closed) {
    pxhd::log_close();
    PXHD_ERROR("ninguém escuta");  // não pode quebrar
    CHECK(true);
}
