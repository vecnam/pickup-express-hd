#include <windows.h>

#include <fstream>

#include "config.hpp"
#include "test.hpp"
#include "test_util.hpp"

using namespace pxhd;

TEST(config_defaults_when_empty) {
    const auto r = parse_config({});
    CHECK(r.config.window_mode == WindowMode::Auto);
    CHECK(r.config.msaa == 4);
    CHECK(r.config.anisotropy == 16);
    CHECK(r.config.vsync);
    CHECK(r.config.fps_limit == 0);
    CHECK(r.config.screenshot_vk == 0x7B);
    CHECK(r.config.autoshot_seconds.empty());
    CHECK(r.config.log_level == LogLevel::Info);
    CHECK(!r.config.safe_mode);
    CHECK(r.warnings.empty());
}

TEST(config_reads_valid_values) {
    const auto r = parse_config({
        {"window_mode", "Borderless"},
        {"msaa", "8"},
        {"anisotropy", "4"},
        {"vsync", "0"},
        {"fps_limit", "144"},
        {"screenshot_key", "F9"},
        {"autoshot", "20, 5,60,5"},
        {"log_level", "DEBUG"},
        {"safe_mode", "1"},
    });
    CHECK(r.config.window_mode == WindowMode::Borderless);
    CHECK(r.config.msaa == 8);
    CHECK(r.config.anisotropy == 4);
    CHECK(!r.config.vsync);
    CHECK(r.config.fps_limit == 144);
    CHECK(r.config.screenshot_vk == 0x78);
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 20, 60}));
    CHECK(r.config.log_level == LogLevel::Debug);
    CHECK(r.config.safe_mode);
    CHECK(r.warnings.empty());

    CHECK(parse_config({{"window_mode", "fullscreen"}}).config.window_mode == WindowMode::Fullscreen);
    CHECK(parse_config({{"window_mode", "windowed"}}).config.window_mode == WindowMode::Windowed);
    CHECK(parse_config({{"window_mode", "AUTO"}}).config.window_mode == WindowMode::Auto);
    CHECK(parse_config({{"msaa", "0"}, {"anisotropy", "0"}, {"fps_limit", "0"}}).warnings.empty());
}

TEST(config_invalid_values_fall_back_with_warning) {
    const auto r = parse_config({
        {"window_mode", "full"},
        {"msaa", "3"},
        {"anisotropy", "32"},
        {"vsync", "sim"},
        {"fps_limit", "10"},
        {"screenshot_key", "F13"},
        {"log_level", "verbose"},
        {"safe_mode", "sim"},
    });
    CHECK(r.config.window_mode == WindowMode::Auto);
    CHECK(r.config.msaa == 4);
    CHECK(r.config.anisotropy == 16);
    CHECK(r.config.vsync);
    CHECK(r.config.fps_limit == 0);
    CHECK(r.config.screenshot_vk == 0x7B);
    CHECK(r.config.log_level == LogLevel::Info);
    CHECK(!r.config.safe_mode);
    CHECK(r.warnings.size() == 8);

    const auto hi = parse_config({{"fps_limit", "1001"}});
    CHECK(hi.config.fps_limit == 0);
    CHECK(hi.warnings.size() == 1);
}

TEST(config_autoshot_skips_bad_items) {
    const auto r = parse_config({{"autoshot", "5,abc,0,4000,10"}});
    CHECK((r.config.autoshot_seconds == std::vector<int>{5, 10}));
    CHECK(r.warnings.size() == 3);
}

TEST(config_unknown_key_warns) {
    const auto r = parse_config({{"chave_desconhecida", "4"}});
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

TEST(config_widescreen_and_hud) {
    const auto d = parse_config({});
    CHECK(d.config.widescreen);
    CHECK(d.config.hud_scale);
    const auto off = parse_config({{"widescreen", "OFF"}, {"hud", "off"}});
    CHECK(!off.config.widescreen);
    CHECK(!off.config.hud_scale);
    CHECK(off.warnings.empty());
    const auto bad = parse_config({{"widescreen", "vert"}, {"hud", "center43"}});
    CHECK(bad.config.widescreen);
    CHECK(bad.config.hud_scale);
    CHECK(bad.warnings.size() == 2);
}

TEST(config_effects) {
    const auto d = parse_config({});
    CHECK(d.config.effects && d.config.effects_vk == 0x7A);
    CHECK(d.config.sharpen == 60 && d.config.bloom == 25 && d.config.vibrance == 20 && d.config.contrast == 15);
    const auto r = parse_config({{"effects", "0"}, {"effects_key", "F9"}, {"sharpen", "100"}, {"bloom", "0"}});
    CHECK(!r.config.effects && r.config.effects_vk == 0x78 && r.config.sharpen == 100 && r.config.bloom == 0);
    CHECK(r.warnings.empty());
    const auto bad = parse_config({{"sharpen", "101"}, {"effects", "sim"}});
    CHECK(bad.config.sharpen == 60 && bad.config.effects && bad.warnings.size() == 2);
}
