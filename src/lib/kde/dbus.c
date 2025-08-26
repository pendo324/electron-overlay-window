#include <systemd/sd-bus.h>

int read_string_variant(const char **out, sd_bus_message *m) {
  int r = sd_bus_message_enter_container(m, 'v', "s");
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_enter_container() failed to enter string variant: %s\n",
            strerror(-r));
    return r;
  }
  r = sd_bus_message_read(m, "s", out);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_read() failed to read string: %s\n", strerror(-r));
    return r;
  }
  r = sd_bus_message_exit_container(m);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_exit_container() failed to exit string variant: %s\n",
            strerror(-r));
    return r;
  }
  return r;
}

int read_double_variant(double *out, sd_bus_message *m) {
  int r = sd_bus_message_enter_container(m, 'v', "d");
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_enter_container() failed to enter double variant: %s\n",
            strerror(-r));
    return r;
  }
  r = sd_bus_message_read(m, "d", out);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_read() failed to read double: %s\n", strerror(-r));
    return r;
  }
  r = sd_bus_message_exit_container(m);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_exit_container() failed to exit double variant: %s\n",
            strerror(-r));
    return r;
  }
  return r;
}

int read_bool_variant(int *out, sd_bus_message *m) {
  int r = sd_bus_message_enter_container(m, 'v', "b");
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_enter_container() failed to enter double variant: %s\n",
            strerror(-r));
    return r;
  }
  r = sd_bus_message_read(m, "b", out);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_read() failed to read double: %s\n", strerror(-r));
    return r;
  }
  r = sd_bus_message_exit_container(m);
  if (r < 0) {
    fprintf(stderr, "sd_bus_message_exit_container() failed to exit double variant: %s\n",
            strerror(-r));
    return r;
  }
  return r;
}
