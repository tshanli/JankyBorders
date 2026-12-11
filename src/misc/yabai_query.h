#pragma once
#include "yabai_type.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>

// Talks to yabai's IPC socket directly instead of spawning `yabai -m query`:
// no fork/exec (~10ms+ per focus change), and no dependency on yabai being in
// the PATH of the process that launched borders (e.g. launchd services).
// Wire format (yabai v6+): int32 payload length, then NUL-terminated
// arguments followed by a final NUL. yabai replies and closes the connection.
static inline enum yabai_window_type yabai_query_window_type(uint32_t wid) {
  // launchd (brew services) does not set USER, so prefer the passwd entry
  struct passwd* pw = getpwuid(getuid());
  const char* user = (pw && pw->pw_name) ? pw->pw_name : getenv("USER");
  if (!user) return YABAI_WINDOW_UNKNOWN;

  struct sockaddr_un addr = { .sun_family = AF_UNIX };
  if (snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/yabai_%s.socket", user)
      >= sizeof(addr.sun_path)) {
    return YABAI_WINDOW_UNKNOWN;
  }

  char wid_str[16];
  snprintf(wid_str, sizeof(wid_str), "%u", wid);
  const char* args[] = { "query", "--windows", "--window", wid_str };

  char message[sizeof(int32_t) + 64];
  char* cursor = message + sizeof(int32_t);
  for (int i = 0; i < sizeof(args) / sizeof(*args); i++) {
    size_t len = strlen(args[i]) + 1;
    memcpy(cursor, args[i], len);
    cursor += len;
  }
  *cursor++ = '\0';
  int32_t payload_len = (int32_t)(cursor - message - sizeof(int32_t));
  memcpy(message, &payload_len, sizeof(int32_t));

  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd == -1) return YABAI_WINDOW_UNKNOWN;

  // yabai answers from its main thread; never let a stalled yabai wedge us
  struct timeval timeout = { .tv_sec = 1, .tv_usec = 0 };
  int no_sigpipe = 1;
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof(no_sigpipe));

  enum yabai_window_type type = YABAI_WINDOW_UNKNOWN;
  size_t message_len = cursor - message;
  if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0
      && send(fd, message, message_len, 0) == (ssize_t)message_len) {
    shutdown(fd, SHUT_WR);

    char response[16384];
    size_t received = 0;
    ssize_t n;
    while (received < sizeof(response)
           && (n = recv(fd, response + received,
                        sizeof(response) - received, 0)) > 0) {
      received += n;
    }
    if (received < sizeof(response)) {
      type = yabai_window_type_from_json(response, received);
    }
  }

  close(fd);
  return type;
}
