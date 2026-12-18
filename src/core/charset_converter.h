#pragma once

#include "unikey_types.h"
#include <string>

namespace unikey {

class CharsetConverter {
public:
    static std::u32string utf8_to_u32(const std::string& utf8);
    static std::string u32_to_utf8(const std::u32string& u32);

    // Convert UTF-8 Unicode (NFC) to target Charset
    static std::string from_utf8(const std::string& utf8, Charset target);

    // Decompose a single Vietnamese Unicode codepoint into (base, is_upper, mark, tone)
    static bool decompose_vn_char(char32_t cp, char32_t& base, bool& is_upper, int& mark, int& tone);

    // Compose (base, is_upper, mark, tone) into a Vietnamese Unicode codepoint
    static char32_t compose_vn_char(char32_t base, bool is_upper, int mark, int tone);
};

} // namespace unikey
