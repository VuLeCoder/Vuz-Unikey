#include "unikey_ibus_engine.h"

#include "core/config_manager.h"
#include "core/vietnamese_engine.h"
#include "platform/key_sender.h"

#include <chrono>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

struct EngineState {
    unikey::VietnameseEngine engine;
    unikey::UnikeyConfig config;
    unikey::KeySender key_sender;

    int pending_synthetic_bs = 0;
    std::chrono::steady_clock::time_point last_synthetic_bs_time;

    std::string pending_commit_text;
    bool pending_enter_after_commit = false;
    guint pending_commit_timer_id = 0;
    std::vector<guint> queued_keyvals;

    bool ctrl_shift_pressed = false;
    bool other_key_during_ctrl_shift = false;

    IBusPropList* prop_list = nullptr;
};

std::vector<IBusEngine*> g_active_engines;

void launch_gui(const char* arg) {
    GError* err = nullptr;
    const char* argv[] = {"unikey-ubuntu-gui", arg, nullptr};
    g_spawn_async(nullptr, const_cast<gchar**>(argv), nullptr,
                  G_SPAWN_SEARCH_PATH, nullptr, nullptr, nullptr, &err);
    if (err) {
        g_error_free(err);
    }
}

} // namespace

struct _IBusUnikeyEngine {
    IBusEngine parent;
    EngineState* state;
};

struct _IBusUnikeyEngineClass {
    IBusEngineClass parent;
};

typedef struct _IBusUnikeyEngine IBusUnikeyEngine;
typedef struct _IBusUnikeyEngineClass IBusUnikeyEngineClass;

G_DEFINE_TYPE(IBusUnikeyEngine, ibus_unikey_engine, IBUS_TYPE_ENGINE)

static void update_properties_ui(IBusUnikeyEngine* self) {
    EngineState* st = self->state;
    if (!st || !st->prop_list) return;

    IBusText* label = ibus_text_new_from_string(st->config.enabled ? "V" : "E");
    IBusText* tooltip = ibus_text_new_from_string(
        st->config.enabled ? "Unikey Ubuntu: Tiếng Việt" : "Unikey Ubuntu: Tiếng Anh");

    IBusProperty* toggle_prop = ibus_prop_list_get(st->prop_list, 0);
    if (toggle_prop) {
        ibus_property_set_label(toggle_prop, label);
        ibus_property_set_tooltip(toggle_prop, tooltip);
        ibus_property_set_state(toggle_prop,
                                st->config.enabled ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED);
        ibus_engine_update_property(IBUS_ENGINE(self), toggle_prop);
    }
}

