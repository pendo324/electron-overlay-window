#include "kde.h"

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <systemd/sd-bus.h>
#include <unistd.h>
#include <xcb/xcb.h>

#include "kde/dbus.h"
#include "kde/kwin_scripts.h"
#include "overlay_window.h"

// TODO: keep track of all prior versions, and clean them all up on startup
// TODO: trap exit signals and cleanup KWin scripts

struct ow_target_window {
  char *title;
  xcb_window_t window_id;
  bool is_focused;
  bool is_destroyed;
  bool is_fullscreen;
};

struct ow_overlay_window {
  xcb_window_t window_id;
};

static xcb_window_t active_window = XCB_WINDOW_NONE;

static struct ow_target_window target_info = {
    .title = NULL,
    .window_id = XCB_WINDOW_NONE,
    .is_focused = false,
    .is_destroyed = false,
    .is_fullscreen = false  // initial state of *overlay* window
};

static struct ow_overlay_window overlay_info = {.window_id = XCB_WINDOW_NONE};

typedef struct Object {
  char *name;
  uint32_t number;
} Object;

sd_bus *bus = NULL;

Object object = {.number = 666};

char init_script_name[256] = "";
char init_tmpfile_name[PATH_MAX] = "";

char with_overlay_script_name[256] = "";
char with_overlay_tmpfile_name[PATH_MAX] = "";

char *kde_overlay_window_title;
char *kde_overlay_window_id;

// good enough string hash from https://stackoverflow.com/a/107657
unsigned int hash(const char *s) {
  unsigned int hash = 0;
  while (*s) {
    hash = hash * 101 + *s++;
  }
  return hash;
}

void generate_kwin_script(char *out, const char *name, const char *target_window_title) {
  size_t listener_script_t = strlen(LISTENER_SCRIPT_TEMPLATE);

  if (snprintf(out, listener_script_t + strlen(name) + strlen(target_window_title) * 2,
               LISTENER_SCRIPT_TEMPLATE, "", name, target_window_title, target_window_title) < 0) {
    fprintf(stderr, "failed to concat %s with %s\n", LISTENER_SCRIPT_TEMPLATE, name);
    exit(-1);
  }
}

void generate_kwin_script_with_overlay_name(char *out, const char *name,
                                            const char *target_window_title,
                                            const char *overlay_title) {
  size_t listener_script_t = strlen(LISTENER_SCRIPT_TEMPLATE);

  if (snprintf(out,
               listener_script_t + strlen(name) + strlen(overlay_title) +
                   strlen(target_window_title) * 2,
               LISTENER_SCRIPT_TEMPLATE, overlay_title, name, target_window_title,
               target_window_title) < 0) {
    fprintf(stderr, "failed to concat %s with %s\n", LISTENER_SCRIPT_TEMPLATE, name);
    exit(-1);
  }
}

static int setup_kwin(char *target_window_title) {
  char path[PATH_MAX];
  ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);

  if (len != -1) {
    path[len] = '\0';
  } else {
    perror("readlink");
    return EXIT_FAILURE;
  }

  unsigned int path_hash = hash(path);
  snprintf(init_script_name, sizeof(init_script_name), "%u-%s", path_hash, LISTENER_SCRIPT_VERSION);

  char script[2048] = "";
  generate_kwin_script(script, init_script_name, target_window_title);
  create_and_run_script(&init_tmpfile_name, init_script_name, script, bus);
  return 0;
}

static int setup_kwin_with_overlay_name(char *target_window_title) {
  char path[PATH_MAX];
  ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);

  if (len != -1) {
    path[len] = '\0';
  } else {
    perror("readlink");
    return EXIT_FAILURE;
  }

  unsigned int path_hash = hash(path);
  snprintf(with_overlay_script_name, sizeof(with_overlay_script_name), "%u-with-overlay-%s", path_hash,
           LISTENER_SCRIPT_VERSION);

  char script[2048] = "";
  char overlay_name[2048] = "";
  snprintf(overlay_name, sizeof(overlay_name), "var overlayWindowTitle = '%s';",
           kde_overlay_window_title);

  generate_kwin_script_with_overlay_name(script, with_overlay_script_name, target_window_title,
                                         overlay_name);
  create_and_run_script(&with_overlay_tmpfile_name, with_overlay_script_name, script, bus);
  return 0;
}

