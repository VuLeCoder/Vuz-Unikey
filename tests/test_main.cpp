#include "core/charset_converter.h"
#include "core/vietnamese_engine.h"

#include <cassert>
#include <iostream>
#include <string>

using namespace unikey;

#define CHECK_EQ(actual, expected) do { \
    auto a_ = (actual); \
    auto e_ = (expected); \
    if (a_ != e_) { \
        std::cerr << "FAIL at line " << __LINE__ << ": got [" << a_ << "], expected [" << e_ << "]\n"; \
        std::abort(); \
    } \
} while (0)

namespace {

// Simulate Direct Mode typing into a virtual text buffer using backspace_count + commit_text!
std::string simulate_direct_typing(VietnameseEngine& engine, const std::string& keys) {
    std::u32string screen_buf;
    for (char ch : keys) {
        auto upd = engine.process_key(ch);
        if (!upd.handled) {
            screen_buf.push_back(static_cast<char32_t>(static_cast<unsigned char>(ch)));
            continue;
        }
        if (engine.config().output_mode == OutputMode::DirectHybrid &&
            engine.config().charset == Charset::Unicode) {
            CHECK_EQ(upd.replaced_utf8, CharsetConverter::u32_to_utf8(
                screen_buf.substr(screen_buf.size() - upd.backspace_count)));
        }
        for (int i = 0; i < upd.backspace_count; ++i) {
            assert(!screen_buf.empty() && "Backspace count exceeded buffer size!");
            screen_buf.pop_back();
        }
        std::u32string commit_u32 = CharsetConverter::utf8_to_u32(upd.commit_text);
        screen_buf += commit_u32;
    }
    return CharsetConverter::u32_to_utf8(screen_buf);
}

void test_telex_basic() {
    VietnameseEngine eng;
    UnikeyConfig cfg;
    cfg.input_method = InputMethod::Telex;
    cfg.modern_tone = true;
    eng.set_config(cfg);

    CHECK_EQ(simulate_direct_typing(eng, "vieetj "), "việt ");
    CHECK_EQ(simulate_direct_typing(eng, "Tieets kieemj Quyx "), "Tiết kiệm Quỹ ");
    CHECK_EQ(simulate_direct_typing(eng, "truowngf "), "trường ");
    CHECK_EQ(simulate_direct_typing(eng, "dduowcj "), "được ");
    CHECK_EQ(simulate_direct_typing(eng, "quawn "), "quăn ");
    CHECK_EQ(simulate_direct_typing(eng, "gias "), "giá ");
    CHECK_EQ(simulate_direct_typing(eng, "gis "), "gí ");
    CHECK_EQ(simulate_direct_typing(eng, "hoaf "), "hoà ");
    CHECK_EQ(simulate_direct_typing(eng, "thuyr "), "thuỷ ");
    CHECK_EQ(simulate_direct_typing(eng, "w "), "ư ");
    std::cout << "[PASS] test_telex_basic\n";
}

void test_telex_classic_tone_and_undo() {
    VietnameseEngine eng;
    UnikeyConfig cfg;
    cfg.input_method = InputMethod::Telex;
    cfg.modern_tone = false; // Place the tone on the first vowel in oa and uy.
    eng.set_config(cfg);

    assert(simulate_direct_typing(eng, "hoaf ") == "hòa ");
    assert(simulate_direct_typing(eng, "tuys ") == "túy ");

    // Double-key undo
    assert(simulate_direct_typing(eng, "aaa ") == "aa ");
    assert(simulate_direct_typing(eng, "ddd ") == "dd ");
    assert(simulate_direct_typing(eng, "ass ") == "as ");
    assert(simulate_direct_typing(eng, "ww ") == "w ");
    assert(simulate_direct_typing(eng, "WW ") == "W ");
    assert(simulate_direct_typing(eng, "www ") == "ww ");
    std::cout << "[PASS] test_telex_classic_tone_and_undo\n";
}

void test_vni_and_viqr() {
    VietnameseEngine eng;
    UnikeyConfig cfg;
    cfg.input_method = InputMethod::Vni;
    eng.set_config(cfg);

    assert(simulate_direct_typing(eng, "vie65t ") == "việt ");
    assert(simulate_direct_typing(eng, "d9u7o75c ") == "được ");
    assert(simulate_direct_typing(eng, "tru7o72ng ") == "trường ");

    cfg.input_method = InputMethod::Viqr;
    eng.set_config(cfg);
    assert(simulate_direct_typing(eng, "vie^t. ") == "việt ");
    assert(simulate_direct_typing(eng, "ddo+i` ") == "đời ");
    std::cout << "[PASS] test_vni_and_viqr\n";
}

void test_auto_restore_and_macros() {
    VietnameseEngine eng;
    UnikeyConfig cfg;
    cfg.input_method = InputMethod::Telex;
    cfg.spell_check = true;
    cfg.auto_restore_non_vn = true;
    cfg.macro_enabled = true;
    eng.set_config(cfg);
    eng.set_macros({{"dc", "được"}, {"vn", "Việt Nam"}});

    // Non-Vietnamese English words restored automatically at word boundary
    assert(simulate_direct_typing(eng, "windows ") == "windows ");
    assert(simulate_direct_typing(eng, "linux ") == "linux ");
    assert(simulate_direct_typing(eng, "struct ") == "struct ");

    // Macro expansion
    assert(simulate_direct_typing(eng, "dc ") == "được ");
    assert(simulate_direct_typing(eng, "vn ") == "Việt Nam ");
    CHECK_EQ(simulate_direct_typing(eng, "dc, vn\n"), "được, Việt Nam\n");
    cfg.macro_enabled = false;
    eng.set_config(cfg);
    CHECK_EQ(simulate_direct_typing(eng, "dc vn "), "dc vn ");

    cfg.free_tone = false;
    eng.set_config(cfg);
    CHECK_EQ(simulate_direct_typing(eng, "banf bafn "), "banf bàn ");
    cfg.free_tone = true;
    eng.set_config(cfg);
    CHECK_EQ(simulate_direct_typing(eng, "banf "), "bàn ");

    cfg.spell_check = false;
    eng.set_config(cfg);
    CHECK_EQ(simulate_direct_typing(eng, "clear "), "clẻa ");
    cfg.spell_check = true;
    cfg.auto_restore_non_vn = false;
    eng.set_config(cfg);
    CHECK_EQ(simulate_direct_typing(eng, "clear "), "clẻa ");
    std::cout << "[PASS] test_auto_restore_and_macros\n";
}

void test_backspace_handling() {
    VietnameseEngine eng;
    UnikeyConfig cfg;
    cfg.input_method = InputMethod::Telex;
    eng.set_config(cfg);

    std::u32string buf;
    for (char ch : std::string("vieetj")) {
        auto u = eng.process_key(ch);
        for (int i = 0; i < u.backspace_count; ++i) buf.pop_back();
        buf += CharsetConverter::utf8_to_u32(u.commit_text);
    }
    assert(CharsetConverter::u32_to_utf8(buf) == "việt");

    // User presses BackSpace -> deletes 't', engine pops 't' -> "việ"
    auto bs = eng.process_backspace();
    assert(bs.handled);
    buf.pop_back();
    assert(CharsetConverter::u32_to_utf8(buf) == "việ");
    assert(eng.current_word_utf8() == "việ");

    // User types 'c' -> "việc"
    auto u2 = eng.process_key('c');
    for (int i = 0; i < u2.backspace_count; ++i) buf.pop_back();
    buf += CharsetConverter::utf8_to_u32(u2.commit_text);
    assert(CharsetConverter::u32_to_utf8(buf) == "việc");
    std::cout << "[PASS] test_backspace_handling\n";
}

void test_telex_live_english() {
    VietnameseEngine eng;

    CHECK_EQ(simulate_direct_typing(eng, "passsword errror "), "password error ");
    for (const auto& [key, expected] : std::initializer_list<std::pair<char, const char*>>{
             {'p', "p"}, {'a', "pa"}, {'s', "pá"}, {'s', "pas"}, {'s', "pass"}}) {
        CHECK_EQ(eng.process_key(key).preedit_text, expected);
    }
    eng.reset();
    for (const std::string word : {"y", "yo", "you", "your", "Your", "YOUR", "yours", "yourself", "are"}) {
        CHECK_EQ(simulate_direct_typing(eng, word), word);
        CHECK_EQ(eng.process_key(' ').preedit_text, word + " ");
    }
    CHECK_EQ(simulate_direct_typing(eng, "yeeus khuyeens quyeets giuwax ddi eeu "),
             "yếu khuyến quyết giữa đi êu ");

    for (const std::string word : {"clear", "CLEAR", "codex", "rename", "hogr",
                                   "screen", "code", "readme", "editor", "folder",
                                   "server", "word", "work", "windows", "linux",
                                   "struct", "hello", "world", "debug"}) {
        eng.reset();
        CHECK_EQ(simulate_direct_typing(eng, word), word);
    }

    eng.reset();
    CHECK_EQ(simulate_direct_typing(eng, "codex rename hogr cursor or"), "codex rename hogr cursor ỏ");
    eng.reset();
    CHECK_EQ(simulate_direct_typing(eng, "quas gias muoons nuowcs tieengs ngoaif"),
             "quá giá muốn nước tiếng ngoài");

    eng.reset();
    CHECK_EQ(simulate_direct_typing(eng, "ork"), "ork");
    CHECK_EQ(eng.process_backspace().backspace_count, 1);
    CHECK_EQ(eng.process_backspace().backspace_count, 1);
    CHECK_EQ(eng.process_key('r').commit_text, "ỏ");

    eng.reset();
    UnikeyConfig cfg;
    cfg.auto_restore_non_vn = false;
    eng.set_config(cfg);
    CHECK_EQ(simulate_direct_typing(eng, "clear"), "clẻa");
}

void test_charset_converter() {
    CHECK_EQ(CharsetConverter::from_utf8("Việt", Charset::Unicode), "Việt");
    CHECK_EQ(CharsetConverter::from_utf8("đ", Charset::Tcvn3), "\xAE");
    CHECK_EQ(CharsetConverter::from_utf8("đ", Charset::VniWindows), "\xF1");
    CHECK_EQ(CharsetConverter::from_utf8("ế", Charset::UnicodeComposed), "e\u0302\u0301");
    std::cout << "[PASS] test_charset_converter\n";
}

} // namespace

int main() {
    test_telex_basic();
    test_telex_classic_tone_and_undo();
    test_vni_and_viqr();
    test_auto_restore_and_macros();
    test_telex_live_english();
    test_backspace_handling();
    test_charset_converter();
    std::cout << "All Unikey Ubuntu tests passed!\n";
    return 0;
}
