/* The game behind the pictures: the reference's own module, and the scene drawn from its state. */
#ifndef SANDWAKE_H
#define SANDWAKE_H
#include <stdint.h>
enum { TOUCH_DOWN = 1, TOUCH_MOVE, TOUCH_UP };
enum { KEY_ACTION = 1, KEY_PAUSE, KEY_MUTE, KEY_RETRY, KEY_NEW, KEY_HIDE };
void sim_open(int world, int region, int muted);
void sim_touch(int type, int finger, float x, float y); /* pixels of the 720 x 1528 game area */
void sim_key(int key);
void sim_move(float x, float z, float effort);
void sim_mode(int touch);
void sim_advance(float seconds);
const int16_t *sim_audio(int samples);
int sim_status(int what);
void sim_pause(void);
const uint8_t *sim_memory(void);
/* The next journey's world, made ahead of time: once sim_ahead() says so, sim_make() may run on any thread. */
int sim_ahead(void);
void sim_make(void);
const uint32_t *sim_land(void); /* the ground of a world made ahead that has just begun, once; or 0 */

/* The phone's touches, in the same pixels: see touch.c. */
void touch_reset(void);
void touch_lead(int type, int x, int y, uint64_t when);
void touch_slot(int type, int slot, int x, int y, uint64_t when);
void touch_settle(void);

void scene_open(void);
void scene_land(const uint8_t *memory, uint32_t *out);
void scene_frame(const uint8_t *memory);
extern float scene_pixel, scene_pen; /* one browser pixel in ours; share of the ink beyond our first pixel */
extern int scene_counts[8];          /* faces, tubes, cells, rocks, puffs, dots, lines, tiles */
#endif
