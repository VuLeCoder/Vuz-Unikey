#pragma once

#include <ibus.h>

G_BEGIN_DECLS

#define IBUS_TYPE_UNIKEY_ENGINE (ibus_unikey_engine_get_type())

GType ibus_unikey_engine_get_type(void);

// Reload configuration and macros for all active engine instances
void ibus_unikey_reload_all(void);

G_END_DECLS
