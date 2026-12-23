#include "key_sender.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <utility>

#include <X11/Xatom.h>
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

void KeySender::refresh_focused_client() {
    webkit_gtk_ = false;
    vuz_myspace_ = false;
    if (is_wayland_ || !x11_display_) return;

    auto* display = static_cast<Display*>(x11_display_);
    Window window;
    int revert;
    XGetInputFocus(display, &window, &revert);
    if (window == None || window == PointerRoot) return;

    const Atom pid_atom = XInternAtom(display, "_NET_WM_PID", False);
    Atom type;
    int format;
    unsigned long count, remaining;
    unsigned char* data = nullptr;
    // The window may disappear between the focus and property requests.
    auto previous_handler = XSetErrorHandler([](Display*, XErrorEvent*) { return 0; });
    const int status = XGetWindowProperty(display, window, pid_atom, 0, 1, False,
                                          XA_CARDINAL, &type, &format, &count, &remaining, &data);
    XSetErrorHandler(previous_handler);
    unsigned long pid = 0;
    if (status == Success && type == XA_CARDINAL && format == 32 && count == 1 && data) {
        pid = *reinterpret_cast<unsigned long*>(data);
    }
    if (data) XFree(data);
    if (!pid) return;

    const std::string process_dir = "/proc/" + std::to_string(pid);
    std::ifstream comm(process_dir + "/comm");
    std::string process_name;
    vuz_myspace_ = std::getline(comm, process_name) && process_name == "vuz-myspace";

    // Check loaded libraries once per focus change, outside the keystroke path.
    std::ifstream maps(process_dir + "/maps");
    std::string line;
    while (std::getline(maps, line)) {
        if (line.find("/libwebkit2gtk-") != std::string::npos ||
            line.find("/libwebkitgtk-") != std::string::npos) {
            webkit_gtk_ = true;
            break;
        }
    }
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
    XFlush(dpy);
    return true;
}

bool KeySender::matches_surrounding(IBusEngine* engine, const EngineUpdate& update) {
    const auto previous_commit = std::move(last_replacement_);
    last_replacement_.clear();
    if (update.replaced_utf8.empty() ||
        !(engine->client_capabilities & IBUS_CAP_SURROUNDING_TEXT)) return false;

    IBusText* text = nullptr;
    guint cursor = 0, anchor = 0;
    ibus_engine_get_surrounding_text(engine, &text, &cursor, &anchor);
    const auto count = static_cast<guint>(update.backspace_count);
    if (!text || cursor != anchor || cursor > ibus_text_get_length(text)) return false;

    const char* begin = ibus_text_get_text(text);
    bool matches = cursor >= count && g_str_has_prefix(
        g_utf8_offset_to_pointer(begin, cursor - count), update.replaced_utf8.c_str());

    // IBus applies deletion to its cache before the client echoes the commit.
    // For pa -> pá -> pas the cache can still end at p on the second edit.
    if (!matches && cursor == replacement_start_ && previous_commit == update.replaced_utf8 &&
        !update.word_finished && update.preedit_text.size() > update.commit_text.size()) {
        const auto prefix_size = update.preedit_text.size() - update.commit_text.size();
        const char* end = g_utf8_offset_to_pointer(begin, cursor);
        matches = static_cast<size_t>(end - begin) >= prefix_size &&
                  std::memcmp(end - prefix_size, update.preedit_text.data(), prefix_size) == 0;
    } else if (matches) {
        replacement_start_ = cursor - count;
    }
    if (matches && !update.word_finished) last_replacement_ = update.commit_text;
    return matches;
}

bool KeySender::send_backspaces(IBusEngine* engine, OutputMode mode, const EngineUpdate& update) {
    const int count = update.backspace_count;
    if (count <= 0 || mode == OutputMode::Preedit) return false;

    // WebKitGTK can report matching surrounding text but ignore its deletion.
    // In Surrounding Text mode, limit the X11 workaround to Vuz MySpace.
    const bool prefer_xtest = (mode == OutputMode::DirectHybrid && webkit_gtk_) ||
                              (mode == OutputMode::SurroundingText && vuz_myspace_);
    if (prefer_xtest && send_xtest_backspaces(count)) {
        reset_replacement();
        return true;
    }

    // Some clients advertise surrounding text but do not provide the text to delete.
    const bool try_surrounding = mode == OutputMode::SurroundingText ||
                                 mode == OutputMode::DirectHybrid;
    if (try_surrounding && matches_surrounding(engine, update)) {
        ibus_engine_delete_surrounding_text(engine, -count, static_cast<guint>(count));
        return false;
    }

    if (try_surrounding) {
        if (!is_wayland_ && is_xtest_available()) {
            if (send_xtest_backspaces(count)) return true;
        } else if (is_uinput_available() && send_uinput_backspaces(count)) {
            return true;
        }
    }

    // ForwardKey and CommitText are ordered on the same IBus connection.
    for (int i = 0; i < count; ++i) {
        ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, 0);
        ibus_engine_forward_key_event(engine, IBUS_KEY_BackSpace, 14, IBUS_RELEASE_MASK);
    }
    return false;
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
