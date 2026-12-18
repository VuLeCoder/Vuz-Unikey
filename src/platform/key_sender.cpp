#include "key_sender.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>

namespace unikey {

KeySender::KeySender() = default;

KeySender::~KeySender() {
    if (uinput_fd_ >= 0) {
        ioctl(uinput_fd_, UI_DEV_DESTROY);
        close(uinput_fd_);
        uinput_fd_ = -1;
    }
    if (x11_display_) {
        XCloseDisplay(static_cast<Display*>(x11_display_));
        x11_display_ = nullptr;
    }
}

void KeySender::init() {
    const char* session = std::getenv("XDG_SESSION_TYPE");
    const char* wayland_disp = std::getenv("WAYLAND_DISPLAY");
    is_wayland_ = (session && std::strcmp(session, "wayland") == 0) ||
                  (wayland_disp && wayland_disp[0] != '\0');

    init_uinput();
    init_xtest();
}

bool KeySender::init_uinput() {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        return false;
    }

    if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, KEY_BACKSPACE) < 0) {
        close(fd);
        return false;
    }

    struct uinput_setup usetup;
    std::memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_USB;
    usetup.id.vendor = 0x1234;
    usetup.id.product = 0x5678;
    std::snprintf(usetup.name, sizeof(usetup.name), "Unikey-Ubuntu Virtual Keyboard");

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 ||
        ioctl(fd, UI_DEV_CREATE) < 0) {
        close(fd);
        return false;
    }

    uinput_fd_ = fd;
    return true;
}

bool KeySender::init_xtest() {
    const char* disp_env = std::getenv("DISPLAY");
    if (!disp_env || disp_env[0] == '\0') {
        return false;
    }

    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        return false;
    }

    int event_base = 0, error_base = 0, major = 0, minor = 0;
    if (!XTestQueryExtension(dpy, &event_base, &error_base, &major, &minor)) {
        XCloseDisplay(dpy);
        return false;
    }

    KeyCode kc = XKeysymToKeycode(dpy, XK_BackSpace);
    if (kc == 0) {
        XCloseDisplay(dpy);
        return false;
    }

    x11_display_ = dpy;
    x11_bs_keycode_ = static_cast<unsigned int>(kc);
    return true;
}

bool KeySender::send_uinput_backspaces(int count) {
    if (uinput_fd_ < 0 || count <= 0) return false;

    auto emit = [&](uint16_t type, uint16_t code, int32_t val) -> bool {
        struct input_event ie;
        std::memset(&ie, 0, sizeof(ie));
        ie.type = type;
        ie.code = code;
        ie.value = val;
        return write(uinput_fd_, &ie, sizeof(ie)) == sizeof(ie);
    };

    for (int i = 0; i < count; ++i) {
        if (!emit(EV_KEY, KEY_BACKSPACE, 1)) return false;
        if (!emit(EV_SYN, SYN_REPORT, 0)) return false;
        if (!emit(EV_KEY, KEY_BACKSPACE, 0)) return false;
        if (!emit(EV_SYN, SYN_REPORT, 0)) return false;
    }
    return true;
}

bool KeySender::send_xtest_backspaces(int count) {
    if (!x11_display_ || x11_bs_keycode_ == 0 || count <= 0) return false;

    Display* dpy = static_cast<Display*>(x11_display_);
    KeyCode kc = static_cast<KeyCode>(x11_bs_keycode_);

    for (int i = 0; i < count; ++i) {
        XTestFakeKeyEvent(dpy, kc, True, CurrentTime);
        XTestFakeKeyEvent(dpy, kc, False, CurrentTime);
    }
    XSync(dpy, False);
    return true;
}

bool KeySender::send_backspaces(IBusEngine* engine, int count, OutputMode mode, int delay_us) {
    if (count <= 0) return true;

    if (mode == OutputMode::Preedit) {
        return false;
    }

    if (mode == OutputMode::SurroundingText) {
        ibus_engine_delete_surrounding_text(engine, -count, static_cast<guint>(count));
        return true;
    }

    if (mode == OutputMode::ForwardKey) {
        for (int i = 0; i < count; ++i) {
            ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, 0);
            ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, IBUS_RELEASE_MASK);
        }
        if (delay_us > 0) usleep(static_cast<useconds_t>(delay_us));
        return true;
    }

    // OutputMode::DirectHybrid:
    // On Wayland: prefer uinput -> fallback ForwardKey
    // On X11: prefer XTest -> uinput -> ForwardKey
    bool sent = false;
    if (is_wayland_) {
        if (is_uinput_available()) {
            sent = send_uinput_backspaces(count);
        } else if (is_xtest_available()) {
            // Note: XTest only works for XWayland windows on Wayland,
            // so ForwardKey is safer if uinput is unavailable on Wayland
            sent = false;
        }
    } else {
        if (is_xtest_available()) {
            sent = send_xtest_backspaces(count);
        } else if (is_uinput_available()) {
            sent = send_uinput_backspaces(count);
        }
    }

    if (!sent) {
        for (int i = 0; i < count; ++i) {
            ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, 0);
            ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, IBUS_RELEASE_MASK);
        }
    }

    if (delay_us > 0) {
        usleep(static_cast<useconds_t>(delay_us));
    }
    return true;
}

std::string KeySender::active_backend_name(OutputMode mode) const {
    if (mode == OutputMode::Preedit) return "Preedit (Có gạch chân)";
    if (mode == OutputMode::SurroundingText) return "IBus SurroundingText";
    if (mode == OutputMode::ForwardKey) return "IBus ForwardKey";

    if (is_wayland_) {
        if (is_uinput_available()) return "Direct Hybrid (Wayland uinput)";
        return "Direct Hybrid (Wayland ForwardKey fallback)";
    }
    if (is_xtest_available()) return "Direct Hybrid (X11 XTest)";
    if (is_uinput_available()) return "Direct Hybrid (uinput)";
    return "Direct Hybrid (IBus ForwardKey fallback)";
}

} // namespace unikey
