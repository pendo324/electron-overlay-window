#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "posix.h"
#include "overlay_window.h"
#include "kde.h"
#include "x11.h"

#define WAYLAND_SESSION "wayland"
#define KDE_DESKTOP "KDE"

ow_start_hook_t ow_start_hook;
ow_activate_overlay_t ow_activate_overlay;
ow_focus_target_t ow_focus_target;
ow_cleanup_t ow_cleanup;

WindowingSystem setup_posix() {
  printf("setting up POSIX?\n");
  const char *session_type = getenv("XDG_SESSION_TYPE");
  const char *current_desktop = getenv("XDG_CURRENT_DESKTOP");

  if (session_type && current_desktop && strcmp(session_type, WAYLAND_SESSION) == 0 &&
      strcmp(session_type, KDE_DESKTOP)) {
      printf("Detected KDE\n");
      // use kde.c
      ow_start_hook = &kde_start_hook;
      ow_activate_overlay = &kde_activate_overlay;
      ow_focus_target = &kde_focus_target;
      ow_cleanup = &kde_cleanup;
      return KDE;
  } else {
      printf("Falling back to x11.c\n");
      // fallback to x11.c
      ow_start_hook = &x11_start_hook;
      ow_activate_overlay = &x11_activate_overlay;
      ow_focus_target = &x11_focus_target;
      ow_cleanup = &x11_cleanup;
      return X11;
  }
}

#ifdef __cplusplus
}
#endif
