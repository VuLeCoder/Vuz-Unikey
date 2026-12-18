#pragma once

#include "unikey_types.h"
#include <string>
#include <unordered_map>

namespace unikey {

class ConfigManager {
public:
    static std::string config_dir();
    static std::string config_file_path();
    static std::string macros_file_path();

    static UnikeyConfig load_config();
    static bool save_config(const UnikeyConfig& config);

    static std::unordered_map<std::string, std::string> load_macros();
    static bool save_macros(const std::unordered_map<std::string, std::string>& macros);
};

} // namespace unikey
