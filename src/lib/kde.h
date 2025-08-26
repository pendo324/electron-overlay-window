#ifndef ADDON_SRC_KDE_H
#define ADDON_SRC_KDE_H

#include <node_api.h>

#ifdef __cplusplus
extern "C" {
#endif

__attribute__((visibility("default"))) void kde_start_hook(char *target_window_title,
                                                           void *overlay_window_id);
__attribute__((visibility("default"))) void kde_activate_overlay();
__attribute__((visibility("default"))) void kde_focus_target();
__attribute__((visibility("default"))) void kde_cleanup();
__attribute__((visibility("default"))) void kde_set_window_position();

#ifdef __cplusplus
}
#endif
#endif