static int run_oneshot_script(char *oneshot_script, char *name_part) {
  char path[PATH_MAX];
  ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);

  if (len != -1) {
    path[len] = '\0';
  } else {
    perror("readlink");
    return EXIT_FAILURE;
  }

  unsigned int path_hash = hash(path);
  char oneshot_script_name[PATH_MAX];
  snprintf(oneshot_script_name, sizeof(oneshot_script_name), "%u-%s-%s", path_hash, name_part,
           LISTENER_SCRIPT_VERSION);

  char oneshot_tmpfile_name[PATH_MAX] = "";
  create_and_run_script(&oneshot_tmpfile_name, oneshot_script_name, oneshot_script, bus);
  unload_kwin_script(oneshot_script_name, bus);
  cleanup_kwin(oneshot_tmpfile_name);
}

static int run_get_overlay_window_id_script(char *overlay_window_name) {
  char script[2048];
  if (snprintf(script,
               strlen(overlay_window_name) + strlen(GET_OVERLAY_WINDOW_ID_SCRIPT_TEMPLATE) * 2,
               GET_OVERLAY_WINDOW_ID_SCRIPT_TEMPLATE, overlay_window_name) < 0) {
    fprintf(stderr, "failed to concat %s with %s\n", GET_OVERLAY_WINDOW_ID_SCRIPT_TEMPLATE,
            overlay_window_name);
    exit(-1);
  }

  run_oneshot_script(script, "overlay-window-id");
  return 0;
}

static int run_focus_target_script(char *overlay_window_name) {
  char script[2048];
  if (snprintf(script, strlen(overlay_window_name) + strlen(ACTIVATE_WINDOW_SCRIPT_TEMPLATE) * 2,
               GET_OVERLAY_WINDOW_ID_SCRIPT_TEMPLATE, overlay_window_name) < 0) {
    fprintf(stderr, "failed to concat %s with %s\n", ACTIVATE_WINDOW_SCRIPT_TEMPLATE,
            overlay_window_name);
    exit(-1);
  }

  run_oneshot_script(script, "focus-overlay-window");
  return 0;
}

static int run_set_overlay_props_script(char *overlay_window_name) {
  char script[2048];
  if (snprintf(script, strlen(overlay_window_name) + strlen(UPDATE_OVERLAY_PROPS_SCRIPT_TEMPLATE) * 2,
               UPDATE_OVERLAY_PROPS_SCRIPT_TEMPLATE, overlay_window_name) < 0) {
    fprintf(stderr, "failed to concat %s with %s\n", UPDATE_OVERLAY_PROPS_SCRIPT_TEMPLATE,
            overlay_window_name);
    exit(-1);
  }

  run_oneshot_script(script, "set-overlay-window-props");
  return 0;
}