static void build_properties(IBusUnikeyEngine* self) {
    EngineState* st = self->state;
    if (st->prop_list) {
        g_object_unref(st->prop_list);
    }
    st->prop_list = ibus_prop_list_new();
    g_object_ref_sink(st->prop_list);

    // 1. Toggle Vietnamese/English
    IBusProperty* toggle_prop = ibus_property_new(
        "unikey.toggle",
        PROP_TYPE_TOGGLE,
        ibus_text_new_from_string(st->config.enabled ? "V" : "E"),
        nullptr,
        ibus_text_new_from_string("Bật/Tắt Tiếng Việt (Ctrl+Shift / Alt+Z)"),
        TRUE, TRUE,
        st->config.enabled ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED,
        nullptr);
    ibus_prop_list_append(st->prop_list, toggle_prop);

    // 2. Input Method submenu
    IBusPropList* im_menu = ibus_prop_list_new();
    struct { const char* key; const char* label; unikey::InputMethod im; } ims[] = {
        {"unikey.im.telex", "Telex", unikey::InputMethod::Telex},
        {"unikey.im.vni", "VNI", unikey::InputMethod::Vni},
        {"unikey.im.viqr", "VIQR", unikey::InputMethod::Viqr},
    };
    for (const auto& item : ims) {
        ibus_prop_list_append(im_menu, ibus_property_new(
            item.key, PROP_TYPE_RADIO, ibus_text_new_from_string(item.label),
            nullptr, nullptr, TRUE, TRUE,
            st->config.input_method == item.im ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED,
            nullptr));
    }
    ibus_prop_list_append(st->prop_list, ibus_property_new(
        "unikey.im", PROP_TYPE_MENU, ibus_text_new_from_string("Kiểu gõ"),
        nullptr, nullptr, TRUE, TRUE, PROP_STATE_UNCHECKED, im_menu));

    // 3. Output Mode submenu (Direct No-Underline vs Preedit)
    IBusPropList* mode_menu = ibus_prop_list_new();
    struct { const char* key; const char* label; unikey::OutputMode m; } modes[] = {
        {"unikey.mode.hybrid", "Trực tiếp - Không gạch chân (Hybrid)", unikey::OutputMode::DirectHybrid},
        {"unikey.mode.surrounding", "IBus Surrounding Text (Không gạch chân)", unikey::OutputMode::SurroundingText},
        {"unikey.mode.forward", "IBus Forward Key (Không gạch chân)", unikey::OutputMode::ForwardKey},
        {"unikey.mode.preedit", "Preedit (Có gạch chân)", unikey::OutputMode::Preedit},
    };
    for (const auto& item : modes) {
        ibus_prop_list_append(mode_menu, ibus_property_new(
            item.key, PROP_TYPE_RADIO, ibus_text_new_from_string(item.label),
            nullptr, nullptr, TRUE, TRUE,
            st->config.output_mode == item.m ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED,
            nullptr));
    }
    ibus_prop_list_append(st->prop_list, ibus_property_new(
        "unikey.mode", PROP_TYPE_MENU, ibus_text_new_from_string("Chế độ gõ"),
        nullptr, nullptr, TRUE, TRUE, PROP_STATE_UNCHECKED, mode_menu));

    // 4. Toolkit & Settings
    ibus_prop_list_append(st->prop_list, ibus_property_new(
        "unikey.toolkit", PROP_TYPE_NORMAL,
        ibus_text_new_from_string("Công cụ chuyển mã (Ctrl+Shift+F6)"),
        nullptr, nullptr, TRUE, TRUE, PROP_STATE_UNCHECKED, nullptr));

    ibus_prop_list_append(st->prop_list, ibus_property_new(
        "unikey.settings", PROP_TYPE_NORMAL,
        ibus_text_new_from_string("Bảng điều khiển Unikey..."),
        nullptr, nullptr, TRUE, TRUE, PROP_STATE_UNCHECKED, nullptr));
}

static void reload_engine_config(IBusUnikeyEngine* self) {
    EngineState* st = self->state;
    if (!st) return;
    st->config = unikey::ConfigManager::load_config();
    st->engine.set_config(st->config);
    st->engine.set_macros(unikey::ConfigManager::load_macros());
    st->engine.reset();
    build_properties(self);
    ibus_engine_register_properties(IBUS_ENGINE(self), st->prop_list);
    update_properties_ui(self);
}

void ibus_unikey_reload_all(void) {
    for (IBusEngine* eng : g_active_engines) {
        reload_engine_config(reinterpret_cast<IBusUnikeyEngine*>(eng));
    }
}

static void ibus_unikey_engine_init(IBusUnikeyEngine* self) {
    self->state = new EngineState();
    self->state->key_sender.init();
    self->state->config = unikey::ConfigManager::load_config();
    self->state->engine.set_config(self->state->config);
    self->state->engine.set_macros(unikey::ConfigManager::load_macros());
    build_properties(self);
    g_active_engines.push_back(IBUS_ENGINE(self));
}

static void ibus_unikey_engine_destroy(IBusObject* obj) {
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(obj);
    for (auto it = g_active_engines.begin(); it != g_active_engines.end(); ++it) {
        if (*it == IBUS_ENGINE(self)) {
            g_active_engines.erase(it);
            break;
        }
    }
    if (self->state) {
        if (self->state->pending_commit_timer_id != 0) {
            g_source_remove(self->state->pending_commit_timer_id);
            self->state->pending_commit_timer_id = 0;
        }
        if (self->state->prop_list) {
            g_object_unref(self->state->prop_list);
        }
        delete self->state;
        self->state = nullptr;
    }
    IBUS_OBJECT_CLASS(ibus_unikey_engine_parent_class)->destroy(obj);
}

static void ibus_unikey_engine_enable(IBusEngine* engine) {
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(engine);
    ibus_engine_register_properties(engine, self->state->prop_list);
    update_properties_ui(self);
    IBUS_ENGINE_CLASS(ibus_unikey_engine_parent_class)->enable(engine);
}

