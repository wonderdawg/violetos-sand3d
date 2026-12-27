/* The true original of the whole glass: the reference's own renderer on the same state, drawing rows 0 to 1599. For test.c. */
#include <stdint.h>
#include <string.h>
#pragma clang diagnostic ignored "-Wsign-compare"
#include "tall.h"
#include "state.h"
#define COPY(name, at, size) _Static_assert(sizeof name == size, #name); memcpy(&name, m + at, size);
#define FLAG(name, at, size) name = m[at];
#define FIELD(name, i, at) memcpy((float *)&name + i, m + at, 4);
/* The camera's smoothing follows the paints, so every painted frame comes here. Returns red, green, blue, 255 in rows of 720. */
const uint32_t *tall_frame(const uint8_t *m, int wanted) {
  static int known = -1;
  int world;
  memcpy(&world, m + SAND_WORLD_SEED, 4);
  if (world != known) { SAND_WORLD known = world; }
  SAND_COPY
  W = 494; H = 1049;
  tall_wanted = wanted;
  return renderAt(720, 1528);
}
