#pragma once

#include "core/unikey_types.h"
#include <ibus.h>
#include <string>

namespace unikey {

class KeySender {
public:
    KeySender();
    ~KeySender();

    KeySender(const KeySender&) = delete;
    KeySender& operator=(const KeySender&) = delete;

    // Initialize uinput and X11 XTest backends if available
    void init();
    void refresh_focused_client();
    void reset_replacement() { last_replacement_.clear(); }

    // True only when synthetic key events must return through process_key_event.
    bool send_backspaces(IBusEngine* engine, OutputMode mode, const EngineUpdate& update);

    bool is_uinput_available() const { return uinput_fd_ >= 0; }
    bool is_xtest_available() const { return x11_display_ != nullptr; }
    bool is_wayland_session() const { return is_wayland_; }

    std::string active_backend_name(OutputMode mode) const;

private:
    int uinput_fd_ = -1;
    void* x11_display_ = nullptr; // Display* (kept void* to avoid X11 header pollution)
    unsigned int x11_bs_keycode_ = 0;
    bool is_wayland_ = false;
    bool webkit_gtk_ = false;
    bool vuz_myspace_ = false;

    std::string last_replacement_;
    guint replacement_start_ = 0;
    bool matches_surrounding(IBusEngine* engine, const EngineUpdate& update);

    bool init_uinput();
    bool init_xtest();

    bool send_uinput_backspaces(int count);
    bool send_xtest_backspaces(int count);
};

} // namespace unikey