static void cancel_pending_commit(EngineState* st) {
    if (st->pending_commit_timer_id != 0) {
        g_source_remove(st->pending_commit_timer_id);
        st->pending_commit_timer_id = 0;
    }
    st->pending_synthetic_bs = 0;
    st->pending_commit_text.clear();
    st->pending_enter_after_commit = false;
    st->queued_keyvals.clear();
}

static void ibus_unikey_engine_focus_in(IBusEngine* engine) {
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(engine);
    cancel_pending_commit(self->state);
    self->state->engine.reset();
    ibus_engine_register_properties(engine, self->state->prop_list);
    update_properties_ui(self);
    IBUS_ENGINE_CLASS(ibus_unikey_engine_parent_class)->focus_in(engine);
}

static void ibus_unikey_engine_focus_out(IBusEngine* engine) {
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(engine);
    cancel_pending_commit(self->state);
    if (self->state->config.output_mode == unikey::OutputMode::Preedit) {
        std::string cur = self->state->engine.current_word_utf8();
        if (!cur.empty()) {
            ibus_engine_commit_text(engine, ibus_text_new_from_string(cur.c_str()));
            ibus_engine_hide_preedit_text(engine);
        }
    }
    self->state->engine.reset();
    IBUS_ENGINE_CLASS(ibus_unikey_engine_parent_class)->focus_out(engine);
}

static void ibus_unikey_engine_reset(IBusEngine* engine) {
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(engine);
    cancel_pending_commit(self->state);
    self->state->engine.reset();
    if (self->state->config.output_mode == unikey::OutputMode::Preedit) {
        ibus_engine_hide_preedit_text(engine);
    }
    IBUS_ENGINE_CLASS(ibus_unikey_engine_parent_class)->reset(engine);
}

static void toggle_vietnamese(IBusUnikeyEngine* self) {
    EngineState* st = self->state;
    st->config.enabled = !st->config.enabled;
    st->engine.set_config(st->config);
    st->engine.reset();
    if (st->config.output_mode == unikey::OutputMode::Preedit) {
        ibus_engine_hide_preedit_text(IBUS_ENGINE(self));
    }
    unikey::ConfigManager::save_config(st->config);
    update_properties_ui(self);
}

static gboolean process_engine_keyval(IBusUnikeyEngine* self, guint keyval);
static gboolean on_pending_commit_timeout(gpointer user_data);

static void flush_pending_commit(IBusUnikeyEngine* self) {
    EngineState* st = self->state;
    if (!st) return;

    if (st->pending_commit_timer_id != 0) {
        g_source_remove(st->pending_commit_timer_id);
        st->pending_commit_timer_id = 0;
    }
    st->pending_synthetic_bs = 0;

    IBusEngine* engine = IBUS_ENGINE(self);
    if (!st->pending_commit_text.empty()) {
        ibus_engine_commit_text(engine, ibus_text_new_from_string(st->pending_commit_text.c_str()));
        st->pending_commit_text.clear();
    }
    if (st->pending_enter_after_commit) {
        st->pending_enter_after_commit = false;
        ibus_engine_forward_key_event(engine, IBUS_KEY_Return, 28, 0);
        ibus_engine_forward_key_event(engine, IBUS_KEY_Return, 28, IBUS_RELEASE_MASK);
    }

    while (!st->queued_keyvals.empty()) {
        guint next_kv = st->queued_keyvals.front();
        st->queued_keyvals.erase(st->queued_keyvals.begin());
        if (next_kv == IBUS_KEY_BackSpace) {
            auto upd = st->engine.process_backspace();
            if (!upd.handled || st->config.output_mode != unikey::OutputMode::Preedit) {
                ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, 0);
                ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, IBUS_RELEASE_MASK);
            } else if (upd.preedit_text.empty()) {
                ibus_engine_hide_preedit_text(engine);
            } else {
                IBusText* txt = ibus_text_new_from_string(upd.preedit_text.c_str());
                ibus_text_append_attribute(txt, IBUS_ATTR_TYPE_UNDERLINE,
                                           IBUS_ATTR_UNDERLINE_SINGLE, 0, -1);
                ibus_engine_update_preedit_text(engine, txt, g_utf8_strlen(upd.preedit_text.c_str(), -1), TRUE);
            }
            continue;
        }
        gboolean handled = process_engine_keyval(self, next_kv);
        if (!handled) {
            ibus_engine_forward_key_event(engine, next_kv, 0, 0);
            ibus_engine_forward_key_event(engine, next_kv, 0, IBUS_RELEASE_MASK);
        }
        if (st->pending_synthetic_bs > 0 || !st->pending_commit_text.empty()) {
            break;
        }
    }
}

