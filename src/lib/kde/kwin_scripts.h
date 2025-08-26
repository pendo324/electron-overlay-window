#ifndef ADDON_SRC_KDE_KWIN_SCRIPTS_H
#define ADDON_SRC_KDE_KWIN_SCRIPTS_H

#include <limits.h>
#include <systemd/sd-bus.h>

#ifdef __cplusplus
extern "C" {
#endif

#define _POSIX_C_SOURCE 1

#define LISTENER_SCRIPT_VERSION "1"

#define KWIN_SCRIPTING_DBUS "org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting"

#define _cleanup_(f) __attribute__((cleanup(f)))

// 983 characters
#define LISTENER_SCRIPT_TEMPLATE \
  "var window; \n\
%s\n\
var previousWindow;\n\
\n\
function sendToServer(client, closed, focused) { \n\
  callDBus( \n\
    'org.pendo324.PublishResourceOnActivate', \n\
    '/PublishResourceOnActivate', \n\
    'org.pendo324.PublishResourceOnActivate', \n\
    'WindowFocused3', \n\
    [ \n\
      '%s', \n\
      client.resourceClass.toString(), \n\
      client.internalId.toString(), \n\
      client.width, \n\
      client.height, \n\
      client.pos.x, \n\
      client.pos.y, \n\
      client.fullScreen, \n\
      closed, \n\
      focused, \n\
    ] \n\
  ); \n\
} \n\
 \n\
function onConnect() { \n\
  sendToServer(window, false, true); \n\
} \n\
 \n\
function onActivated(client) { \n\
  if (client) { \n\
    if (client.resourceClass && client.resourceClass.toString() == '%s') { \n\
      if (!window) { \n\
        window = client; \n\
        client.frameGeometryChanged.connect(onConnect); \n\
        client.fullScreenChanged.connect(onConnect); \n\
        client.minimizedChanged.connect(onConnect); \n\
      }\n\
      sendToServer(client, false, true);\n\
    } else if (window) {\n\
      if (typeof overlayWindowTitle !== 'undefined') {\n\
        if (overlayWindowTitle !== client.caption.toString()) {\n\
          sendToServer(window, false, false);\n\
        }\n\
      } else {\n\
        sendToServer(window, false, false);\n\
      }\n\
    }\n\
    previousWindow = client; \n\
  } \n\
} \n\
 \n\
function onRemoved(client) { \n\
  if (client) { \n\
    if (client.resourceClass && client.resourceClass == '%s') { \n\
      sendToServer(client, true, false); \n\
    } \n\
  } \n\
} \n\
 \n\
workspace.windowActivated.connect(onActivated); \n\
workspace.windowRemoved.connect(onRemoved); \n\
\n"

#define LISTENER_SCRIPT_TEMPLATE2 \
  "var window; \n\
%s\n\
var previousWindow;\n\
\n\
function sendToServer(client, closed, focused) { \n\
  callDBus( \n\
    'org.pendo324.PublishResourceOnActivate', \n\
    '/PublishResourceOnActivate', \n\
    'org.pendo324.PublishResourceOnActivate', \n\
    'WindowFocused3', \n\
    [ \n\
      '%s', \n\
      client.resourceClass.toString(), \n\
      client.internalId.toString(), \n\
      client.width, \n\
      client.height, \n\
      client.pos.x, \n\
      client.pos.y, \n\
      client.fullScreen, \n\
      closed, \n\
      focused, \n\
    ] \n\
  ); \n\
} \n\
 \n\
function onConnect() { \n\
  sendToServer(window, false, true); \n\
} \n\
 \n\
function onActivated(client) { \n\
  if (client) { \n\
    if (client.resourceClass && client.resourceClass.toString() == '%s') { \n\
      if (!window) { \n\
        window = client; \n\
        client.frameGeometryChanged.connect(onConnect); \n\
        client.fullScreenChanged.connect(onConnect); \n\
        client.minimizedChanged.connect(onConnect); \n\
      } else {\n\
        if (previousWindow && overlayWindowTitle) {\n\
          if (previousWindow.caption.toString() !== overlayWindowTitle) {\n\
            sendToServer(client, false, true);\n\
          }\n\
        } else {\n\
          sendToServer(client, false, true);\n\
        }\n\
      }\n\
    } else if (window) { \n\
      previousWindow = window; \n\
      sendToServer(window, false, false); \n\
    } \n\
  } \n\
} \n\
 \n\
function onRemoved(client) { \n\
  if (client) { \n\
    if (client.resourceClass && client.resourceClass == '%s') { \n\
      sendToServer(client, true, false); \n\
    } \n\
  } \n\
} \n\
 \n\
workspace.windowActivated.connect(onActivated); \n\
workspace.windowRemoved.connect(onRemoved); \n\
\n"

#define UPDATE_OVERLAY_PROPS_SCRIPT_TEMPLATE \
  "for (const window of workspace.stackingOrder) { \n\
  if (window.caption.toString() == '%s') { \n\
    window.skipPager = true; \n\
    window.skipTaskbar = true; \n\
    window.skipSwitcher = true; \n\
    callDBus( \n\
      'org.pendo324.PublishResourceOnActivate', \n\
      '/PublishResourceOnActivate', \n\
      'org.pendo324.PublishResourceOnActivate', \n\
      'OverlayWindowId', \n\
      window.internalId.toString(), \n\
    ) \n\
  } \n\
} \n\
"

#define ACTIVATE_WINDOW_SCRIPT_TEMPLATE \
  "for (const window of workspace.stackingOrder) { \n\
  if (window.resourceClass.toString() == '%s') { \n\
    workspace.setActiveWindow(window); \n\
  } \n\
} \n\
"

#define GET_OVERLAY_WINDOW_ID_SCRIPT_TEMPLATE \
  "for (const window of workspace.stackingOrder) { \n\
    if (window.caption.toString() == '%s') { \n\
      callDBus( \n\
        'org.pendo324.PublishResourceOnActivate', \n\
        '/PublishResourceOnActivate', \n\
        'org.pendo324.PublishResourceOnActivate', \n\
        'OverlayWindowId', \n\
        window.internalId.toString(), \n\
      ) \n\
    } \n\
} \n\
"

int unload_kwin_script(char *unload_name, sd_bus *bus);
void cleanup_kwin(char *template_path);
int create_and_run_script(char (*tmpfile_name)[PATH_MAX], char *script_name, char *script_contents,
                          sd_bus *bus);
#ifdef __cplusplus
}
#endif
#endif
