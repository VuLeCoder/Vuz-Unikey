#pragma once

#include <gtk/gtk.h>

namespace unikey {

GtkWidget* create_toolkit_window(bool quit_on_close = false);

} // namespace unikey
