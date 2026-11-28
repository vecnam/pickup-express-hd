#include "config.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>

#include "text.hpp"

namespace pxhd {
namespace {

std::string trim(const std::string& s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string to_upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

bool parse_int(const std::string& s, int& out) {
    if (s.empty() || s.size() > 9) return false;
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

bool parse_bool01(const std::string& value, bool& out) {
    if (value == "0") {
        out = false;
        return true;
    }
    if (value == "1") {
        out = true;
        return true;
    }
    return false;
}

template <size_t N>
bool parse_int_choice(const std::string& value, const int (&allowed)[N], int& out) {
    int v = 0;
    if (!parse_int(value, v)) return false;
    for (int item : allowed) {
        if (v == item) {
            out = v;
            return true;
        }
    }
    return false;
}

bool parse_window_mode(const std::string& value, WindowMode& out) {
    const std::string v = to_lower(value);
    static const std::pair<const char*, WindowMode> modes[] = {
        {"auto", WindowMode::Auto},
        {"fullscreen", WindowMode::Fullscreen},
        {"borderless", WindowMode::Borderless},
        {"windowed", WindowMode::Windowed},
    };
    for (const auto& [name, mode] : modes) {
        if (v == name) {
            out = mode;
            return true;
        }
    }
    return false;
}

std::vector<int> parse_autoshot(const std::string& value, std::vector<std::string>& warnings) {
    std::vector<int> secs;
    size_t start = 0;
    while (true) {
        const size_t comma = value.find(',', start);
        const std::string item = trim(value.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
        if (!item.empty()) {
            int s = 0;
            if (parse_int(item, s) && s >= 1 && s <= 3600) {
                secs.push_back(s);
            } else {
                warnings.push_back("autoshot: item inválido '" + item + "' ignorado");
            }
        }
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    std::sort(secs.begin(), secs.end());
    secs.erase(std::unique(secs.begin(), secs.end()), secs.end());
    if (secs.size() > 20) {
        secs.resize(20);
        warnings.push_back("autoshot: mais de 20 itens; só os 20 primeiros valem");
    }
    return secs;
}

}  // namespace

bool parse_vk_name(const std::string& name, unsigned& vk) {
    const std::string n = to_upper(trim(name));
    if (n.size() >= 2 && n.size() <= 3 && n[0] == 'F') {
        int f = 0;
        if (parse_int(n.substr(1), f) && f >= 1 && f <= 12) {
            vk = 0x70 + static_cast<unsigned>(f - 1);  // VK_F1..VK_F12
            return true;
        }
        return false;
    }
    static const std::pair<const char*, unsigned> named[] = {
        {"HOME", 0x24}, {"END", 0x23}, {"INSERT", 0x2D}, {"PAUSE", 0x13}, {"SCROLL", 0x91},
    };
    for (const auto& [key, code] : named) {
        if (n == key) {
            vk = code;
            return true;
        }
    }
    return false;
}

ConfigResult parse_config(const IniEntries& entries) {
    ConfigResult r;
    for (const auto& [raw_key, raw_value] : entries) {
        const std::string key = to_lower(trim(raw_key));
        const std::string value = trim(raw_value);
        if (key == "window_mode") {
            if (!parse_window_mode(value, r.config.window_mode)) {
                r.warnings.push_back("window_mode inválido: '" + value + "' (usando auto)");
            }
        } else if (key == "msaa") {
            static constexpr int kAllowed[] = {0, 2, 4, 8};
            if (!parse_int_choice(value, kAllowed, r.config.msaa)) {
                r.warnings.push_back("msaa inválido: '" + value + "' (usando 4)");
            }
        } else if (key == "anisotropy") {
            static constexpr int kAllowed[] = {0, 2, 4, 8, 16};
            int v = 0;
            if (parse_int_choice(value, kAllowed, v)) {
                r.config.anisotropy = static_cast<unsigned>(v);
            } else {
                r.warnings.push_back("anisotropy inválido: '" + value + "' (usando 16)");
            }
        } else if (key == "vsync") {
            if (!parse_bool01(value, r.config.vsync)) {
                r.warnings.push_back("vsync inválido: '" + value + "' (usando 1)");
            }
        } else if (key == "fps_limit") {
            int v = 0;
            if (parse_int(value, v) && (v == 0 || (v >= 30 && v <= 1000))) {
                r.config.fps_limit = v;
            } else {
                r.warnings.push_back("fps_limit inválido: '" + value + "' (usando 0)");
            }
        } else if (key == "screenshot_key") {
            unsigned vk = 0;
            if (parse_vk_name(value, vk)) {
                r.config.screenshot_vk = vk;
            } else {
                r.warnings.push_back("screenshot_key inválida: '" + value + "' (usando F12)");
            }
        } else if (key == "autoshot") {
            r.config.autoshot_seconds = parse_autoshot(value, r.warnings);
        } else if (key == "log_level") {
            const std::string v = to_lower(value);
            if (v == "error") {
                r.config.log_level = LogLevel::Error;
            } else if (v == "info") {
                r.config.log_level = LogLevel::Info;
            } else if (v == "debug") {
                r.config.log_level = LogLevel::Debug;
            } else {
                r.warnings.push_back("log_level inválido: '" + value + "' (usando info)");
            }
        } else if (key == "widescreen") {
            const std::string v = to_lower(value);
            if (v == "hor_plus") {
                r.config.widescreen = true;
            } else if (v == "off") {
                r.config.widescreen = false;
            } else {
                r.warnings.push_back("widescreen inválido: '" + value + "' (usando hor_plus)");
            }
        } else if (key == "hud") {
            const std::string v = to_lower(value);
            if (v == "scale") {
                r.config.hud_scale = true;
            } else if (v == "off") {
                r.config.hud_scale = false;
            } else {
                r.warnings.push_back("hud inválido: '" + value + "' (usando scale)");
            }
        } else if (key == "effects") {
            if (!parse_bool01(value, r.config.effects)) {
                r.warnings.push_back("effects inválido: '" + value + "' (usando 1)");
            }
        } else if (key == "effects_key") {
            unsigned vk = 0;
            if (parse_vk_name(value, vk)) {
                r.config.effects_vk = vk;
            } else {
                r.warnings.push_back("effects_key inválida: '" + value + "' (usando F11)");
            }
        } else if (key == "sharpen" || key == "bloom" || key == "vibrance" || key == "contrast") {
            int v = 0;
            int& dst = key == "sharpen" ? r.config.sharpen : key == "bloom" ? r.config.bloom
                     : key == "vibrance" ? r.config.vibrance : r.config.contrast;
            if (parse_int(value, v) && v >= 0 && v <= 100) {
                dst = v;
            } else {
                r.warnings.push_back(key + " inválido: '" + value + "' (use de 0 a 100)");
            }
        } else if (key == "safe_mode") {
            if (!parse_bool01(value, r.config.safe_mode)) {
                r.warnings.push_back("safe_mode inválido: '" + value + "' (usando 0)");
            }
        } else {
            r.warnings.push_back("chave desconhecida: '" + trim(raw_key) + "'");
        }
    }
    return r;
}

IniEntries read_ini_section(const std::wstring& path, const wchar_t* section) {
    IniEntries out;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return out;
    std::wstring buf(32768, L'\0');
    const DWORD n = GetPrivateProfileSectionW(section, buf.data(), static_cast<DWORD>(buf.size()), path.c_str());
    size_t pos = 0;
    while (pos < n) {
        const std::wstring line(buf.c_str() + pos);
        pos += line.size() + 1;
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        out.emplace_back(to_utf8(line.substr(0, eq)), to_utf8(line.substr(eq + 1)));
    }
    return out;
}

}  // namespace pxhd
