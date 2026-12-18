#include "charset_converter.h"
#include <array>
#include <cctype>
#include <unordered_map>

namespace unikey {

namespace {

struct VnEntry {
    char32_t cp;
    char32_t base;
    bool upper;
    int mark; // 0=none, 1=^, 2=breve, 3=horn, 4=stroke(d)
    int tone; // 0..5 (ngang, sac, huyen, hoi, nga, nang)
};

// Complete table of all 146 Vietnamese Unicode NFC characters
constexpr VnEntry kVnTable[] = {
    // a
    {U'a', 'a', false, 0, 0}, {U'á', 'a', false, 0, 1}, {U'à', 'a', false, 0, 2}, {U'ả', 'a', false, 0, 3}, {U'ã', 'a', false, 0, 4}, {U'ạ', 'a', false, 0, 5},
    {U'A', 'a', true,  0, 0}, {U'Á', 'a', true,  0, 1}, {U'À', 'a', true,  0, 2}, {U'Ả', 'a', true,  0, 3}, {U'Ã', 'a', true,  0, 4}, {U'Ạ', 'a', true,  0, 5},
    // â (mark=1)
    {U'â', 'a', false, 1, 0}, {U'ấ', 'a', false, 1, 1}, {U'ầ', 'a', false, 1, 2}, {U'ẩ', 'a', false, 1, 3}, {U'ẫ', 'a', false, 1, 4}, {U'ậ', 'a', false, 1, 5},
    {U'Â', 'a', true,  1, 0}, {U'Ấ', 'a', true,  1, 1}, {U'Ầ', 'a', true,  1, 2}, {U'Ẩ', 'a', true,  1, 3}, {U'Ẫ', 'a', true,  1, 4}, {U'Ậ', 'a', true,  1, 5},
    // ă (mark=2)
    {U'ă', 'a', false, 2, 0}, {U'ắ', 'a', false, 2, 1}, {U'ằ', 'a', false, 2, 2}, {U'ẳ', 'a', false, 2, 3}, {U'ẵ', 'a', false, 2, 4}, {U'ặ', 'a', false, 2, 5},
    {U'Ă', 'a', true,  2, 0}, {U'Ắ', 'a', true,  2, 1}, {U'Ằ', 'a', true,  2, 2}, {U'Ẳ', 'a', true,  2, 3}, {U'Ẵ', 'a', true,  2, 4}, {U'Ặ', 'a', true,  2, 5},
    // e
    {U'e', 'e', false, 0, 0}, {U'é', 'e', false, 0, 1}, {U'è', 'e', false, 0, 2}, {U'ẻ', 'e', false, 0, 3}, {U'ẽ', 'e', false, 0, 4}, {U'ẹ', 'e', false, 0, 5},
    {U'E', 'e', true,  0, 0}, {U'É', 'e', true,  0, 1}, {U'È', 'e', true,  0, 2}, {U'Ẻ', 'e', true,  0, 3}, {U'Ẽ', 'e', true,  0, 4}, {U'Ẹ', 'e', true,  0, 5},
    // ê (mark=1)
    {U'ê', 'e', false, 1, 0}, {U'ế', 'e', false, 1, 1}, {U'ề', 'e', false, 1, 2}, {U'ể', 'e', false, 1, 3}, {U'ễ', 'e', false, 1, 4}, {U'ệ', 'e', false, 1, 5},
    {U'Ê', 'e', true,  1, 0}, {U'Ế', 'e', true,  1, 1}, {U'Ề', 'e', true,  1, 2}, {U'Ể', 'e', true,  1, 3}, {U'Ễ', 'e', true,  1, 4}, {U'Ệ', 'e', true,  1, 5},
    // i
    {U'i', 'i', false, 0, 0}, {U'í', 'i', false, 0, 1}, {U'ì', 'i', false, 0, 2}, {U'ỉ', 'i', false, 0, 3}, {U'ĩ', 'i', false, 0, 4}, {U'ị', 'i', false, 0, 5},
    {U'I', 'i', true,  0, 0}, {U'Í', 'i', true,  0, 1}, {U'Ì', 'i', true,  0, 2}, {U'Ỉ', 'i', true,  0, 3}, {U'Ĩ', 'i', true,  0, 4}, {U'Ị', 'i', true,  0, 5},
    // o
    {U'o', 'o', false, 0, 0}, {U'ó', 'o', false, 0, 1}, {U'ò', 'o', false, 0, 2}, {U'ỏ', 'o', false, 0, 3}, {U'õ', 'o', false, 0, 4}, {U'ọ', 'o', false, 0, 5},
    {U'O', 'o', true,  0, 0}, {U'Ó', 'o', true,  0, 1}, {U'Ò', 'o', true,  0, 2}, {U'Ỏ', 'o', true,  0, 3}, {U'Õ', 'o', true,  0, 4}, {U'Ọ', 'o', true,  0, 5},
    // ô (mark=1)
    {U'ô', 'o', false, 1, 0}, {U'ố', 'o', false, 1, 1}, {U'ồ', 'o', false, 1, 2}, {U'ổ', 'o', false, 1, 3}, {U'ỗ', 'o', false, 1, 4}, {U'ộ', 'o', false, 1, 5},
    {U'Ô', 'o', true,  1, 0}, {U'Ố', 'o', true,  1, 1}, {U'Ồ', 'o', true,  1, 2}, {U'Ổ', 'o', true,  1, 3}, {U'Ỗ', 'o', true,  1, 4}, {U'Ộ', 'o', true,  1, 5},
    // ơ (mark=3)
    {U'ơ', 'o', false, 3, 0}, {U'ớ', 'o', false, 3, 1}, {U'ờ', 'o', false, 3, 2}, {U'ở', 'o', false, 3, 3}, {U'ỡ', 'o', false, 3, 4}, {U'ợ', 'o', false, 3, 5},
    {U'Ơ', 'o', true,  3, 0}, {U'Ớ', 'o', true,  3, 1}, {U'Ờ', 'o', true,  3, 2}, {U'Ở', 'o', true,  3, 3}, {U'Ỡ', 'o', true,  3, 4}, {U'Ợ', 'o', true,  3, 5},
    // u
    {U'u', 'u', false, 0, 0}, {U'ú', 'u', false, 0, 1}, {U'ù', 'u', false, 0, 2}, {U'ủ', 'u', false, 0, 3}, {U'ũ', 'u', false, 0, 4}, {U'ụ', 'u', false, 0, 5},
    {U'U', 'u', true,  0, 0}, {U'Ú', 'u', true,  0, 1}, {U'Ù', 'u', true,  0, 2}, {U'Ủ', 'u', true,  0, 3}, {U'Ũ', 'u', true,  0, 4}, {U'Ụ', 'u', true,  0, 5},
    // ư (mark=3)
    {U'ư', 'u', false, 3, 0}, {U'ứ', 'u', false, 3, 1}, {U'ừ', 'u', false, 3, 2}, {U'ử', 'u', false, 3, 3}, {U'ữ', 'u', false, 3, 4}, {U'ự', 'u', false, 3, 5},
    {U'Ư', 'u', true,  3, 0}, {U'Ứ', 'u', true,  3, 1}, {U'Ừ', 'u', true,  3, 2}, {U'Ử', 'u', true,  3, 3}, {U'Ữ', 'u', true,  3, 4}, {U'Ự', 'u', true,  3, 5},
    // y
    {U'y', 'y', false, 0, 0}, {U'ý', 'y', false, 0, 1}, {U'ỳ', 'y', false, 0, 2}, {U'ỷ', 'y', false, 0, 3}, {U'ỹ', 'y', false, 0, 4}, {U'ỵ', 'y', false, 0, 5},
    {U'Y', 'y', true,  0, 0}, {U'Ý', 'y', true,  0, 1}, {U'Ỳ', 'y', true,  0, 2}, {U'Ỷ', 'y', true,  0, 3}, {U'Ỹ', 'y', true,  0, 4}, {U'Ỵ', 'y', true,  0, 5},
    // đ (mark=4)
    {U'đ', 'd', false, 4, 0}, {U'Đ', 'd', true,  4, 0},
};

const std::unordered_map<char32_t, VnEntry>& cp_to_entry() {
    static const auto map = []() {
        std::unordered_map<char32_t, VnEntry> m;
        for (const auto& e : kVnTable) {
            m[e.cp] = e;
        }
        return m;
    }();
    return map;
}

// TCVN3 (ABC) byte mapping for lowercase Vietnamese characters + uppercase unaccented
struct Tcvn3Pair {
    char32_t cp;
    unsigned char byte;
};

constexpr Tcvn3Pair kTcvn3Map[] = {
    {U'á', 0xB8}, {U'à', 0xB5}, {U'ả', 0xB6}, {U'ã', 0xB7}, {U'ạ', 0xB9},
    {U'ă', 0xA8}, {U'ắ', 0xBE}, {U'ằ', 0xBB}, {U'ẳ', 0xBC}, {U'ẵ', 0xBD}, {U'ặ', 0xC6},
    {U'â', 0xA9}, {U'ấ', 0xCA}, {U'ầ', 0xC7}, {U'ẩ', 0xC8}, {U'ẫ', 0xC9}, {U'ậ', 0xCB},
    {U'é', 0xD0}, {U'è', 0xCC}, {U'ẻ', 0xCE}, {U'ẽ', 0xCF}, {U'ẹ', 0xD1},
    {U'ê', 0xAA}, {U'ế', 0xD5}, {U'ề', 0xD2}, {U'ể', 0xD3}, {U'ễ', 0xD4}, {U'ệ', 0xD6},
    {U'í', 0xDD}, {U'ì', 0xD7}, {U'ỉ', 0xD8}, {U'ĩ', 0xDC}, {U'ị', 0xDE},
    {U'ó', 0xE3}, {U'ò', 0xDF}, {U'ỏ', 0xE1}, {U'õ', 0xE2}, {U'ọ', 0xE4},
    {U'ô', 0xAB}, {U'ố', 0xE8}, {U'ồ', 0xE5}, {U'ổ', 0xE6}, {U'ỗ', 0xE7}, {U'ộ', 0xE9},
    {U'ơ', 0xAC}, {U'ớ', 0xED}, {U'ờ', 0xEA}, {U'ở', 0xEB}, {U'ỡ', 0xEC}, {U'ợ', 0xEE},
    {U'ú', 0xF3}, {U'ù', 0xEF}, {U'ủ', 0xF1}, {U'ũ', 0xF2}, {U'ụ', 0xF4},
    {U'ư', 0xAD}, {U'ứ', 0xF8}, {U'ừ', 0xF5}, {U'ử', 0xF6}, {U'ữ', 0xF7}, {U'ự', 0xF9},
    {U'ý', 0xFD}, {U'ỳ', 0xFA}, {U'ỷ', 0xFB}, {U'ỹ', 0xFC}, {U'ỵ', 0xFE},
    {U'đ', 0xAE},
    // TCVN3 uppercase (only base marks + Đ have dedicated uppercase bytes in TCVN3)
    {U'Ă', 0xA1}, {U'Â', 0xA2}, {U'Ê', 0xA3}, {U'Ô', 0xA4}, {U'Ơ', 0xA5}, {U'Ư', 0xA6}, {U'Đ', 0xA7},
};

std::string utf8_from_u32_char(char32_t cp) {
    std::string out;
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    return out;
}

std::string to_tcvn3_char(char32_t cp) {
    for (const auto& p : kTcvn3Map) {
        if (p.cp == cp) {
            return std::string(1, static_cast<char>(p.byte));
        }
    }
    // For uppercase toned letters in TCVN3, fallback to lowercase TCVN3 byte or ASCII
    char32_t base = 0;
    bool upper = false;
    int mark = 0;
    int tone = 0;
    if (CharsetConverter::decompose_vn_char(cp, base, upper, mark, tone) && upper) {
        if (tone != 0) {
            char32_t lower_cp = CharsetConverter::compose_vn_char(base, false, mark, tone);
            for (const auto& p : kTcvn3Map) {
                if (p.cp == lower_cp) {
                    return std::string(1, static_cast<char>(p.byte));
                }
            }
        }
        return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(base))));
    }
    return utf8_from_u32_char(cp);
}