static gboolean on_pending_commit_timeout(gpointer user_data) {
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(user_data);
    if (!self->state) return G_SOURCE_REMOVE;
    self->state->pending_commit_timer_id = 0;
    flush_pending_commit(self);
    return G_SOURCE_REMOVE;
}

static void schedule_external_backspaces(IBusUnikeyEngine* self,
                                         int bs_count,
                                         const std::string& commit_text,
                                         bool enter_after) {
    EngineState* st = self->state;
    IBusEngine* engine = IBUS_ENGINE(self);

    st->pending_synthetic_bs += bs_count;
    st->last_synthetic_bs_time = std::chrono::steady_clock::now();
    st->pending_commit_text = commit_text;
    st->pending_enter_after_commit = enter_after;

    // Send BackSpaces without blocking process_key_event; commit_text will be
    // sent right after the synthetic BackSpaces pass through process_key_event.
    st->key_sender.send_backspaces(engine, bs_count, st->config.output_mode, 0);

    if (st->pending_commit_timer_id != 0) {
        g_source_remove(st->pending_commit_timer_id);
    }
    // Safety fallback timeout (60ms) in case any synthetic BackSpace is dropped
    st->pending_commit_timer_id = g_timeout_add(60, on_pending_commit_timeout, self);
}

static gboolean process_engine_keyval(IBusUnikeyEngine* self, guint keyval) {
    IBusEngine* engine = IBUS_ENGINE(self);
    EngineState* st = self->state;

    // Handle Enter / Space / Printable ASCII
    char ascii_ch = 0;
    if (keyval == IBUS_KEY_space) {
        ascii_ch = ' ';
    } else if (keyval == IBUS_KEY_Return || keyval == IBUS_KEY_KP_Enter) {
        auto upd = st->engine.process_key('\n');
        if (st->config.output_mode == unikey::OutputMode::Preedit) {
            if (upd.handled && !upd.preedit_text.empty()) {
                std::string without_nl = upd.preedit_text.substr(0, upd.preedit_text.size() - 1);
                ibus_engine_commit_text(engine, ibus_text_new_from_string(without_nl.c_str()));
                ibus_engine_hide_preedit_text(engine);
            }
            return FALSE;
        }
        if (upd.handled && upd.backspace_count > 0) {
            std::string without_nl = upd.commit_text;
            if (!without_nl.empty() && without_nl.back() == '\n') without_nl.pop_back();
            bool uses_external = (st->config.output_mode == unikey::OutputMode::DirectHybrid) &&
                                 (st->key_sender.is_uinput_available() || st->key_sender.is_xtest_available());
            if (uses_external) {
                schedule_external_backspaces(self, upd.backspace_count, without_nl, true);
                return TRUE;
            }
            st->key_sender.send_backspaces(engine, upd.backspace_count,
                                           st->config.output_mode, st->config.backspace_delay_us);
            if (!without_nl.empty()) {
                ibus_engine_commit_text(engine, ibus_text_new_from_string(without_nl.c_str()));
            }
        }
        return FALSE;
    } else if (keyval >= 0x20 && keyval <= 0x7E) {
        ascii_ch = static_cast<char>(keyval);
    } else {
        if (st->config.output_mode == unikey::OutputMode::Preedit) {
            std::string cur = st->engine.current_word_utf8();
            if (!cur.empty()) {
                ibus_engine_commit_text(engine, ibus_text_new_from_string(cur.c_str()));
                ibus_engine_hide_preedit_text(engine);
            }
        }
        st->engine.reset();
        return FALSE;
    }

    auto upd = st->engine.process_key(ascii_ch);
    if (!upd.handled) {
        return FALSE;
    }

    // Preedit mode (has underline)
    if (st->config.output_mode == unikey::OutputMode::Preedit) {
        if (upd.word_finished) {
            ibus_engine_commit_text(engine, ibus_text_new_from_string(upd.preedit_text.c_str()));
            ibus_engine_hide_preedit_text(engine);
        } else {
            IBusText* txt = ibus_text_new_from_string(upd.preedit_text.c_str());
            ibus_text_append_attribute(txt, IBUS_ATTR_TYPE_UNDERLINE,
                                       IBUS_ATTR_UNDERLINE_SINGLE, 0, -1);
            ibus_engine_update_preedit_text(engine, txt,
                                            g_utf8_strlen(upd.preedit_text.c_str(), -1), TRUE);
        }
        return TRUE;
    }

    // Direct Mode (Zero underline!)
    if (upd.backspace_count > 0) {
        bool uses_external = (st->config.output_mode == unikey::OutputMode::DirectHybrid) &&
                             (st->key_sender.is_uinput_available() || st->key_sender.is_xtest_available());
        if (uses_external) {
            schedule_external_backspaces(self, upd.backspace_count, upd.commit_text, false);
            return TRUE;
        }
        st->key_sender.send_backspaces(engine, upd.backspace_count,
                                       st->config.output_mode, st->config.backspace_delay_us);
    }

    if (!upd.commit_text.empty()) {
        ibus_engine_commit_text(engine, ibus_text_new_from_string(upd.commit_text.c_str()));
    }
    return TRUE;
}

