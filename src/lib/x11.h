#ifndef ADDON_SRC_X11_H_
#define ADDON_SRC_X11_H_

#include <node_api.h>

#ifdef __cplusplus
extern "C" {
#endif

__attribute__((visibility("default"))) void x11_start_hook(char* target_window_title,
                                                           void* overlay_window_id);
__attribute__((visibility("default"))) void x11_activate_overlay();
__attribute__((visibility("default"))) void x11_focus_target();
__attribute__((visibility("default"))) void x11_cleanup();

#ifdef __cplusplus
}
#endif
#endif