std::string to_vni_windows_char(char32_t cp) {
    char32_t base = 0;
    bool upper = false;
    int mark = 0;
    int tone = 0;
    if (!CharsetConverter::decompose_vn_char(cp, base, upper, mark, tone)) {
        return utf8_from_u32_char(cp);
    }
    if (mark == 0 && tone == 0) {
        return std::string(1, static_cast<char>(upper ? std::toupper(base) : base));
    }
    if (base == 'd' && mark == 4) {
        return std::string(1, static_cast<char>(upper ? 0xD1 : 0xF1)); // Ñ / ñ
    }
    if (base == 'o' && mark == 3 && tone == 0) {
        return std::string(1, static_cast<char>(upper ? 0xD4 : 0xF4)); // Ô / ô
    }
    if (base == 'u' && mark == 3 && tone == 0) {
        return std::string(1, static_cast<char>(upper ? 0xD6 : 0xF6)); // Ö / ö
    }

    char out_base = static_cast<char>(upper ? std::toupper(base) : base);
    if (base == 'o' && mark == 3) out_base = static_cast<char>(upper ? 0xD4 : 0xF4);
    if (base == 'u' && mark == 3) out_base = static_cast<char>(upper ? 0xD6 : 0xF6);

    std::string res(1, out_base);
    if (mark == 1) { // circumflex: â, ê, ô
        static constexpr unsigned char kCircLower[6] = {0xE2, 0xE1, 0xE0, 0xE5, 0xE3, 0xE4};
        static constexpr unsigned char kCircUpper[6] = {0xC2, 0xC1, 0xC0, 0xC5, 0xC3, 0xC4};
        res.push_back(static_cast<char>(upper ? kCircUpper[tone] : kCircLower[tone]));
        return res;
    }
    if (mark == 2) { // breve: ă
        static constexpr unsigned char kBreveLower[6] = {0xEA, 0xE9, 0xE8, 0xFA, 0xEB, 0xEF};
        static constexpr unsigned char kBreveUpper[6] = {0xCA, 0xC9, 0xC8, 0xDA, 0xCB, 0xCF};
        res.push_back(static_cast<char>(upper ? kBreveUpper[tone] : kBreveLower[tone]));
        return res;
    }
    // Plain tone (or horn + tone)
    static constexpr unsigned char kToneLower[6] = {0x00, 0xF9, 0xF8, 0xFB, 0xF5, 0xEF};
    static constexpr unsigned char kToneUpper[6] = {0x00, 0xD9, 0xD8, 0xDB, 0xD5, 0xCF};
    if (tone > 0) {
        res.push_back(static_cast<char>(upper ? kToneUpper[tone] : kToneLower[tone]));
    }
    return res;
}

