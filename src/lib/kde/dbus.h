#ifndef ADDON_SRC_KDE_DBUS_H
#define ADDON_SRC_KDE_DBUS_H

#include <systemd/sd-bus.h>

#ifdef __cplusplus
extern "C" {
#endif

int read_string_variant(const char **out, sd_bus_message *m);
int read_double_variant(double *out, sd_bus_message *m);
int read_bool_variant(int *out, sd_bus_message *m);

#ifdef __cplusplus
}
#endif
#endif
