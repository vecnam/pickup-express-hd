#pragma once
#include <string>
#include <utility>
#include <vector>

namespace pxhd {

enum class LogLevel { Error = 0, Info = 1, Debug = 2 };
enum class WindowMode { Auto = 0, Fullscreen = 1, Borderless = 2, Windowed = 3 };

struct Config {
    WindowMode window_mode = WindowMode::Auto;
    int msaa = 4;
    unsigned anisotropy = 16;
    bool vsync = true;
    int fps_limit = 0;
    unsigned screenshot_vk = 0x7B;      // VK_F12
    std::vector<int> autoshot_seconds;  // crescente, sem repetição, de 1 a 3600
    LogLevel log_level = LogLevel::Info;
    bool safe_mode = false;
    bool widescreen = true;  // Hor+: em telas mais largas que 4:3, abre o campo de visão para os lados
    bool hud_scale = true;   // HUD na escala da resolução (altura/480), ancorado nas bordas
    bool effects = true;           // pós-processamento do mod (nitidez, bloom, vibrância, contraste)
    unsigned effects_vk = 0x7A;    // VK_F11: liga e desliga os efeitos
    int sharpen = 60;              // 0..100
    int bloom = 25;                // 0..100
    int vibrance = 20;             // 0..100
    int contrast = 15;             // 0..100
};

struct ConfigResult {
    Config config;
    std::vector<std::string> warnings;
};

using IniEntries = std::vector<std::pair<std::string, std::string>>;

// Interpreta as entradas da seção [pxhd]. Valor inválido vira o padrão e gera aviso.
ConfigResult parse_config(const IniEntries& entries);

// "F1".."F12", "HOME", "END", "INSERT", "PAUSE", "SCROLL" -> código de tecla virtual.
bool parse_vk_name(const std::string& name, unsigned& vk);

// Lê as linhas "chave=valor" de uma seção de um .ini (ANSI ou UTF-16 com BOM).
// Comentários (; ou #) e linhas sem '=' são ignorados. Arquivo ausente: lista vazia.
IniEntries read_ini_section(const std::wstring& path, const wchar_t* section);

}  // namespace pxhd
