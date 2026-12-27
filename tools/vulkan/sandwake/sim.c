/* The reference's own rules and sound, translated bit for bit from its WebAssembly module.
 * It keeps the canvas size of the recorded browser run, so touches land exactly as they did there. */
#include "sandwake.h"
#include "sand.h"
#include "shared.h"
#include "state.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
enum { CANVAS_W = 494, CANVAS_H = 1049, PAGE = 65536 };
static uint8_t *m;

/* ---- The next world ----
 * The module makes a new world in one go, half a second on the phone, and always the one 811 further. So another thread runs the same
 * code for that one in a second memory while the game goes on, and a new journey only copies what it wrote. */
enum { NONE, MAKING, MADE, USED, NEVER }; /* USED: the scene has yet to take the ground. NEVER: no memory */
static atomic_int ahead;
static uint8_t *spare;
static uint32_t next, *land;
int sim_ahead(void) {
  uint32_t wanted = (uint32_t)((sim_status(3) + 811) % 997);
  int is = atomic_load(&ahead);
  if (is != NONE && (is != MADE || next == wanted)) return 0;
  next = wanted;
  atomic_store(&ahead, MAKING);
  return 1;
}
void sim_make(void) {
  if (!spare) {
    uint8_t *block = calloc(1, (size_t)(SAND_PAGES + 2) * PAGE);
    land = malloc(MAP_X * MAP_Z * 4);
    if (!block || !land) { free(block); free(land); atomic_store(&ahead, NEVER); return; }
    spare = (uint8_t *)(((uintptr_t)block + PAGE - 1) & ~(uintptr_t)(PAGE - 1)) + PAGE;
    sand_start(spare, SAND_PAGES);
  }
  sand_bake(spare, next);
  scene_land(spare, land);
  atomic_store(&ahead, MADE);
}
const uint32_t *sim_land(void) {
  if (atomic_load(&ahead) != USED) return 0;
  atomic_store(&ahead, NONE);
  return land;
}
/* The module's own calls come here. */
void SAND_BAKE(uint8_t *memory, uint32_t world) {
  while (atomic_load(&ahead) == MAKING && next == world) nanosleep(&(struct timespec){0, 1000000}, 0); /* never longer than making it here */
  if (atomic_load(&ahead) == MADE && next == world) {
#define COPY(name, at, size) memcpy(memory + at, spare + at, size);
    SAND_WORLD COPY(seed, SAND_RANDOM, 4) COPY(routeSeed, SAND_WORLD_SEED, 4)
#undef COPY
    atomic_store(&ahead, USED);
    return;
  }
  sand_bake(memory, world);
  if (atomic_load(&ahead) == USED) atomic_store(&ahead, NONE);
}

static int first;      /* the finger that steers, plus one */
static float stick[3]; /* keys: right, forward, effort */
void sim_open(int world, int region, int muted) {
  static uint8_t *block;
  size_t bytes = (size_t)(SAND_PAGES + 1) * PAGE;
  if (!block && !(block = aligned_alloc(PAGE, bytes))) abort();
  memset(block, 0, bytes);
  m = block + PAGE;
  first = 0;
  sand_start(m, SAND_PAGES);
  sand_size(m, CANVAS_W, CANVAS_H);
  sand_insets(m, 0, 0, 0, 0, 0);
  sand_boot(m, world, region, muted);
  sand_touchMode(m, 1);
}
static void let_go(void) {
  first = 0;
  sand_contact(m, 3, 0, 0);
  sand_move(m, 0, 0, 0);
  memset(stick, 0, sizeof stick);
}
void sim_touch(int type, int finger, float x, float y) {
  x = (float)((double)x * CANVAS_W / 720); y = (float)((double)y * CANVAS_H / 1528);
  if (type == TOUCH_DOWN) {
    int before = sim_status(0);
    sand_touchMode(m, 1);
    sand_contact(m, first ? 4 : 1, x, y);
    if (sim_status(0) == 3) let_go();
    else if (before == 1 && !first && sim_status(27)) first = finger + 1;
  } else if (first == finger + 1) {
    if (type == TOUCH_UP) first = 0;
    sand_contact(m, type, type == TOUCH_UP ? 0 : x, type == TOUCH_UP ? 0 : y);
  }
}
void sim_key(int key) { sand_key(m, key); if (sim_status(0) == 3) let_go(); }
void sim_mode(int touch) { sand_touchMode(m, touch); }
void sim_move(float x, float z, float effort) { stick[0] = x; stick[1] = z; stick[2] = effort; }
void sim_advance(float seconds) {
  int riding = sim_status(4) == 5;
  sand_move(m, stick[0], stick[1], stick[2]);
  sand_advance(m, seconds);
  if (!riding && sim_status(4) == 5) first = 0;
}
const int16_t *sim_audio(int samples) { return (const int16_t *)(m + sand_audio(m, samples, 48000)); }
int sim_status(int what) { return (int)sand_status(m, what); }
void sim_pause(void) { sand_pauseGame(m); let_go(); }
const uint8_t *sim_memory(void) { return m; }