static gboolean ibus_unikey_engine_process_key_event(IBusEngine* engine,
                                                     guint keyval,
                                                     guint keycode,
                                                     guint state) {
    (void)keycode;
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(engine);
    EngineState* st = self->state;

    bool is_release = (state & IBUS_RELEASE_MASK) != 0;
    bool has_ctrl = (state & IBUS_CONTROL_MASK) != 0;
    bool has_alt = (state & IBUS_MOD1_MASK) != 0;
    bool has_super = (state & IBUS_SUPER_MASK) != 0;
    bool has_shift = (state & IBUS_SHIFT_MASK) != 0;

    // 1. Handle Ctrl+Shift+F6 -> Launch Unikey Toolkit
    if (!is_release && has_ctrl && has_shift && keyval == IBUS_KEY_F6) {
        launch_gui("--toolkit");
        return TRUE;
    }

    // 2. Handle Ctrl+Shift toggle (press and release without other keys)
    if (st->config.toggle_hotkey == unikey::ToggleHotkey::CtrlShift) {
        bool is_ctrl_key = (keyval == IBUS_KEY_Control_L || keyval == IBUS_KEY_Control_R);
        bool is_shift_key = (keyval == IBUS_KEY_Shift_L || keyval == IBUS_KEY_Shift_R);

        if (!is_release) {
            if ((is_ctrl_key && has_shift) || (is_shift_key && has_ctrl)) {
                st->ctrl_shift_pressed = true;
                st->other_key_during_ctrl_shift = false;
            } else if (st->ctrl_shift_pressed && !is_ctrl_key && !is_shift_key) {
                st->other_key_during_ctrl_shift = true;
            }
        } else {
            if (st->ctrl_shift_pressed && (is_ctrl_key || is_shift_key)) {
                if (!st->other_key_during_ctrl_shift) {
                    toggle_vietnamese(self);
                }
                st->ctrl_shift_pressed = false;
                st->other_key_during_ctrl_shift = false;
            }
        }
    }

    // 3. Handle Alt+Z toggle
    if (!is_release && st->config.toggle_hotkey == unikey::ToggleHotkey::AltZ &&
        has_alt && !has_ctrl && (keyval == IBUS_KEY_z || keyval == IBUS_KEY_Z)) {
        toggle_vietnamese(self);
        return TRUE;
    }

    if (is_release) {
        return FALSE;
    }

    // Ignore key events with Ctrl/Alt/Super modifiers
    if (has_ctrl || has_alt || has_super) {
        cancel_pending_commit(st);
        st->engine.reset();
        return FALSE;
    }

    // 4. Handle synthetic BackSpace feedback loop from XTest/uinput
    if (keyval == IBUS_KEY_BackSpace && st->pending_synthetic_bs > 0) {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - st->last_synthetic_bs_time).count();
        if (elapsed < 250) {
            st->pending_synthetic_bs--;
            if (st->pending_synthetic_bs == 0 &&
                (!st->pending_commit_text.empty() || st->pending_enter_after_commit)) {
                if (st->pending_commit_timer_id != 0) {
                    g_source_remove(st->pending_commit_timer_id);
                }
                guint delay_ms = static_cast<guint>(
                    std::max(2, st->config.backspace_delay_us / 1000));
                st->pending_commit_timer_id =
                    g_timeout_add(delay_ms, on_pending_commit_timeout, self);
            }
            return FALSE; // Pass synthetic BackSpace straight to application
        }
        st->pending_synthetic_bs = 0;
    }

    if (!st->config.enabled) {
        return FALSE;
    }

    // If synthetic BackSpaces / commit are still in flight, queue printable/BS keys in order
    if (st->pending_synthetic_bs > 0 || !st->pending_commit_text.empty() ||
        st->pending_enter_after_commit) {
        if (keyval == IBUS_KEY_BackSpace || keyval == IBUS_KEY_space ||
            keyval == IBUS_KEY_Return || keyval == IBUS_KEY_KP_Enter ||
            (keyval >= 0x20 && keyval <= 0x7E)) {
            st->queued_keyvals.push_back(keyval);
            return TRUE;
        }
        flush_pending_commit(self);
    }

    // 5. Handle user BackSpace
    if (keyval == IBUS_KEY_BackSpace) {
        auto upd = st->engine.process_backspace();
        if (!upd.handled) {
            return FALSE;
        }
        if (st->config.output_mode == unikey::OutputMode::Preedit) {
            if (upd.preedit_text.empty()) {
                ibus_engine_hide_preedit_text(engine);
            } else {
                IBusText* txt = ibus_text_new_from_string(upd.preedit_text.c_str());
                ibus_text_append_attribute(txt, IBUS_ATTR_TYPE_UNDERLINE,
                                           IBUS_ATTR_UNDERLINE_SINGLE, 0, -1);
                ibus_engine_update_preedit_text(engine, txt, g_utf8_strlen(upd.preedit_text.c_str(), -1), TRUE);
            }
            return TRUE;
        }
        // In Direct Mode, let the real BackSpace pass through to delete 1 char in the app!
        return FALSE;
    }

    return process_engine_keyval(self, keyval);
}

