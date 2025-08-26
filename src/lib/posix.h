#ifndef ADDON_SRC_POSIX_H_
#define ADDON_SRC_POSIX_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  KDE,
  X11,
} WindowingSystem;

WindowingSystem setup_posix();

#ifdef __cplusplus
}
#endif
#endif
