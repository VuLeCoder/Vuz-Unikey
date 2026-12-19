#include "core/config_manager.h"
#include "core/vietnamese_engine.h"
#include "surrounding_guard.h"

#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/surroundingtext.h>
#include <fcitx/text.h>
#include <fcitx-utils/key.h>

#include <exception>
#include <stdexcept>
#include <string>

namespace {

using unikey::Charset;
using unikey::OutputMode;

enum class Mode { Idle, Direct, Preedit, PassThrough };

struct ContextState : fcitx::InputContextProperty {
    unikey::VietnameseEngine engine;
    unikey::UnikeyConfig config;
    Mode mode = Mode::Idle;
    bool directFailed = false;

    void reload() {
        config = {};
        engine.reset();
        engine.set_macros({});
        mode = Mode::Idle;
        directFailed = false;
        // A broken user config must not terminate the Fcitx daemon.
        try {
            config = unikey::ConfigManager::load_config();
            engine.set_macros(unikey::ConfigManager::load_macros());
        } catch (const std::exception&) {
            config = {};
        }
        // Fcitx commitString expects UTF-8, not legacy TCVN3/VNI bytes.
        if (config.charset != Charset::UnicodeComposed) config.charset = Charset::Unicode;
        engine.set_config(config);
    }

    void clearWord() {
        engine.reset();
        mode = Mode::Idle;
    }
};

bool usableSurrounding(const fcitx::InputContext& ic) {
    const auto& text = ic.surroundingText();
    return ic.capabilityFlags().test(fcitx::CapabilityFlag::SurroundingText) &&
           text.isValid() && text.cursor() == text.anchor();
}

bool matches(const fcitx::InputContext& ic, const std::string& expected) {
    const auto& text = ic.surroundingText();
    return usableSurrounding(ic) &&
           unikey::fcitx_backend::matches_before_cursor(
               text.text(), text.cursor(), text.anchor(), expected);
}

void clearPreedit(fcitx::InputContext& ic) {
    ic.inputPanel().setClientPreedit(fcitx::Text());
    ic.updatePreedit();
}

void showPreedit(fcitx::InputContext& ic, const std::string& word) {
    fcitx::Text text(word, fcitx::TextFormatFlag::Underline);
    // Fcitx's preedit cursor is a byte offset.
    text.setCursor(static_cast<int>(word.size()));
    ic.inputPanel().setClientPreedit(text);
    ic.updatePreedit();
}

std::string withoutNewline(std::string value) {
    if (!value.empty() && value.back() == '\n') value.pop_back();
    return value;
}

// Finish a buffered word before passing a navigation key or shortcut through.
void finishPreedit(fcitx::InputContext& ic, ContextState& state) {
    const auto update = state.engine.process_key('\n');
    clearPreedit(ic);
    if (update.handled) {
        auto text = withoutNewline(update.preedit_text);
        if (!text.empty()) ic.commitString(text);
    }
    state.clearWord();
}

class VuzEngine final : public fcitx::InputMethodEngineV2 {
public:
    explicit VuzEngine(fcitx::Instance& instance) {
        if (!instance.inputContextManager().registerProperty("vuzUnikeyState", &factory_)) {
            throw std::runtime_error("Cannot register Vuz Unikey input context");
        }
    }

    void activate(const fcitx::InputMethodEntry&, fcitx::InputContextEvent& event) override {
        event.inputContext()->propertyFor(&factory_)->reload();
    }

    void reset(const fcitx::InputMethodEntry&, fcitx::InputContextEvent& event) override {
        auto& ic = *event.inputContext();
        auto& state = *ic.propertyFor(&factory_);
        if (state.mode == Mode::Preedit) clearPreedit(ic);
        state.clearWord();
    }

    void deactivate(const fcitx::InputMethodEntry& entry, fcitx::InputContextEvent& event) override {
        auto& ic = *event.inputContext();
        auto& state = *ic.propertyFor(&factory_);
        // Fcitx handles committing client preedit on focus loss itself.
        if (state.mode == Mode::Preedit && event.type() != fcitx::EventType::InputContextFocusOut) {
            finishPreedit(ic, state);
        } else {
            reset(entry, event);
        }
    }

