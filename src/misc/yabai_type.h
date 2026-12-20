#pragma once
#include <stddef.h>
#include <string.h>

enum yabai_window_type {
  YABAI_WINDOW_UNKNOWN,
  YABAI_WINDOW_MANAGED,
  YABAI_WINDOW_FLOAT,
  YABAI_WINDOW_SCRATCHPAD,
  YABAI_WINDOW_MAXIMIZED
};

static inline const char* yabai_json_skip_ws(const char* p, const char* end) {
  while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
  return p;
}

// p points at the opening quote; returns the position after the closing quote
static inline const char* yabai_json_skip_string(const char* p, const char* end) {
  for (p++; p < end; p++) {
    if (*p == '\\') p++;
    else if (*p == '"') return p + 1;
  }
  return NULL;
}

// Matches a literal (true/false) only if it is followed by a delimiter or
// the end of the buffer, so e.g. "truex" is not taken as true
static inline int yabai_json_literal_at(const char* p, const char* end, const char* literal) {
  size_t len = strlen(literal);
  if ((size_t)(end - p) < len || memcmp(p, literal, len) != 0) return 0;
  if (p + len == end) return 1;
  char next = p[len];
  return next == ',' || next == '}' || next == ' ' || next == '\t'
         || next == '\n' || next == '\r';
}

static inline int yabai_json_key_equals(const char* key, size_t key_len, const char* name) {
  return key_len == strlen(name) && memcmp(key, name, key_len) == 0;
}

// Returns on top of this: MAXIMIZED when "has-fullscreen-zoom" is true (yabai's
// zoom-fullscreen, not macOS native full screen). Scratchpad wins over
// maximized, which wins over float. The key is optional.
//
// Classifies the output of `yabai -m query --windows --window <wid>`. Only
// top-level keys are considered, so string values (e.g. a window title that
// contains "scratchpad") cannot be mistaken for keys.
static inline enum yabai_window_type yabai_window_type_from_json(const char* json, size_t len) {
  if (!json) return YABAI_WINDOW_UNKNOWN;
  const char* end = json + len;
  const char* p = yabai_json_skip_ws(json, end);
  if (p >= end || *p != '{') return YABAI_WINDOW_UNKNOWN;
  p++;

  int depth = 1;
  int expect_key = 1;
  int scratchpad = -1;
  int floating = -1;
  int maximized = 0;

  while (p < end && depth > 0) {
    char c = *p;
    if (c == '"') {
      const char* key = p + 1;
      const char* after = yabai_json_skip_string(p, end);
      if (!after) return YABAI_WINDOW_UNKNOWN;

      if (depth == 1 && expect_key) {
        size_t key_len = (size_t)(after - 1 - key);
        p = yabai_json_skip_ws(after, end);
        if (p >= end || *p != ':') return YABAI_WINDOW_UNKNOWN;
        p = yabai_json_skip_ws(p + 1, end);
        if (p >= end) return YABAI_WINDOW_UNKNOWN;

        if (yabai_json_key_equals(key, key_len, "scratchpad")) {
          if (*p != '"' || p + 1 >= end) return YABAI_WINDOW_UNKNOWN;
          scratchpad = p[1] != '"';
        } else if (yabai_json_key_equals(key, key_len, "is-floating")) {
          if (yabai_json_literal_at(p, end, "true")) floating = 1;
          else if (yabai_json_literal_at(p, end, "false")) floating = 0;
          else return YABAI_WINDOW_UNKNOWN;
        } else if (yabai_json_key_equals(key, key_len, "has-fullscreen-zoom")) {
          if (yabai_json_literal_at(p, end, "true")) maximized = 1;
          else if (yabai_json_literal_at(p, end, "false")) maximized = 0;
          else return YABAI_WINDOW_UNKNOWN;
        }
        expect_key = 0;
        continue;
      }
      p = after;
      continue;
    }

    if (c == '{' || c == '[') depth++;
    else if (c == '}' || c == ']') depth--;
    else if (c == ',' && depth == 1) expect_key = 1;
    p++;
  }

  if (depth != 0 || scratchpad < 0 || floating < 0) return YABAI_WINDOW_UNKNOWN;
  if (yabai_json_skip_ws(p, end) != end) return YABAI_WINDOW_UNKNOWN;
  if (scratchpad) return YABAI_WINDOW_SCRATCHPAD;
  if (maximized) return YABAI_WINDOW_MAXIMIZED;
  if (floating) return YABAI_WINDOW_FLOAT;
  return YABAI_WINDOW_MANAGED;
}