static void ibus_unikey_engine_property_activate(IBusEngine* engine,
                                                 const gchar* prop_name,
                                                 guint prop_state) {
    (void)prop_state;
    IBusUnikeyEngine* self = reinterpret_cast<IBusUnikeyEngine*>(engine);
    EngineState* st = self->state;
    std::string name(prop_name ? prop_name : "");

    if (name == "unikey.toggle") {
        toggle_vietnamese(self);
    } else if (name == "unikey.im.telex") {
        st->config.input_method = unikey::InputMethod::Telex;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.im.vni") {
        st->config.input_method = unikey::InputMethod::Vni;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.im.viqr") {
        st->config.input_method = unikey::InputMethod::Viqr;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.mode.hybrid") {
        st->config.output_mode = unikey::OutputMode::DirectHybrid;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.mode.surrounding") {
        st->config.output_mode = unikey::OutputMode::SurroundingText;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.mode.forward") {
        st->config.output_mode = unikey::OutputMode::ForwardKey;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.mode.preedit") {
        st->config.output_mode = unikey::OutputMode::Preedit;
        st->engine.set_config(st->config);
        unikey::ConfigManager::save_config(st->config);
    } else if (name == "unikey.toolkit") {
        launch_gui("--toolkit");
    } else if (name == "unikey.settings") {
        launch_gui("--settings");
    }
}

static void ibus_unikey_engine_class_init(IBusUnikeyEngineClass* klass) {
    IBusObjectClass* ibus_object_class = IBUS_OBJECT_CLASS(klass);
    IBusEngineClass* engine_class = IBUS_ENGINE_CLASS(klass);

    ibus_object_class->destroy = ibus_unikey_engine_destroy;
    engine_class->process_key_event = ibus_unikey_engine_process_key_event;
    engine_class->focus_in = ibus_unikey_engine_focus_in;
    engine_class->focus_out = ibus_unikey_engine_focus_out;
    engine_class->reset = ibus_unikey_engine_reset;
    engine_class->enable = ibus_unikey_engine_enable;
    engine_class->property_activate = ibus_unikey_engine_property_activate;
}
