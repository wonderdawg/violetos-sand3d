/* Plays one recorded browser session into the rules, one step a frame. Used by the test and by the timing build. */
#ifndef SANDWAKE_REPLAY_H
#define SANDWAKE_REPLAY_H
#include "sandwake.h"
#include <string.h>
static int replay_held[16], replay_running;
static double replay_last;
/* type: 1 down, 2 move, 3 up of finger `code`; 4 key down, 5 key up, with the direction it holds. */
static void replay_event(int type, int code, int holds, float x, float y) {
  if (type < 4) {
    sim_touch(type, code, x, y);
    if (type == 1) { replay_running = 1; if (sim_status(0) == 3) memset(replay_held, 0, sizeof replay_held); }
    return;
  }
  replay_held[holds] = type == 4;
  if (type == 5) return;
  replay_running = 1;
  sim_mode(0);
  if (code) sim_key(code); else if (sim_status(0) == 0) sim_key(KEY_ACTION);
  if (sim_status(0) == 3) memset(replay_held, 0, sizeof replay_held);
}
static void replay_step(unsigned frame) {
  const int *held = replay_held;
  double now = 1000 + (frame - 1) * 1000. / 60;
  int riding = sim_status(4) == 5;
  float x = held[0] - held[1], z = riding ? 0 : held[2] - held[3];
  sim_move(x, z, x || z ? held[4] ? .28f : held[5] ? 1 : .68f : 0);
  sim_advance(replay_last ? (now - replay_last) / 1000 : 0);
  replay_last = now;
  if (riding && sim_status(4) != 5) memset(replay_held, 0, sizeof replay_held);
}

/* The timing build's part of the longest session: a worm breaks out beside stone in a storm, the ride,
 * an escape on foot, and the heaviest storm. What comes before is stepped through without a picture. */
#ifdef DEMO_EVENTS
static unsigned demo_frame, demo_next;
static void demo_step(void) {
  demo_frame++;
  for (; demo_next < DEMO_EVENTS && demo[demo_next].frame == (int)demo_frame; demo_next++)
    replay_event(demo[demo_next].type, demo[demo_next].code, 0, demo[demo_next].x, demo[demo_next].y);
  replay_step(demo_frame);
}
static void demo_open(void) {
  scene_open();
  sim_open(0, 0, 0);
  while (demo_frame < DEMO_FROM - 1) {
    demo_step();
    if (demo_frame > DEMO_FROM - 200) scene_frame(sim_memory()); /* the camera settles by the frames it paints */
  }
}
#endif
#endif