std::string to_nfd_char(char32_t cp) {
    char32_t base = 0;
    bool upper = false;
    int mark = 0;
    int tone = 0;
    if (!CharsetConverter::decompose_vn_char(cp, base, upper, mark, tone)) {
        return utf8_from_u32_char(cp);
    }
    if (mark == 4) {
        return utf8_from_u32_char(cp); // đ/Đ has no NFD decomposition
    }
    std::string res(1, static_cast<char>(upper ? std::toupper(base) : base));
    if (mark == 1) res += utf8_from_u32_char(0x0302);
    else if (mark == 2) res += utf8_from_u32_char(0x0306);
    else if (mark == 3) res += utf8_from_u32_char(0x031B);

    if (tone == 1) res += utf8_from_u32_char(0x0301);
    else if (tone == 2) res += utf8_from_u32_char(0x0300);
    else if (tone == 3) res += utf8_from_u32_char(0x0309);
    else if (tone == 4) res += utf8_from_u32_char(0x0303);
    else if (tone == 5) res += utf8_from_u32_char(0x0323);
    return res;
}

} // namespace

std::u32string CharsetConverter::utf8_to_u32(const std::string& utf8) {
    std::u32string out;
    out.reserve(utf8.size());
    size_t i = 0;
    while (i < utf8.size()) {
        unsigned char c = static_cast<unsigned char>(utf8[i]);
        char32_t cp = 0;
        if (c < 0x80) {
            cp = c;
            i += 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
            cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3F);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
            cp = ((c & 0x0F) << 12) |
                 ((static_cast<unsigned char>(utf8[i + 1]) & 0x3F) << 6) |
                 (static_cast<unsigned char>(utf8[i + 2]) & 0x3F);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < utf8.size()) {
            cp = ((c & 0x07) << 18) |
                 ((static_cast<unsigned char>(utf8[i + 1]) & 0x3F) << 12) |
                 ((static_cast<unsigned char>(utf8[i + 2]) & 0x3F) << 6) |
                 (static_cast<unsigned char>(utf8[i + 3]) & 0x3F);
            i += 4;
        } else {
            cp = 0xFFFD;
            i += 1;
        }
        out.push_back(cp);
    }
    return out;
}