bool initialized = false;
struct ow_window_bounds prev_bounds = {0};
bool prev_fullscreen;
bool prev_closed;
static int dbus_handler(sd_bus_message *m, void *userdata, sd_bus_error *error) {
  int r;
  const char *s;
  const char *received_name, *resource_class, *window_id;
  // we need use doubles to recieve width and height, and then cast to appropriate types
  // to avoid this bug: https://bugs.kde.org/show_bug.cgi?id=486024
  double posx, posy, w, h;
  int32_t x, y;
  uint32_t width, height;
  int fullscreen, closed, focused;

  r = sd_bus_message_enter_container(m, 'a', "v");
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_read() failed: %s\n", strerror(-r));
    return -1;
  }

  read_string_variant(&received_name, m);
  read_string_variant(&resource_class, m);
  read_string_variant(&window_id, m);
  read_double_variant(&w, m);
  read_double_variant(&h, m);
  read_double_variant(&posx, m);
  read_double_variant(&posy, m);
  read_bool_variant(&fullscreen, m);
  read_bool_variant(&closed, m);
  read_bool_variant(&focused, m);

  r = sd_bus_message_exit_container(m);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_exit_container() failed to exit array: %s\n", strerror(-r));
    return r;
  }
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_read() failed: %s\n", strerror(-r));
    if (sd_bus_error_is_set(error)) {
      fprintf(stderr, "D-Bus error: %s: %s\n", error->name, error->message);
      sd_bus_error_free(error);
    }
    return -1;
  }

  // sd_bus_message_unref(m);
  sd_bus_error_free(error);

  width = (uint32_t)w;
  height = (uint32_t)h;
  x = (int32_t)posx;
  y = (int32_t)posy;

  printf("Got called with value=(%s, %s, %s, %u, %u, %s, %d, %d, %s, %s)\n", received_name,
         resource_class, window_id, width, height, fullscreen ? "true" : "false", x, y,
         closed ? "true" : "false", focused ? "true" : "false");

  if (!initialized) {
    struct ow_event e = {.type = OW_ATTACH,
                         .data.attach = {.is_fullscreen = fullscreen,
                                         .bounds = {
                                             .x = posx,
                                             .y = posy,
                                             .width = width,
                                             .height = height,
                                         }}};
    ow_emit_event(&e);
    initialized = true;

    // get the electron overlay window's title
    char *overlay_window_title = get_overlay_window_title();
    kde_overlay_window_title = strndup(overlay_window_title, strlen(overlay_window_title));
    printf("overlay_window_title from kde.c: %s\n", kde_overlay_window_title);
    run_set_overlay_props_script(kde_overlay_window_title);
    unload_kwin_script(init_script_name, bus);
    setup_kwin_with_overlay_name(target_info.title);
  } else {
    if (fullscreen != prev_fullscreen) {
      struct ow_event e = {.type = OW_FULLSCREEN,
                           .data.fullscreen = {
                               .is_fullscreen = fullscreen,
                           }};
      ow_emit_event(&e);
    } else if (closed != prev_closed) {
      struct ow_event e = {.type = OW_DETACH};
      ow_emit_event(&e);
    } else if (!focused) {
      struct ow_event e = {.type = OW_BLUR};
      ow_emit_event(&e);
    } else if (posx == prev_bounds.x && posy == prev_bounds.y && height == prev_bounds.height &&
               width == prev_bounds.width && focused) {

      char *overlay_window_title = get_overlay_window_title();
      kde_overlay_window_title = strndup(overlay_window_title, strlen(overlay_window_title));
      printf("overlay_window_title from kde.c: %s\n", kde_overlay_window_title);
      run_set_overlay_props_script(kde_overlay_window_title);

      struct ow_event e = {.type = OW_FOCUS};
      ow_emit_event(&e);
    } else {
      struct ow_event e = {.type = OW_MOVERESIZE,
                           .data.moveresize = {.bounds = {
                                                   .x = x,
                                                   .y = y,
                                                   .width = width,
                                                   .height = height,
                                               }}};
      ow_emit_event(&e);
    }
  }

  prev_bounds.x = posx;
  prev_bounds.y = posy;
  prev_bounds.width = width;
  prev_bounds.height = height;
  prev_fullscreen = fullscreen;
  prev_closed = closed;

  // if (strcmp(script_name, received_name) != 0) {
  //   unload_kwin_script(received_name, bus);
  // }

  return 0;
}

static int get_overlay_window_id_handler(sd_bus_message *m, void *userdata, sd_bus_error *error) {
  int r;
  char *window_id;

  r = sd_bus_message_read(m, "s", &window_id);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_read() failed: %s\n", strerror(-r));
    return 0;
  }

  printf("Got called with value=(%s)\n", window_id);
  kde_overlay_window_id = window_id;

  return 0;
}

