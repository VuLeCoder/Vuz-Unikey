#include "vietnamese_engine.h"
#include "charset_converter.h"
#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace unikey {

namespace {

bool is_ascii_letter(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

bool is_vowel_base(char32_t base) {
    return base == 'a' || base == 'e' || base == 'i' ||
           base == 'o' || base == 'u' || base == 'y';
}

bool is_valid_onset(const std::string& onset) {
    static const std::unordered_set<std::string> kValidOnsets = {
        "", "b", "c", "ch", "d", "đ", "g", "gh", "gi", "h", "k", "kh",
        "l", "m", "n", "ng", "ngh", "nh", "p", "ph", "qu", "r", "s", "t",
        "th", "tr", "v", "x"
    };
    return kValidOnsets.contains(onset);
}

bool is_valid_coda(const std::string& coda) {
    static const std::unordered_set<std::string> kValidCodas = {
        "", "c", "ch", "m", "n", "ng", "nh", "p", "t"
    };
    return kValidCodas.contains(coda);
}

bool is_telex_tone(char ch, int& tone) {
    switch (std::tolower(static_cast<unsigned char>(ch))) {
        case 's': tone = 1; return true;
        case 'f': tone = 2; return true;
        case 'r': tone = 3; return true;
        case 'x': tone = 4; return true;
        case 'j': tone = 5; return true;
        default: return false;
    }
}

bool is_vni_tone(char ch, int& tone) {
    switch (ch) {
        case '1': tone = 1; return true;
        case '2': tone = 2; return true;
        case '3': tone = 3; return true;
        case '4': tone = 4; return true;
        case '5': tone = 5; return true;
        default: return false;
    }
}

bool is_viqr_tone(char ch, int& tone) {
    switch (ch) {
        case '\'': tone = 1; return true;
        case '`': tone = 2; return true;
        case '?': tone = 3; return true;
        case '~': tone = 4; return true;
        case '.': tone = 5; return true;
        default: return false;
    }
}

} // namespace

VietnameseEngine::VietnameseEngine() = default;

void VietnameseEngine::set_config(const UnikeyConfig& config) {
    config_ = config;
}

void VietnameseEngine::set_macros(const std::unordered_map<std::string, std::string>& macros) {
    macros_ = macros;
}

void VietnameseEngine::reset() {
    raw_keys_.clear();
    committed_u32_.clear();
    restored_raw_ = false;
    standalone_w_ = false;
}

std::string VietnameseEngine::current_word_utf8() const {
    return CharsetConverter::u32_to_utf8(committed_u32_);
}

std::u32string VietnameseEngine::build_u32(const std::vector<SyllableChar>& chars) const {
    std::u32string out;
    out.reserve(chars.size());
    for (const auto& c : chars) {
        out.push_back(CharsetConverter::compose_vn_char(c.base, c.is_upper, c.mark, c.tone));
    }
    return out;
}

std::vector<VietnameseEngine::SyllableChar> VietnameseEngine::parse_u32(const std::u32string& u32) const {
    std::vector<SyllableChar> chars;
    chars.reserve(u32.size());
    for (char32_t cp : u32) {
        SyllableChar sc;
        if (CharsetConverter::decompose_vn_char(cp, sc.base, sc.is_upper, sc.mark, sc.tone)) {
            chars.push_back(sc);
        } else {
            sc.base = cp;
            chars.push_back(sc);
        }
    }
    return chars;
}

int VietnameseEngine::find_tone_target_index(const std::vector<SyllableChar>& chars) const {
    if (chars.empty()) return -1;

    // Collect indices of vowels in the syllable nucleus
    std::vector<int> vowel_indices;
    for (int i = 0; i < static_cast<int>(chars.size()); ++i) {
        if (!is_vowel_base(chars[i].base)) continue;

        // 'qu' + vowel: 'u' is part of consonant onset
        if (chars[i].base == 'u' && i > 0 && chars[i - 1].base == 'q') {
            bool has_following_vowel = (i + 1 < static_cast<int>(chars.size()) &&
                                        is_vowel_base(chars[i + 1].base));
            if (has_following_vowel) continue;
        }
        // 'gi' + vowel: 'i' is part of consonant onset
        if (chars[i].base == 'i' && i > 0 && chars[i - 1].base == 'g') {
            bool has_following_vowel = (i + 1 < static_cast<int>(chars.size()) &&
                                        is_vowel_base(chars[i + 1].base));
            if (has_following_vowel) continue;
        }
        vowel_indices.push_back(i);
    }

    if (vowel_indices.empty()) return -1;
    if (vowel_indices.size() == 1) return vowel_indices[0];

    // If any vowel has circumflex/breve/horn, prefer it (for uơ -> ơ, iê -> ê, uô -> ô)
    int marked_idx = -1;
    for (int idx : vowel_indices) {
        if (chars[idx].mark != 0) {
            marked_idx = idx;
        }
    }
    if (marked_idx != -1) {
        return marked_idx;
    }

    // Check if there is a final consonant after the last vowel
    bool has_final_consonant = (vowel_indices.back() + 1 < static_cast<int>(chars.size()));

    if (vowel_indices.size() == 2) {
        if (has_final_consonant) {
            return vowel_indices[1];
        }
        char32_t v1 = chars[vowel_indices[0]].base;
        char32_t v2 = chars[vowel_indices[1]].base;
        bool is_oa_oe_uy = (v1 == 'o' && (v2 == 'a' || v2 == 'e')) || (v1 == 'u' && v2 == 'y');
        if (is_oa_oe_uy) {
            return config_.modern_tone ? vowel_indices[1] : vowel_indices[0];
        }
        return vowel_indices[0];
    }

    // 3 vowels: tone on the middle vowel
    return vowel_indices[1];
}

void VietnameseEngine::reposition_tone(std::vector<SyllableChar>& chars) const {
    int existing_tone = 0;
    for (auto& c : chars) {
        if (c.tone != 0) {
            existing_tone = c.tone;
            c.tone = 0;
        }
    }
    if (existing_tone != 0) {
        int target = find_tone_target_index(chars);
        if (target >= 0) {
            chars[target].tone = existing_tone;
        }
    }
}

bool VietnameseEngine::try_remove_tone(std::vector<SyllableChar>& chars) {
    bool removed = false;
    for (auto& c : chars) {
        if (c.tone != 0) {
            c.tone = 0;
            removed = true;
        }
    }
    return removed;
}

bool VietnameseEngine::try_apply_tone(std::vector<SyllableChar>& chars, int tone, char raw_ch) {
    int target = find_tone_target_index(chars);
    if (target < 0) return false;
    if (!config_.free_tone && !is_vowel_base(chars.back().base)) return false;

    int current_tone = 0;
    for (const auto& c : chars) {
        if (c.tone != 0) {
            current_tone = c.tone;
            break;
        }
    }

    if (current_tone == tone) {
        // Double tone key -> undo tone and append literal key
        for (auto& c : chars) c.tone = 0;
        SyllableChar lit;
        lit.base = static_cast<char32_t>(std::tolower(static_cast<unsigned char>(raw_ch)));
        lit.is_upper = std::isupper(static_cast<unsigned char>(raw_ch)) != 0;
        chars.push_back(lit);
        return true;
    }

    for (auto& c : chars) c.tone = 0;
    chars[target].tone = tone;
    return true;
}

bool VietnameseEngine::try_apply_d_stroke(std::vector<SyllableChar>& chars) {
    for (int i = static_cast<int>(chars.size()) - 1; i >= 0; --i) {
        if (chars[i].base == 'd') {
            if (chars[i].mark == 4) {
                // Undo đ -> dd
                chars[i].mark = 0;
                SyllableChar lit;
                lit.base = 'd';
                lit.is_upper = false;
                chars.push_back(lit);
                return true;
            } else {
                chars[i].mark = 4;
                return true;
            }
        }
    }
    return false;
}

bool VietnameseEngine::try_apply_mark(std::vector<SyllableChar>& chars, int target_kind, char raw_ch) {
    // target_kind:
    // 1 = circumflex (Telex a/e/o or VNI 6)
    // 2 = breve (VNI 8 -> a)
    // 3 = horn (VNI 7 -> u/o)
    // 4 = Telex 'w' (horn on u/o, breve on a, or standalone ư)
    char lower_raw = static_cast<char>(std::tolower(static_cast<unsigned char>(raw_ch)));

    if (target_kind == 1) {
        // Circumflex: match specific base in Telex, or any a/e/o in VNI/VIQR
        for (int i = static_cast<int>(chars.size()) - 1; i >= 0; --i) {
            char32_t b = chars[i].base;
            bool match = (config_.input_method == InputMethod::Telex)
                             ? (b == static_cast<char32_t>(lower_raw))
                             : (b == 'a' || b == 'e' || b == 'o');
            if (match) {
                if (chars[i].mark == 1) {
                    // Undo â/ê/ô -> aa/ee/oo
                    chars[i].mark = 0;
                    SyllableChar lit;
                    lit.base = static_cast<char32_t>(lower_raw);
                    lit.is_upper = std::isupper(static_cast<unsigned char>(raw_ch)) != 0;
                    chars.push_back(lit);
                    reposition_tone(chars);
                    return true;
                }
                chars[i].mark = 1;
                reposition_tone(chars);
                return true;
            }
        }
        return false;
    }

    if (target_kind == 2) {
        // Breve on 'a'
        for (int i = static_cast<int>(chars.size()) - 1; i >= 0; --i) {
            if (chars[i].base == 'a') {
                if (chars[i].mark == 2) {
                    chars[i].mark = 0;
                    SyllableChar lit;
                    lit.base = static_cast<char32_t>(lower_raw);
                    chars.push_back(lit);
                    reposition_tone(chars);
                    return true;
                }
                chars[i].mark = 2;
                reposition_tone(chars);
                return true;
            }
        }
        return false;
    }

    if (target_kind == 3 || target_kind == 4) {
        // Horn on 'u'/'o' (and breve on 'a' if target_kind == 4)
        // First check if any eligible 'u'/'o' is still unmarked (so 'u7o7' -> 'ươ', not 'uơ')
        bool has_unmarked_uo = false;
        for (int i = static_cast<int>(chars.size()) - 1; i >= 0; --i) {
            char32_t b = chars[i].base;
            if (b == 'u' && i > 0 && chars[i - 1].base == 'q' &&
                i + 1 < static_cast<int>(chars.size()) && is_vowel_base(chars[i + 1].base)) {
                continue;
            }
            if ((b == 'u' || b == 'o') && chars[i].mark == 0) {
                has_unmarked_uo = true;
                break;
            }
        }

        bool modified = false;
        bool undid = false;
        for (int i = static_cast<int>(chars.size()) - 1; i >= 0; --i) {
            char32_t b = chars[i].base;
            if (b == 'u' && i > 0 && chars[i - 1].base == 'q' &&
                i + 1 < static_cast<int>(chars.size()) && is_vowel_base(chars[i + 1].base)) {
                continue; // skip 'u' in 'qu' + vowel
            }
            if (b == 'u' || b == 'o') {
                if (has_unmarked_uo) {
                    if (chars[i].mark == 0) {
                        chars[i].mark = 3;
                        modified = true;
                    }
                } else if (chars[i].mark == 3) {
                    chars[i].mark = 0;
                    undid = true;
                }
            } else if (target_kind == 4 && b == 'a' && !modified && !undid) {
                if (chars[i].mark == 2) {
                    chars[i].mark = 0;
                    undid = true;
                } else {
                    chars[i].mark = 2;
                    modified = true;
                }
                break;
            }
        }
        if (undid && !modified) {
            if (standalone_w_ && chars.size() == 1 && chars[0].base == 'u') {
                chars[0].base = 'w';
                chars[0].mark = 0;
                chars[0].tone = 0;
                standalone_w_ = false;
                return true;
            }
            SyllableChar lit;
            lit.base = static_cast<char32_t>(lower_raw);
            lit.is_upper = std::isupper(static_cast<unsigned char>(raw_ch)) != 0;
            chars.push_back(lit);
            reposition_tone(chars);
            return true;
        }
        if (modified) {
            reposition_tone(chars);
            return true;
        }
        // Telex 'w' at start or with no u/o/a -> 'ư'
        if (target_kind == 4 && chars.empty()) {
            SyllableChar u_horn;
            u_horn.base = 'u';
            u_horn.is_upper = std::isupper(static_cast<unsigned char>(raw_ch)) != 0;
            u_horn.mark = 3;
            chars.push_back(u_horn);
            standalone_w_ = true;
            return true;
        }
        return false;
    }

    return false;
}

bool VietnameseEngine::can_be_telex_syllable(const std::vector<SyllableChar>& chars) {
    auto vowel = std::find_if(chars.begin(), chars.end(), [](const auto& c) {
        return is_vowel_base(c.base);
    });
    if (vowel == chars.end()) return true;

    std::string onset;
    for (auto ch = chars.begin(); ch != vowel; ++ch) {
        if (ch->base == 'd' && ch->mark == 4) {
            onset += "đ";
        } else {
            onset.push_back(static_cast<char>(ch->base));
        }
    }
    if (onset == "q" && vowel->base == 'u') onset = "qu";
    if (!is_valid_onset(onset)) return false;

    auto coda_start = std::find_if_not(vowel, chars.end(), [](const auto& c) {
        return is_vowel_base(c.base);
    });
    // After qu/gi the following vowels form the nucleus. Keep prefixes
    // such as ie and uo available for a later circumflex or horn.
    if (coda_start - vowel > 1 &&
        (onset == "qu" || (onset == "g" && vowel->base == 'i'))) {
        ++vowel;
    }
    if (coda_start - vowel > 1) {
        static const std::unordered_set<std::string> nuclei = {
            "ai", "ao", "au", "ay", "eo", "eu", "ia", "ie", "iu",
            "oa", "oe", "oi", "oo", "ua", "ue", "ui", "uo", "uu", "uy", "ye",
            "ieu", "oai", "oao", "oay", "oeo", "uai", "uao", "uay",
            "uoi", "uou", "uya", "uye", "uyu", "yeu"
        };
        std::string nucleus;
        for (auto ch = vowel; ch != coda_start; ++ch) {
            nucleus.push_back(static_cast<char>(ch->base));
        }
        if (!nuclei.contains(nucleus)) return false;
    }
    std::string coda;
    for (auto ch = coda_start; ch != chars.end(); ++ch) {
        coda.push_back(static_cast<char>(ch->base));
    }
    // Every prefix of an allowed coda is itself an allowed coda.
    return is_valid_coda(coda);
}

bool VietnameseEngine::try_apply_key(std::vector<SyllableChar>& chars, char ch) {
    char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    int tone = 0;

    if (config_.input_method == InputMethod::Telex) {
        if (is_telex_tone(ch, tone)) {
            return try_apply_tone(chars, tone, ch);
        }
        if (lower == 'z') {
            return try_remove_tone(chars);
        }
        if (lower == 'd') {
            return try_apply_d_stroke(chars);
        }
        if (lower == 'a' || lower == 'e' || lower == 'o') {
            return try_apply_mark(chars, 1, ch);
        }
        if (lower == 'w') {
            return try_apply_mark(chars, 4, ch);
        }
    } else if (config_.input_method == InputMethod::Vni) {
        if (is_vni_tone(ch, tone)) {
            return try_apply_tone(chars, tone, ch);
        }
        if (ch == '0') {
            return try_remove_tone(chars);
        }
        if (ch == '6') {
            return try_apply_mark(chars, 1, ch);
        }
        if (ch == '7') {
            return try_apply_mark(chars, 3, ch);
        }
        if (ch == '8') {
            return try_apply_mark(chars, 2, ch);
        }
        if (ch == '9') {
            return try_apply_d_stroke(chars);
        }
    } else if (config_.input_method == InputMethod::Viqr) {
        if (is_viqr_tone(ch, tone)) {
            return try_apply_tone(chars, tone, ch);
        }
        if (ch == '^') {
            return try_apply_mark(chars, 1, ch);
        }
        if (ch == '+' || ch == '*') {
            return try_apply_mark(chars, 3, ch);
        }
        if (ch == '(') {
            return try_apply_mark(chars, 2, ch);
        }
        if (lower == 'd') {
            return try_apply_d_stroke(chars);
        }
    }

    return false;
}

bool VietnameseEngine::try_expand_macro(std::u32string& out_u32) const {
    if (!config_.macro_enabled || macros_.empty()) return false;

    std::string current_utf8 = CharsetConverter::u32_to_utf8(committed_u32_);
    auto it = macros_.find(current_utf8);
    if (it == macros_.end()) {
        it = macros_.find(raw_keys_);
    }
    if (it != macros_.end()) {
        out_u32 = CharsetConverter::utf8_to_u32(it->second);
        return true;
    }
    return false;
}

EngineUpdate VietnameseEngine::make_diff_update(const std::u32string& old_u32,
                                              const std::u32string& new_u32,
                                              bool word_finished) const {
    EngineUpdate upd;
    upd.handled = true;
    upd.word_finished = word_finished;

    size_t common = 0;
    size_t min_len = std::min(old_u32.size(), new_u32.size());
    while (common < min_len && old_u32[common] == new_u32[common]) {
        ++common;
    }

    upd.backspace_count = static_cast<int>(old_u32.size() - common);
    if (upd.backspace_count && config_.charset == Charset::Unicode &&
        (config_.output_mode == OutputMode::DirectHybrid ||
         config_.output_mode == OutputMode::SurroundingText)) {
        upd.replaced_utf8 = CharsetConverter::u32_to_utf8(old_u32.substr(common));
    }
    std::string append_utf8 = CharsetConverter::u32_to_utf8(new_u32.substr(common));
    upd.commit_text = CharsetConverter::from_utf8(append_utf8, config_.charset);
    upd.preedit_text = CharsetConverter::from_utf8(CharsetConverter::u32_to_utf8(new_u32), config_.charset);
    return upd;
}

EngineUpdate VietnameseEngine::process_key(char ch) {
    bool is_word_char = is_ascii_letter(ch) ||
                        (config_.input_method == InputMethod::Vni && ch >= '0' && ch <= '9' && !committed_u32_.empty()) ||
                        (config_.input_method == InputMethod::Viqr && !committed_u32_.empty() &&
                         (ch == '\'' || ch == '`' || ch == '?' || ch == '~' || ch == '.' ||
                          ch == '^' || ch == '+' || ch == '*' || ch == '('));

    if (!is_word_char) {
        // Word boundary (Space, Enter, punctuation, digits in Telex, etc.)
        if (committed_u32_.empty()) {
            EngineUpdate upd;
            upd.handled = false;
            return upd;
        }

        std::u32string old_u32 = committed_u32_;
        std::u32string final_u32 = committed_u32_;

        // 1. Check Macro expansion
        std::u32string macro_u32;
        if (try_expand_macro(macro_u32)) {
            final_u32 = macro_u32;
        } else if (config_.spell_check && config_.auto_restore_non_vn && !restored_raw_) {
            // 2. Auto-restore non-Vietnamese word to raw ASCII if it had diacritics but is invalid
            bool has_diacritic = false;
            for (char32_t cp : committed_u32_) {
                char32_t base = 0;
                bool upper = false;
                int mark = 0, tone = 0;
                if (CharsetConverter::decompose_vn_char(cp, base, upper, mark, tone)) {
                    if (mark != 0 || tone != 0) {
                        has_diacritic = true;
                        break;
                    }
                }
            }
            if (has_diacritic && !is_valid_vietnamese_syllable(committed_u32_)) {
                final_u32 = CharsetConverter::utf8_to_u32(raw_keys_);
            }
        }

        final_u32.push_back(static_cast<char32_t>(static_cast<unsigned char>(ch)));
        EngineUpdate upd = make_diff_update(old_u32, final_u32, true);
        reset();
        return upd;
    }

    // Word character
    std::u32string old_u32 = committed_u32_;
    raw_keys_.push_back(ch);

    if (restored_raw_) {
        committed_u32_.push_back(static_cast<char32_t>(static_cast<unsigned char>(ch)));
        return make_diff_update(old_u32, committed_u32_, false);
    }

    std::vector<SyllableChar> chars = parse_u32(committed_u32_);
    const bool restore_telex = config_.input_method == InputMethod::Telex &&
                               config_.spell_check && config_.auto_restore_non_vn;
    bool applied = (!restore_telex || can_be_telex_syllable(chars)) && try_apply_key(chars, ch);
    if (!applied) {
        SyllableChar sc;
        sc.base = static_cast<char32_t>(std::tolower(static_cast<unsigned char>(ch)));
        sc.is_upper = std::isupper(static_cast<unsigned char>(ch)) != 0;
        chars.push_back(sc);
        reposition_tone(chars);
    }

    if (restore_telex && !can_be_telex_syllable(chars) &&
        std::any_of(chars.begin(), chars.end(), [](const auto& c) { return c.mark != 0 || c.tone != 0; })) {
        committed_u32_ = CharsetConverter::utf8_to_u32(raw_keys_);
        restored_raw_ = true;
        standalone_w_ = false;
        return make_diff_update(old_u32, committed_u32_, false);
    }

    committed_u32_ = build_u32(chars);
    return make_diff_update(old_u32, committed_u32_, false);
}

EngineUpdate VietnameseEngine::process_backspace() {
    EngineUpdate upd;
    if (committed_u32_.empty()) {
        upd.handled = false;
        return upd;
    }
    committed_u32_.pop_back();
    if (!raw_keys_.empty()) {
        raw_keys_.pop_back();
    }
    restored_raw_ = false;
    if (committed_u32_.empty()) {
        reset();
    }
    upd.handled = true;
    upd.backspace_count = 1;
    upd.preedit_text = CharsetConverter::from_utf8(CharsetConverter::u32_to_utf8(committed_u32_), config_.charset);
    return upd;
}

bool VietnameseEngine::is_valid_vietnamese_syllable(const std::u32string& word) {
    if (word.empty()) return false;

    struct CharInfo {
        char base;
        int mark;
        int tone;
    };
    std::vector<CharInfo> chars;
    chars.reserve(word.size());
    for (char32_t cp : word) {
        char32_t base = 0;
        bool upper = false;
        int mark = 0, tone = 0;
        if (!CharsetConverter::decompose_vn_char(cp, base, upper, mark, tone)) {
            return false;
        }
        chars.push_back({static_cast<char>(base), mark, tone});
    }

    // Extract onset
    size_t pos = 0;
    std::string onset;
    while (pos < chars.size() && !is_vowel_base(chars[pos].base)) {
        if (chars[pos].base == 'd' && chars[pos].mark == 4) {
            onset += "đ";
        } else {
            onset.push_back(chars[pos].base);
        }
        ++pos;
    }

    // Handle 'qu' and 'gi' onsets
    if (onset == "q") {
        if (pos < chars.size() && chars[pos].base == 'u' && chars[pos].mark == 0 && chars[pos].tone == 0 &&
            pos + 1 < chars.size() && is_vowel_base(chars[pos + 1].base)) {
            onset = "qu";
            ++pos;
        } else {
            return false; // 'q' without 'u' + vowel is invalid in Vietnamese
        }
    } else if (onset == "g" && pos < chars.size() && chars[pos].base == 'i' &&
               chars[pos].mark == 0 && chars[pos].tone == 0 &&
               pos + 1 < chars.size() && is_vowel_base(chars[pos + 1].base)) {
        onset = "gi";
        ++pos;
    }

    if (!is_valid_onset(onset)) {
        return false;
    }

    // Extract vowel nucleus
    size_t vowel_start = pos;
    int syllable_tone = 0;
    while (pos < chars.size() && is_vowel_base(chars[pos].base)) {
        if (chars[pos].tone != 0) {
            syllable_tone = chars[pos].tone;
        }
        ++pos;
    }
    size_t vowel_len = pos - vowel_start;
    if (vowel_len == 0 || vowel_len > 3) {
        return false;
    }
    if (vowel_len >= 2 && chars[vowel_start].base == 'u' && chars[vowel_start].mark == 0 &&
        chars[vowel_start + 1].base == 'o' && chars[vowel_start + 1].mark == 0) {
        // Bare "uo" can become "uô" or "ươ" while typing.
        return false;
    }

    // Extract coda (final consonant)
    std::string coda;
    while (pos < chars.size()) {
        if (is_vowel_base(chars[pos].base) || chars[pos].mark != 0 || chars[pos].tone != 0) {
            return false;
        }
        coda.push_back(chars[pos].base);
        ++pos;
    }

    if (!is_valid_coda(coda)) {
        return false;
    }

    // Checked syllables (c, ch, p, t) can only have sac (1) or nang (5)
    if (coda == "c" || coda == "ch" || coda == "p" || coda == "t") {
        if (syllable_tone != 1 && syllable_tone != 5) {
            return false;
        }
    }

    return true;
}

} // namespace unikey
