#include "settings_window.h"
#include <gtk/gtk.h>

int main(int argc, char* argv[]) {
    gtk_init(&argc, &argv);

    GtkWidget* win = unikey::create_settings_window();
    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
