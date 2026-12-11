#include "misc/yabai_type.h"
#include <assert.h>
#include <string.h>

static enum yabai_window_type classify(const char* json) {
  return yabai_window_type_from_json(json, strlen(json));
}

int main(void) {
  assert(classify("{\"scratchpad\":\"terminal\",\"is-floating\":true}")
         == YABAI_WINDOW_SCRATCHPAD);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":true}")
         == YABAI_WINDOW_FLOAT);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":false}")
         == YABAI_WINDOW_MANAGED);

  assert(classify("") == YABAI_WINDOW_UNKNOWN);
  assert(yabai_window_type_from_json(NULL, 0) == YABAI_WINDOW_UNKNOWN);
  assert(classify("could not locate the window to act on!")
         == YABAI_WINDOW_UNKNOWN);
  assert(classify("\x07" "could not locate window") == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"is-floating\":true}") == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"scratchpad\":\"\"}") == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":true")
         == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":maybe}")
         == YABAI_WINDOW_UNKNOWN);

  // booleans must be followed by a delimiter or the end of the buffer
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":truex}")
         == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":falsey}")
         == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"is-floating\":true1,\"scratchpad\":\"\"}")
         == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":true\t}")
         == YABAI_WINDOW_FLOAT);
  assert(classify("{\"is-floating\":false,\"scratchpad\":\"\"}")
         == YABAI_WINDOW_MANAGED);
  const char truncated[] = "{\"scratchpad\":\"\",\"is-floating\":true";
  assert(yabai_window_type_from_json(truncated, sizeof(truncated) - 1)
         == YABAI_WINDOW_UNKNOWN);

  // only whitespace may follow the top-level object
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":true} \n\t")
         == YABAI_WINDOW_FLOAT);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":true}x")
         == YABAI_WINDOW_UNKNOWN);
  assert(classify("{\"scratchpad\":\"\",\"is-floating\":true} {}")
         == YABAI_WINDOW_UNKNOWN);

  // yabai's real output: multi-line, tab-indented, nested objects
  const char* real =
    "{\n"
    "\t\"id\":125,\n"
    "\t\"app\":\"kitty\",\n"
    "\t\"title\":\"x \\\"scratchpad\\\":\\\"y\\\" z\",\n"
    "\t\"scratchpad\" : \t\"terminal\",\n"
    "\t\"frame\":{\n"
    "\t\t\"x\":430.0000,\n"
    "\t\t\"is-floating\":false\n"
    "\t},\n"
    "\t\"is-floating\"\t:\n true,\n"
    "\t\"is-sticky\":false\n"
    "}\n";
  assert(classify(real) == YABAI_WINDOW_SCRATCHPAD);

  const char* floating =
    "{\n\t\"title\":\"\\\"scratchpad\\\":\\\"a\\\"\",\n"
    "\t\"scratchpad\":\"\",\n\t\"is-floating\":true\n}";
  assert(classify(floating) == YABAI_WINDOW_FLOAT);

  const char* managed =
    "  {\r\n\t\"scratchpad\":\"\",\r\n\t\"is-floating\":false\r\n}";
  assert(classify(managed) == YABAI_WINDOW_MANAGED);

  return 0;
}
