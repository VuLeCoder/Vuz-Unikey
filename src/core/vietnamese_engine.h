#pragma once

#include "unikey_types.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace unikey {

class VietnameseEngine {
public:
    VietnameseEngine();

    void set_config(const UnikeyConfig& config);
    const UnikeyConfig& config() const { return config_; }

    void set_macros(const std::unordered_map<std::string, std::string>& macros);
    const std::unordered_map<std::string, std::string>& macros() const { return macros_; }

    // Reset current word buffer (called on focus out, arrow keys, mouse click, etc.)
    void reset();

    // Process a printable ASCII character (e.g. 'a'..'z', 'A'..'Z', '0'..'9', punctuation)
    EngineUpdate process_key(char ch);

    // Process BackSpace key
    EngineUpdate process_backspace();

    // Current word in UTF-8 (Unicode)
    std::string current_word_utf8() const;

    // Check if a UTF-32 word is a valid Vietnamese syllable
    static bool is_valid_vietnamese_syllable(const std::u32string& word);

private:
    struct SyllableChar {
        char32_t base = 0;      // lowercase ASCII base: 'a'..'z'
        bool is_upper = false;
        int mark = 0;           // 0=none, 1=circumflex(^), 2=breve(u/a), 3=horn(o/u), 4=stroke(d)
        int tone = 0;           // 0=none, 1=sac, 2=huyen, 3=hoi, 4=nga, 5=nang
    };

    UnikeyConfig config_;
    std::unordered_map<std::string, std::string> macros_;

    std::string raw_keys_;
    std::u32string committed_u32_; // Current word in Unicode UTF-32
    bool restored_raw_ = false;    // True if current word was already restored to raw ASCII
    bool standalone_w_ = false;    // True if leading 'ư' was produced by standalone Telex 'w'

    // Convert between SyllableChar list and UTF-32
    std::u32string build_u32(const std::vector<SyllableChar>& chars) const;
    std::vector<SyllableChar> parse_u32(const std::u32string& u32) const;

    // Apply Telex/VNI/VIQR keystroke to current syllable
    static bool can_be_telex_syllable(const std::vector<SyllableChar>& chars);
    bool try_apply_key(std::vector<SyllableChar>& chars, char ch);
    bool try_apply_tone(std::vector<SyllableChar>& chars, int tone, char raw_ch);
    bool try_apply_mark(std::vector<SyllableChar>& chars, int target_kind, char raw_ch);
    bool try_apply_d_stroke(std::vector<SyllableChar>& chars);
    bool try_remove_tone(std::vector<SyllableChar>& chars);

    // Reposition tone on the right vowel nucleus according to modern_tone setting
    void reposition_tone(std::vector<SyllableChar>& chars) const;
    int find_tone_target_index(const std::vector<SyllableChar>& chars) const;

    // Compute minimal diff update from old_u32 to new_u32
    EngineUpdate make_diff_update(const std::u32string& old_u32,
                                  const std::u32string& new_u32,
                                  bool word_finished) const;

    // Helper for macro expansion
    bool try_expand_macro(std::u32string& out_u32) const;
};

} // namespace unikey
