#include "config_manager.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace unikey {

std::string ConfigManager::config_dir() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    std::string base;
    if (xdg && xdg[0] != '\0') {
        base = xdg;
    } else {
        const char* home = std::getenv("HOME");
        base = home ? std::string(home) + "/.config" : "/tmp";
    }
    return base + "/unikey-ubuntu";
}

std::string ConfigManager::config_file_path() {
    return config_dir() + "/config.ini";
}

std::string ConfigManager::macros_file_path() {
    return config_dir() + "/macros.txt";
}

UnikeyConfig ConfigManager::load_config() {
    UnikeyConfig cfg;
    std::ifstream in(config_file_path());
    if (!in.is_open()) {
        return cfg;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        if (key == "enabled") cfg.enabled = (val == "1" || val == "true");
        else if (key == "input_method") cfg.input_method = static_cast<InputMethod>(std::stoi(val));
        else if (key == "charset") cfg.charset = static_cast<Charset>(std::stoi(val));
        else if (key == "output_mode") cfg.output_mode = static_cast<OutputMode>(std::stoi(val));
        else if (key == "toggle_hotkey") cfg.toggle_hotkey = static_cast<ToggleHotkey>(std::stoi(val));
        else if (key == "modern_tone") cfg.modern_tone = (val == "1" || val == "true");
        else if (key == "free_tone") cfg.free_tone = (val == "1" || val == "true");
        else if (key == "spell_check") cfg.spell_check = (val == "1" || val == "true");
        else if (key == "auto_restore_non_vn") cfg.auto_restore_non_vn = (val == "1" || val == "true");
        else if (key == "macro_enabled") cfg.macro_enabled = (val == "1" || val == "true");
        else if (key == "backspace_delay_us") cfg.backspace_delay_us = std::stoi(val);
        else if (key.rfind("app.", 0) == 0) {
            cfg.app_output_modes[key.substr(4)] = static_cast<OutputMode>(std::stoi(val));
        }
    }
    return cfg;
}

bool ConfigManager::save_config(const UnikeyConfig& cfg) {
    std::error_code ec;
    fs::create_directories(config_dir(), ec);

    std::ofstream out(config_file_path());
    if (!out.is_open()) return false;

    out << "# Unikey Ubuntu Configuration\n";
    out << "enabled=" << (cfg.enabled ? 1 : 0) << "\n";
    out << "input_method=" << static_cast<int>(cfg.input_method) << "\n";
    out << "charset=" << static_cast<int>(cfg.charset) << "\n";
    out << "output_mode=" << static_cast<int>(cfg.output_mode) << "\n";
    out << "toggle_hotkey=" << static_cast<int>(cfg.toggle_hotkey) << "\n";
    out << "modern_tone=" << (cfg.modern_tone ? 1 : 0) << "\n";
    out << "free_tone=" << (cfg.free_tone ? 1 : 0) << "\n";
    out << "spell_check=" << (cfg.spell_check ? 1 : 0) << "\n";
    out << "auto_restore_non_vn=" << (cfg.auto_restore_non_vn ? 1 : 0) << "\n";
    out << "macro_enabled=" << (cfg.macro_enabled ? 1 : 0) << "\n";
    out << "backspace_delay_us=" << cfg.backspace_delay_us << "\n";

    for (const auto& [app, mode] : cfg.app_output_modes) {
        out << "app." << app << "=" << static_cast<int>(mode) << "\n";
    }
    return true;
}

std::unordered_map<std::string, std::string> ConfigManager::load_macros() {
    std::unordered_map<std::string, std::string> macros;
    std::ifstream in(macros_file_path());
    if (!in.is_open()) {
        // Default helpful macros (user can edit/clear in GUI)
        macros["vn"] = "Việt Nam";
        macros["hn"] = "Hà Nội";
        macros["hcm"] = "Hồ Chí Minh";
        return macros;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto sep = line.find(':');
        if (sep == std::string::npos) continue;
        std::string key = line.substr(0, sep);
        std::string val = line.substr(sep + 1);
        if (!key.empty()) {
            macros[key] = val;
        }
    }
    return macros;
}

bool ConfigManager::save_macros(const std::unordered_map<std::string, std::string>& macros) {
    std::error_code ec;
    fs::create_directories(config_dir(), ec);

    std::ofstream out(macros_file_path());
    if (!out.is_open()) return false;

    out << "# Unikey Ubuntu Macros (key:expansion)\n";
    for (const auto& [k, v] : macros) {
        out << k << ":" << v << "\n";
    }
    return true;
}

} // namespace unikey
