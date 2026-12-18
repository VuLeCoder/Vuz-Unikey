#include "unikey_ibus_engine.h"

#include <cstring>
#include <glib-unix.h>
#include <ibus.h>
#include <iostream>

static IBusBus* g_bus = nullptr;
static IBusFactory* g_factory = nullptr;

static gboolean on_sigusr1(gpointer user_data) {
    (void)user_data;
    ibus_unikey_reload_all();
    return G_SOURCE_CONTINUE;
}

static void on_ibus_disconnected(IBusBus* bus, gpointer user_data) {
    (void)bus;
    (void)user_data;
    ibus_quit();
}

int main(int argc, char* argv[]) {
    bool ibus_exec = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--ibus") == 0) {
            ibus_exec = true;
        }
    }

    ibus_init();
    g_bus = ibus_bus_new();
    if (!ibus_bus_is_connected(g_bus)) {
        std::cerr << "Cannot connect to IBus daemon.\n";
        return 1;
    }

    g_signal_connect(g_bus, "disconnected", G_CALLBACK(on_ibus_disconnected), nullptr);

    g_factory = ibus_factory_new(ibus_bus_get_connection(g_bus));
    ibus_factory_add_engine(g_factory, "unikey-ubuntu", IBUS_TYPE_UNIKEY_ENGINE);

    if (ibus_exec) {
        ibus_bus_request_name(g_bus, "org.freedesktop.IBus.UnikeyUbuntu", 0);
    } else {
        IBusComponent* component = ibus_component_new(
            "org.freedesktop.IBus.UnikeyUbuntu",
            "Unikey Ubuntu",
            "0.1.0",
            "MIT",
            "Unikey Ubuntu",
            "https://github.com/unikey-ubuntu",
            "",
            "unikey-ubuntu");
        ibus_component_add_engine(component,
            ibus_engine_desc_new(
                "unikey-ubuntu",
                "Unikey Ubuntu (Direct No-Underline)",
                "Vietnamese Input Method like Unikey Windows",
                "vi",
                "MIT",
                "Unikey Ubuntu",
                "",
                "us"));
        ibus_bus_register_component(g_bus, component);
    }

    g_unix_signal_add(SIGUSR1, on_sigusr1, nullptr);

    ibus_main();

    if (g_factory) g_object_unref(g_factory);
    if (g_bus) g_object_unref(g_bus);
    return 0;
}
