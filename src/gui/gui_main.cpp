#include "settings_window.h"
#include "toolkit_window.h"

#include <cstring>
#include <gtk/gtk.h>

int main(int argc, char* argv[]) {
    gtk_init(&argc, &argv);

    bool open_toolkit = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--toolkit") == 0) {
            open_toolkit = true;
        }
    }

    GtkWidget* win = open_toolkit
                         ? unikey::create_toolkit_window(true)
                         : unikey::create_settings_window();
    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