std::string CharsetConverter::u32_to_utf8(const std::u32string& u32) {
    std::string out;
    out.reserve(u32.size() * 2);
    for (char32_t cp : u32) {
        out += utf8_from_u32_char(cp);
    }
    return out;
}

bool CharsetConverter::decompose_vn_char(char32_t cp, char32_t& base, bool& is_upper, int& mark, int& tone) {
    const auto& m = cp_to_entry();
    auto it = m.find(cp);
    if (it != m.end()) {
        base = it->second.base;
        is_upper = it->second.upper;
        mark = it->second.mark;
        tone = it->second.tone;
        return true;
    }
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
        is_upper = (cp >= 'A' && cp <= 'Z');
        base = static_cast<char32_t>(std::tolower(static_cast<unsigned char>(cp)));
        mark = 0;
        tone = 0;
        return true;
    }
    return false;
}

char32_t CharsetConverter::compose_vn_char(char32_t base, bool is_upper, int mark, int tone) {
    char32_t lower_base = static_cast<char32_t>(std::tolower(static_cast<unsigned char>(base)));
    for (const auto& e : kVnTable) {
        if (e.base == lower_base && e.upper == is_upper && e.mark == mark && e.tone == tone) {
            return e.cp;
        }
    }
    return is_upper ? static_cast<char32_t>(std::toupper(static_cast<unsigned char>(lower_base)))
                    : lower_base;
}

