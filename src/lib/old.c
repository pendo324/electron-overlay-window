static int setup_kwin(char *target_window_title) {
  int r;
  _cleanup_(sd_bus_error_free) sd_bus_error error = SD_BUS_ERROR_NULL;
  _cleanup_(sd_bus_message_unrefp) sd_bus_message *reply = NULL;

  char path[PATH_MAX];
  ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);

  if (len != -1) {
    path[len] = '\0';
  } else {
    perror("readlink");
    return EXIT_FAILURE;
  }

  unsigned int path_hash = hash(path);

  char *tmpdir = getenv("TMPDIR");
  if (tmpdir == NULL) {
    tmpdir = "/tmp";
  }

  snprintf(script_name, sizeof(script_name), "%u-%s", path_hash, LISTENER_SCRIPT_VERSION);
  snprintf(tmpfile_name, sizeof(tmpfile_name), "%s/%s-XXXXXX", tmpdir, script_name);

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

  if (is_script_loaded > 0) {
    fprintf(stdout, "script (%s) already loaded, exiting early\n", script_name);
    return 0;
  }

  int fd = mkstemp(tmpfile_name);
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

  char script[2048] = "";
  generate_kwin_script(script, script_name, target_window_title);
  fprintf(fp, script);
  fclose(fp);

  r = sd_bus_call_method(bus, KWIN_SCRIPTING_DBUS, "loadScript", &error, &reply, "ss", tmpfile_name,
                         script_name);
  if (r < 0) {
    if (is_script_loaded) {
      fprintf(stderr, "script is already loaded\n");
    } else {
      cleanup_kwin(tmpfile_name);
      fprintf(
          stderr,
          "loadScript call failed, ignoring because that probably means it's already loaded: %s\n",
          strerror(-r));
    }
  }
  fprintf(stderr, "after loadScript...\n");

  int32_t *script_id = 0;
  fprintf(stderr, "querying script id...\n");
  r = sd_bus_message_read(reply, "i", &script_id);
  if (r < 0) {
    cleanup_kwin(tmpfile_name);
    fprintf(stderr, "failed to decode reply (script id): %s\n", strerror(-r));
  }
  fprintf(stderr, "after query...\n");

  char script_string[256] = "";
  if (snprintf(script_string, 256, "%s%d", "/Scripting/Script", script_id) < 0) {
    fprintf(stderr, "failed to concat %s with %d\n", script_string, *script_id);
  }
  fprintf(stderr, "before run...\n");

  r = sd_bus_call_method(bus, "org.kde.KWin", script_string, "org.kde.kwin.Script", "run", &error,
                         &reply, "");
  if (r < 0) {
    cleanup_kwin(tmpfile_name);
    fprintf(stderr, "run call failed: %s\n", strerror(-r));
  }

  return 0;
}