    void keyEvent(const fcitx::InputMethodEntry&, fcitx::KeyEvent& event) override {
        if (event.isRelease()) return;
        auto& ic = *event.inputContext();
        auto& state = *ic.propertyFor(&factory_);
        const auto key = event.key();
        const auto sym = key.sym();

        if (ic.capabilityFlags().testAny(fcitx::CapabilityFlag::PasswordOrSensitive)) {
            if (state.mode == Mode::Preedit) clearPreedit(ic);
            state.clearWord();
            return;
        }
        if (key.isModifier()) return;

        const auto modifiers = key.states();
        if (modifiers.testAny(fcitx::KeyStates(fcitx::KeyState::Ctrl) | fcitx::KeyState::Alt |
                              fcitx::KeyState::Super | fcitx::KeyState::Super2 |
                              fcitx::KeyState::Hyper | fcitx::KeyState::Hyper2 |
                              fcitx::KeyState::Meta)) {
            if (state.mode == Mode::Preedit) finishPreedit(ic, state);
            else state.clearWord();
            return;
        }

        if (sym == FcitxKey_Escape) {
            if (state.mode == Mode::Preedit) {
                clearPreedit(ic);
                event.filterAndAccept();
            }
            state.clearWord();
            return;
        }

        if (sym == FcitxKey_BackSpace) {
            if (state.mode == Mode::Preedit) {
                auto update = state.engine.process_backspace();
                if (update.handled) {
                    showPreedit(ic, update.preedit_text);
                    if (update.preedit_text.empty()) state.clearWord();
                    event.filterAndAccept();
                }
            } else {
                // Let the client perform a normal deletion. Discard our old
                // word rather than risk a stale surrounding-text replacement.
                state.clearWord();
            }
            return;
        }

        const bool enter = sym == FcitxKey_Return || sym == FcitxKey_KP_Enter;
        const bool printable = sym >= 0x20 && sym <= 0x7e;
        if (!printable && !enter) {
            if (state.mode == Mode::Preedit) finishPreedit(ic, state);
            else state.clearWord();
            return;
        }
        if (state.mode == Mode::Idle && enter) return;

        if (state.mode == Mode::Idle) {
            chooseMode(ic, state);
        }
        if (state.mode == Mode::PassThrough) {
            if (enter || sym == FcitxKey_space || (printable &&
                !((sym >= 'a' && sym <= 'z') || (sym >= 'A' && sym <= 'Z') ||
                  (sym >= '0' && sym <= '9')))) state.clearWord();
            return;
        }

        const auto before = state.engine.current_word_utf8();
        auto update = state.engine.process_key(enter ? '\n' : static_cast<char>(sym));
        if (!update.handled) {
            state.clearWord();
            return;
        }

        if (state.mode == Mode::Preedit) {
            if (update.word_finished) {
                clearPreedit(ic);
                auto text = enter ? withoutNewline(update.preedit_text) : update.preedit_text;
                if (!text.empty()) ic.commitString(text);
                state.clearWord();
            } else {
                showPreedit(ic, update.preedit_text);
            }
            if (!enter) event.filterAndAccept();
            return;
        }

        // Direct mode never injects Backspace. Only delete text whose complete
        // word and expected suffix match the client's current cursor snapshot.
        if (update.backspace_count > 0 &&
            (!matches(ic, before) || !matches(ic, update.replaced_utf8))) {
            // A stale snapshot is safer to abandon than to delete unrelated
            // text. Pass this original key through; use preedit on later words.
            state.clearWord();
            state.directFailed = true;
            state.mode = update.word_finished ? Mode::Idle : Mode::PassThrough;
            return;
        }
        if (update.backspace_count > 0)
            ic.deleteSurroundingText(-update.backspace_count,
                                     static_cast<unsigned int>(update.backspace_count));
        auto text = enter ? withoutNewline(update.commit_text) : update.commit_text;
        if (!text.empty()) ic.commitString(text);
        if (update.word_finished) state.clearWord();
        if (!enter) event.filterAndAccept();
    }

private:
    void chooseMode(fcitx::InputContext& ic, ContextState& state) {
        auto config = state.config;
        const bool directRequested = config.output_mode == OutputMode::DirectHybrid ||
                                     config.output_mode == OutputMode::SurroundingText;
        if (directRequested && config.charset == Charset::Unicode &&
            !state.directFailed && usableSurrounding(ic)) {
            state.mode = Mode::Direct;
            // Core emits replaced_utf8 only for Unicode DirectHybrid.
            config.output_mode = OutputMode::DirectHybrid;
        } else if (ic.capabilityFlags().test(fcitx::CapabilityFlag::Preedit) &&
                   ic.isPreeditEnabled()) {
            state.mode = Mode::Preedit;
            config.output_mode = OutputMode::Preedit;
        } else {
            state.mode = Mode::PassThrough;
        }
        state.engine.set_config(config);
    }

    fcitx::SimpleInputContextPropertyFactory<ContextState> factory_;
};

class VuzFactory final : public fcitx::AddonFactory {
public:
    fcitx::AddonInstance* create(fcitx::AddonManager* manager) override {
        return new VuzEngine(*manager->instance());
    }
};

} // namespace

FCITX_ADDON_FACTORY(VuzFactory)
