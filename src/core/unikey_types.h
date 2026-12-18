#pragma once

#include <string>
#include <unordered_map>

namespace unikey {

enum class InputMethod {
    Telex = 0,
    Vni = 1,
    Viqr = 2
};

enum class Charset {
    Unicode = 0,
    Tcvn3 = 1,
    VniWindows = 2,
    UnicodeComposed = 3
};

enum class OutputMode {
    DirectHybrid = 0,    // Zero-underline: uinput (Wayland/X11) -> XTest (X11) -> ForwardKey
    SurroundingText = 1, // Zero-underline: IBus delete_surrounding_text + commit_text
    ForwardKey = 2,      // Zero-underline: IBus forward_key_event(BackSpace) + commit_text
    Preedit = 3          // Traditional IBus preedit buffer (with underline)
};

enum class ToggleHotkey {
    CtrlShift = 0,
    AltZ = 1
};

struct UnikeyConfig {
    bool enabled = true;
    InputMethod input_method = InputMethod::Telex;
    Charset charset = Charset::Unicode;
    OutputMode output_mode = OutputMode::DirectHybrid;
    ToggleHotkey toggle_hotkey = ToggleHotkey::CtrlShift;

    bool modern_tone = true;          // oa, oe, uy -> oà, oé, uý (false) vs òa, óe, úy (true)
    bool free_tone = true;            // Allow placing tone/mark anywhere in the word
    bool spell_check = true;          // Validate Vietnamese syllable structure
    bool auto_restore_non_vn = true;  // Restore raw ASCII keystrokes if not valid Vietnamese
    bool macro_enabled = true;        // Enable shorthand macro expansion
    int backspace_delay_us = 2500;    // Small sync delay (2.5ms) after simulated BackSpace

    std::unordered_map<std::string, OutputMode> app_output_modes;
};

struct EngineUpdate {
    bool handled = false;
    int backspace_count = 0;   // Number of Unicode codepoints to delete before cursor
    std::string commit_text;   // Text to commit (already converted to target Charset)
    std::string preedit_text;  // Full current word (used only in Preedit mode)
    bool word_finished = false;
};

} // namespace unikey