static const sd_bus_vtable vtable[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD_WITH_ARGS("WindowFocused3",
                            // SD_BUS_ARGS("s", script_version, "s", resourceClass, "s", id, "i",
                            // width, "i", height, "b",
                            //             fullscreen, "i", posx, "i", posy, "b", closed),
                            // SD_BUS_ARGS("a{gs}", strings, "a{gd}", ints, "a{gb}", bools),
                            SD_BUS_ARGS("av"), SD_BUS_NO_RESULT, dbus_handler,
                            SD_BUS_VTABLE_UNPRIVILEGED | SD_BUS_VTABLE_METHOD_NO_REPLY),
    SD_BUS_METHOD_WITH_ARGS("OverlayWindowId",
                            // SD_BUS_ARGS("s", script_version, "s", resourceClass, "s", id, "i",
                            // width, "i", height, "b",
                            //             fullscreen, "i", posx, "i", posy, "b", closed),
                            // SD_BUS_ARGS("a{gs}", strings, "a{gd}", ints, "a{gb}", bools),
                            SD_BUS_ARGS("s"), SD_BUS_NO_RESULT, get_overlay_window_id_handler,
                            SD_BUS_VTABLE_UNPRIVILEGED | SD_BUS_VTABLE_METHOD_NO_REPLY),
    SD_BUS_VTABLE_END};

static void hook_thread(void *data) {
  int r;
  sd_bus *bus = (sd_bus *)data;
  for (;;) {
    r = sd_bus_wait(bus, UINT64_MAX);
    if (r < 0) {
      fprintf(stderr, "sd_bus_wait() failed: %s\n", strerror(-r));
      return;
    }

    r = sd_bus_process(bus, NULL);
    if (r < 0) {
      fprintf(stderr, "sd_bus_process() failed: %s\n", strerror(-r));
      return;
    }
  }
}

void kde_start_hook(char *target_window_title, void *overlay_window_id) {
  // void ow_start_hook(char *target_window_title, void *overlay_window_id) {
  // printf("\noverlay_window_title: %s\n", overlay_window_title);
  target_info.title = target_window_title;
  if (overlay_window_id != NULL) {
    overlay_info.window_id = *((xcb_window_t *)overlay_window_id);
  }

  int r;

  sd_bus_default(&bus);

  object.name = strdup("name");
  if (!object.name) {
    fprintf(stderr, "OOM\n");
    return;
  }

  r = sd_bus_add_object_vtable(bus, NULL, "/PublishResourceOnActivate",
                               "org.pendo324.PublishResourceOnActivate2", vtable, &object);
  if (r < 0) {
    fprintf(stderr, "sd_bus_add_object_vtable() failed: %s\n", strerror(-r));
    return;
  }

  r = sd_bus_request_name(bus, "org.pendo324.PublishResourceOnActivate2", 0);
  if (r < 0) {
    fprintf(stderr, "sd_bus_request_name() failed: %s\n", strerror(-r));
    return;
  }

  setup_kwin(target_window_title);

  uv_thread_create(&hook_tid, hook_thread, (void *)bus);
  printf("listening to dbus requests while waiting exit signal...\n");
}

void kde_activate_overlay() {
  // noop
}

void kde_focus_target() {
  printf("\ninside focus_target\n");
  run_focus_target_script(target_info.title);
}

void kde_set_window_position() {}

void kde_cleanup() {
  int r = sd_bus_release_name(bus, "org.pendo324.PublishResourceOnActivate");
  if (r < 0) {
    fprintf(stderr, "sd_bus_release_name() failed: %s\n", strerror(-r));
    return;
  }

  free(object.name);

  if (strlen(init_script_name)) {
    unload_kwin_script(init_script_name, bus);
    cleanup_kwin(init_tmpfile_name);
  }

  if (strlen(with_overlay_script_name)) {
    unload_kwin_script(with_overlay_script_name, bus);
    cleanup_kwin(with_overlay_tmpfile_name);
  }
}