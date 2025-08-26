#include "kwin_scripts.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <systemd/sd-bus.h>
#include <unistd.h>

int unload_kwin_script(char *unload_name, sd_bus *bus) {
  int r;
  _cleanup_(sd_bus_error_free) sd_bus_error error = SD_BUS_ERROR_NULL;
  _cleanup_(sd_bus_message_unrefp) sd_bus_message *reply = NULL;

  r = sd_bus_call_method(bus, KWIN_SCRIPTING_DBUS, "unloadScript", &error, &reply, "s",
                         unload_name);
  if (r < 0) {
    fprintf(stderr, "unloadScript call failed: %s\n", strerror(-r));
  }

  return 0;
}

void cleanup_kwin(char *template_path) {
  if (unlink(template_path) != 0) {
    fprintf(stderr, "failed to delete template file (%s): %s\n", template_path, strerror(errno));
  }
  fprintf(stdout, "deleted template file (%s)\n", template_path);
}

int create_and_run_script(char (*tmpfile_name)[PATH_MAX], char *script_name, char *script_contents,
                          sd_bus *bus) {
  int r;
  _cleanup_(sd_bus_error_free) sd_bus_error error = SD_BUS_ERROR_NULL;
  _cleanup_(sd_bus_message_unrefp) sd_bus_message *reply = NULL;

  char *tmpdir = getenv("TMPDIR");
  if (tmpdir == NULL) {
    tmpdir = "/tmp";
  }

  snprintf(*tmpfile_name, sizeof(*tmpfile_name), "%s/%s-XXXXXX", tmpdir, script_name);

  // check if the script is already loaded
  r = sd_bus_call_method(bus, KWIN_SCRIPTING_DBUS, "isScriptLoaded", &error, &reply, "s",
                         script_name);
  if (r < 0) {
    fprintf(stderr, "isScriptLoaded call failed: %s\n", strerror(-r));
  }

  int is_script_loaded;
  r = sd_bus_message_read(reply, "b", &is_script_loaded);
  if (r < 0) {
    fprintf(stderr, "reading isScriptLoaded response failed: %s\n", strerror(-r));
  }
  sd_bus_message_unref(reply);

  if (is_script_loaded > 0) {
    unload_kwin_script(script_name, bus);
    fprintf(stdout, "script (%s) already loaded, refreshing it anyway\n", script_name);
  }

  printf("\nscript_name: %s\n", script_name);
  printf("\ntmpfile_name: %s\n", *tmpfile_name);

  int fd = mkstemp(*tmpfile_name);
  if (fd == -1) {
    perror("mkstemp");
    return 1;
  }

  FILE *fp = fdopen(fd, "w+");
  if (fp == NULL) {
    perror("fdopen");
    close(fd);
    return 1;
  }

  fprintf(fp, script_contents);
  fclose(fp);

  printf("\nright before load\n");
  printf("\tscript_name: %s\n", script_name);
  printf("\ttmpfile_name: %s\n", *tmpfile_name);

  r = sd_bus_call_method(bus, KWIN_SCRIPTING_DBUS, "loadScript", &error, &reply, "ss",
                         *tmpfile_name, script_name);
  if (r < 0) {
    if (is_script_loaded) {
      fprintf(stderr, "script is already loaded\n");
    } else {
      cleanup_kwin(*tmpfile_name);
      fprintf(
          stderr,
          "loadScript call failed, ignoring because that probably means it's already loaded: %s\n",
          strerror(-r));
    }
  }
  fprintf(stderr, "after loadScript...\n");

  int32_t script_id = 0;
  fprintf(stderr, "querying script id...\n");
  r = sd_bus_message_read(reply, "i", &script_id);
  if (r < 0) {
    cleanup_kwin(*tmpfile_name);
    fprintf(stderr, "failed to decode reply (script id): %s\n", strerror(-r));
  }
  sd_bus_message_unref(reply);

  fprintf(stderr, "after query...\n");
  fprintf(stderr, "scriptId: %d...\n", script_id);

  char script_string[256] = "";
  if (snprintf(script_string, 256, "%s%d", "/Scripting/Script", script_id) < 0) {
    fprintf(stderr, "failed to concat %s with %d\n", script_string, script_id);
  }
  fprintf(stderr, "before run...\n");

  r = sd_bus_call_method(bus, "org.kde.KWin", script_string, "org.kde.kwin.Script", "run", &error,
                         &reply, "");
  if (r < 0) {
    // cleanup_kwin(*tmpfile_name);
    fprintf(stderr, "run call failed: %s\n", strerror(-r));
  }

  return 0;
}