std::string CharsetConverter::from_utf8(const std::string& utf8, Charset target) {
    if (target == Charset::Unicode) {
        return utf8;
    }
    std::u32string u32 = utf8_to_u32(utf8);
    std::string out;
    out.reserve(utf8.size());
    for (char32_t cp : u32) {
        switch (target) {
            case Charset::Tcvn3:
                out += to_tcvn3_char(cp);
                break;
            case Charset::VniWindows:
                out += to_vni_windows_char(cp);
                break;
            case Charset::UnicodeComposed:
                out += to_nfd_char(cp);
                break;
            default:
                out += utf8_from_u32_char(cp);
                break;
        }
    }
    return out;
}

namespace {

std::string tcvn3_to_utf8(const std::string& input) {
    std::string out;
    for (unsigned char b : input) {
        bool found = false;
        for (const auto& p : kTcvn3Map) {
            if (p.byte == b) {
                out += utf8_from_u32_char(p.cp);
                found = true;
                break;
            }
        }
        if (!found) {
            out.push_back(static_cast<char>(b));
        }
    }
    return out;
}

std::string nfd_to_utf8(const std::string& input) {
    std::u32string u32 = CharsetConverter::utf8_to_u32(input);
    std::u32string out;
    for (size_t i = 0; i < u32.size(); ++i) {
        char32_t cp = u32[i];
        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (CharsetConverter::decompose_vn_char(cp, base, upper, mark, tone)) {
            while (i + 1 < u32.size()) {
                char32_t next = u32[i + 1];
                if (next == 0x0302) { mark = 1; ++i; }
                else if (next == 0x0306) { mark = 2; ++i; }
                else if (next == 0x031B) { mark = 3; ++i; }
                else if (next == 0x0301) { tone = 1; ++i; }
                else if (next == 0x0300) { tone = 2; ++i; }
                else if (next == 0x0309) { tone = 3; ++i; }
                else if (next == 0x0303) { tone = 4; ++i; }
                else if (next == 0x0323) { tone = 5; ++i; }
                else break;
            }
            out.push_back(CharsetConverter::compose_vn_char(base, upper, mark, tone));
        } else {
            out.push_back(cp);
        }
    }
    return CharsetConverter::u32_to_utf8(out);
}

std::string vni_windows_to_utf8(const std::string& input) {
    std::string out;
    for (size_t i = 0; i < input.size(); ++i) {
        unsigned char b = static_cast<unsigned char>(input[i]);
        if (b == 0xF1) { out += utf8_from_u32_char(U'đ'); continue; }
        if (b == 0xD1) { out += utf8_from_u32_char(U'Đ'); continue; }

        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (b == 0xF4 || b == 0xD4) {
            base = 'o'; mark = 3; upper = (b == 0xD4);
        } else if (b == 0xF6 || b == 0xD6) {
            base = 'u'; mark = 3; upper = (b == 0xD6);
        } else if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z')) {
            upper = (b >= 'A' && b <= 'Z');
            base = static_cast<char32_t>(std::tolower(b));
        } else {
            out.push_back(static_cast<char>(b));
            continue;
        }

        if (i + 1 < input.size()) {
            unsigned char n = static_cast<unsigned char>(input[i + 1]);
            bool consumed = true;
            switch (n) {
                case 0xF9: case 0xD9: tone = 1; break;
                case 0xF8: case 0xD8: tone = 2; break;
                case 0xFB: case 0xDB: tone = 3; break;
                case 0xF5: case 0xD5: tone = 4; break;
                case 0xEF: case 0xCF:
                    if (base == 'a' && mark == 0 && i + 2 < input.size()) {
                        consumed = true;
                    }
                    tone = 5;
                    break;
                case 0xE2: case 0xC2: mark = 1; tone = 0; break;
                case 0xE1: case 0xC1: mark = 1; tone = 1; break;
                case 0xE0: case 0xC0: mark = 1; tone = 2; break;
                case 0xE5: case 0xC5: mark = 1; tone = 3; break;
                case 0xE3: case 0xC3: mark = 1; tone = 4; break;
                case 0xE4: case 0xC4: mark = 1; tone = 5; break;
                case 0xEA: case 0xCA: mark = 2; tone = 0; break;
                case 0xE9: case 0xC9: mark = 2; tone = 1; break;
                case 0xE8: case 0xC8: mark = 2; tone = 2; break;
                case 0xFA: case 0xDA: mark = 2; tone = 3; break;
                case 0xEB: case 0xCB: mark = 2; tone = 4; break;
                default: consumed = false; break;
            }
            if (consumed) ++i;
        }
        out += utf8_from_u32_char(CharsetConverter::compose_vn_char(base, upper, mark, tone));
    }
    return out;
}

} // namespace

