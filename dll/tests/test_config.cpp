#include <windows.h>

#include <fstream>

#include "config.hpp"
#include "test.hpp"
#include "test_util.hpp"

using namespace pxhd;

TEST(config_defaults_when_empty) {
    const auto r = parse_config({});
    CHECK(r.config.screenshot_vk == 0x7B);
    CHECK(r.config.autoshot_seconds.empty());
    CHECK(r.config.log_level == LogLevel::Info);
    CHECK(!r.config.safe_mode);
    CHECK(r.warnings.empty());
}

TEST(config_reads_valid_values) {
    const auto r = parse_config({{"screenshot_key", "F9"}, {"autoshot", "20, 5,60,5"}, {"log_level", "DEBUG"}, {"safe_mode", "1"}});
    CHECK(r.config.screenshot_vk == 0x78);
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 20, 60}));
    CHECK(r.config.log_level == LogLevel::Debug);
    CHECK(r.config.safe_mode);
    CHECK(r.warnings.empty());
}

TEST(config_invalid_values_fall_back_with_warning) {
    const auto r = parse_config({{"screenshot_key", "F13"}, {"log_level", "verbose"}, {"safe_mode", "sim"}});
    CHECK(r.config.screenshot_vk == 0x7B);
    CHECK(r.config.log_level == LogLevel::Info);
    CHECK(!r.config.safe_mode);
    CHECK(r.warnings.size() == 3);
}

TEST(config_autoshot_skips_bad_items) {
    const auto r = parse_config({{"autoshot", "5,abc,0,4000,10"}});
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 10}));
    CHECK(r.warnings.size() == 3);
}

TEST(config_unknown_key_warns) {
    const auto r = parse_config({{"msaa", "4"}});
    CHECK(r.warnings.size() == 1);
}

TEST(config_vk_names) {
    unsigned vk = 0;
    CHECK(parse_vk_name("f1", vk) && vk == 0x70);
    CHECK(parse_vk_name(" Home ", vk) && vk == 0x24);
    CHECK(!parse_vk_name("F0", vk));
    CHECK(!parse_vk_name("CTRL", vk));
}

TEST(config_reads_utf16_ini_file) {
    const std::wstring path = temp_file(L"pxhd_test.ini");
    // UTF-16 LE com BOM, como o setup grava
    const wchar_t content[] = L"\xFEFF; comentário\r\n[pxhd]\r\n; tecla\r\nscreenshot_key=F11\r\nautoshot=5,20\r\n";
    {
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char*>(content), sizeof(content) - sizeof(wchar_t));
    }
    const auto entries = read_ini_section(path, L"pxhd");
    DeleteFileW(path.c_str());
    CHECK(entries.size() == 2);
    const auto r = parse_config(entries);
    CHECK(r.config.screenshot_vk == 0x7A);
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 20}));
    CHECK(r.warnings.empty());
}

TEST(config_missing_file_gives_empty) {
    CHECK(read_ini_section(L"C:\\nao\\existe\\pxhd.ini", L"pxhd").empty());
}
