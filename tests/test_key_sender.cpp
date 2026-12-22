#include "platform/key_sender.h"
#include "core/vietnamese_engine.h"
#include <cstdlib>

// Mock the IBus client without injecting keys into the desktop.
static IBusText* surrounding;
static guint cursor = 4, anchor = 4;
static int deletes, forwards;
static guint expected_count;

void ibus_engine_get_surrounding_text(IBusEngine*, IBusText** text, guint* pos, guint* sel) {
    *text = surrounding;
    *pos = cursor;
    *sel = anchor;
}

void ibus_engine_delete_surrounding_text(IBusEngine*, gint offset, guint count) {
    if (offset != -static_cast<int>(count) || count != expected_count) std::abort();
    ++deletes;
}

void ibus_engine_forward_key_event(IBusEngine*, guint key, guint, guint) {
    if (key != IBUS_KEY_BackSpace) std::abort();
    ++forwards;
}

int main() {
    ibus_init();
    IBusEngine client{};
    client.client_capabilities = IBUS_CAP_SURROUNDING_TEXT;
    surrounding = ibus_text_new_from_string("viêt sau");
    unikey::KeySender sender;
    unikey::EngineUpdate edit;
    edit.backspace_count = 2;
    edit.replaced_utf8 = "êt";
    auto check = [&](bool direct, unikey::OutputMode mode = unikey::OutputMode::DirectHybrid) {
        deletes = forwards = 0;
        expected_count = edit.backspace_count;
        if (sender.send_backspaces(&client, mode, edit) ||
            deletes != (direct ? 1 : 0) || forwards != (direct ? 0 : 2 * edit.backspace_count))
            std::abort();
    };
    check(true);
    anchor = 2;
    check(false);
    anchor = cursor = 99;
    check(false);
    anchor = cursor = 4;
    edit.replaced_utf8 = "et";
    check(false);
    edit.replaced_utf8 = "êt";
    client.client_capabilities = 0;
    check(false);
    g_object_unref(surrounding);

    client.client_capabilities = IBUS_CAP_SURROUNDING_TEXT;
    surrounding = ibus_text_new_from_string("");
    anchor = cursor = 0;
    edit.backspace_count = 1;
    edit.replaced_utf8 = "e";
    check(false, unikey::OutputMode::SurroundingText);
    g_object_unref(surrounding);

    surrounding = ibus_text_new_from_string("e");
    anchor = cursor = 1;
    check(true, unikey::OutputMode::SurroundingText);
    g_object_unref(surrounding);

    client.client_capabilities = IBUS_CAP_SURROUNDING_TEXT;
    surrounding = ibus_text_new_from_string("pa");
    anchor = cursor = 2;
    edit.backspace_count = 1;
    edit.replaced_utf8 = "a";
    edit.commit_text = "á";
    edit.preedit_text = "pá";
    check(true);
    g_object_unref(surrounding);

    // The client has echoed the deletion, but not the new accented vowel.
    surrounding = ibus_text_new_from_string("p");
    anchor = cursor = 1;
    edit.replaced_utf8 = "á";
    edit.commit_text = "as";
    edit.preedit_text = "pas";
    check(true);
    check(false);
    g_object_unref(surrounding);

    // Exercise real Telex updates, including consecutive and multi-character edits.
    unikey::VietnameseEngine core;
    unikey::UnikeyConfig config;
    config.output_mode = unikey::OutputMode::SurroundingText;
    core.set_config(config);
    sender.reset_replacement();
    int replacements = 0;
    for (char key : std::string("ees vieetj")) {
        const auto before = core.current_word_utf8();
        edit = core.process_key(key);
        if (!edit.backspace_count) continue;
        surrounding = ibus_text_new_from_string(before.c_str());
        anchor = cursor = ibus_text_get_length(surrounding);
        check(true, config.output_mode);
        ++replacements;
        g_object_unref(surrounding);
    }
    if (replacements != 4) std::abort();
}