std::string CharsetConverter::convert(const std::string& input, Charset from, Charset to) {
    if (from == to) return input;
    std::string utf8;
    switch (from) {
        case Charset::Unicode: utf8 = input; break;
        case Charset::Tcvn3: utf8 = tcvn3_to_utf8(input); break;
        case Charset::VniWindows: utf8 = vni_windows_to_utf8(input); break;
        case Charset::UnicodeComposed: utf8 = nfd_to_utf8(input); break;
    }
    return from_utf8(utf8, to);
}

std::string CharsetConverter::strip_accents(const std::string& utf8) {
    std::u32string u32 = utf8_to_u32(utf8);
    std::u32string out;
    out.reserve(u32.size());
    for (char32_t cp : u32) {
        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (decompose_vn_char(cp, base, upper, mark, tone)) {
            out.push_back(upper ? static_cast<char32_t>(std::toupper(static_cast<unsigned char>(base))) : base);
        } else {
            out.push_back(cp);
        }
    }
    return u32_to_utf8(out);
}

std::string CharsetConverter::to_uppercase(const std::string& utf8) {
    std::u32string u32 = utf8_to_u32(utf8);
    for (char32_t& cp : u32) {
        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (decompose_vn_char(cp, base, upper, mark, tone)) {
            cp = compose_vn_char(base, true, mark, tone);
        }
    }
    return u32_to_utf8(u32);
}

std::string CharsetConverter::to_lowercase(const std::string& utf8) {
    std::u32string u32 = utf8_to_u32(utf8);
    for (char32_t& cp : u32) {
        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (decompose_vn_char(cp, base, upper, mark, tone)) {
            cp = compose_vn_char(base, false, mark, tone);
        }
    }
    return u32_to_utf8(u32);
}

std::string CharsetConverter::to_title_case(const std::string& utf8) {
    std::u32string u32 = utf8_to_u32(utf8);
    bool new_word = true;
    for (char32_t& cp : u32) {
        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (decompose_vn_char(cp, base, upper, mark, tone)) {
            cp = compose_vn_char(base, new_word, mark, tone);
            new_word = false;
        } else if (cp >= '0' && cp <= '9') {
            new_word = false;
        } else {
            new_word = true;
        }
    }
    return u32_to_utf8(u32);
}

std::string CharsetConverter::to_sentence_case(const std::string& utf8) {
    std::u32string u32 = utf8_to_u32(utf8);
    bool new_sentence = true;
    for (char32_t& cp : u32) {
        char32_t base = 0;
        bool upper = false;
        int mark = 0;
        int tone = 0;
        if (decompose_vn_char(cp, base, upper, mark, tone)) {
            cp = compose_vn_char(base, new_sentence, mark, tone);
            new_sentence = false;
        } else if (cp == '.' || cp == '!' || cp == '?' || cp == '\n') {
            new_sentence = true;
        }
    }
    return u32_to_utf8(u32);
}

} // namespace unikey
