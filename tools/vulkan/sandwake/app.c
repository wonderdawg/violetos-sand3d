/* Sandwake on the phone: touch, clock, sound and the saved crossing. */
#include "../game-kit/vg_app.h"
#include "sandwake.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#ifdef SANDWAKE_DEMO
#include "demo.h"
#include "replay.h"
#endif
#ifndef SAVE /* must be /data/<installed app name> or /data/<name>.*: the system hides every other path */
#define SAVE "/data/sand3d"
#endif
enum { RATE = 48000, AHEAD = RATE * 45 / 1000, BLOCK = 2048, AUDIO_CONFIG = 0x5610, REGIONS = 6, WORLDS = 997 };
enum { SLOT_DOWN = 10, SLOT_MOVE, SLOT_UP }; /* every finger, once asked for */
static uint64_t last, heard_from, sent;
static int speaker = -1, sounding;
static uint8_t tried[4], saved[4]; /* region, muted, world low, world high: the reference's own format */

static void ask_for_fingers(void) {
  static const char line[] = "multitouch 1\n";
  int fd = open("/dev/violet/sys", O_RDWR);
  if (fd < 0) return;
  if (write(fd, line, sizeof line - 1) < 0) fprintf(stderr, "sandwake: one finger only\n");
  close(fd);
}
/* The old file stays whole until the new one is. One that could not be written is tried again when the game is left, not every frame. */
static void save(int again) {
  int world = sim_status(3);
  const uint8_t now[4] = {(uint8_t)sim_status(1), (uint8_t)sim_status(2), (uint8_t)world, (uint8_t)(world >> 8)};
  if (!memcmp(now, saved, 4) || (!again && !memcmp(now, tried, 4))) return;
  memcpy(tried, now, 4);
  int fd = open(SAVE ".new", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) return;
  int bad = write(fd, now, 4) != 4;
  bad |= close(fd) != 0;
  if (bad || rename(SAVE ".new", SAVE)) unlink(SAVE ".new");
  else memcpy(saved, now, 4);
}
static void open_speaker(void) {
  const uint32_t format[4] = {RATE, 1, 1, 0};
  speaker = open("/dev/violet/audio", O_WRONLY | O_NONBLOCK);
  if (speaker >= 0 && ioctl(speaker, AUDIO_CONFIG, format) < 0) { close(speaker); speaker = -1; }
}
/* Keeps a little sound queued by the clock; after a stall it starts again rather than running late. */
static void sound(uint64_t now) {
  if (!sounding || speaker < 0) return;
  uint64_t heard = (now - heard_from) * RATE / 1000000;
  if (!sent || heard > sent) { heard_from = now; heard = sent = 0; }
  for (int n; (n = (int)(heard + AHEAD - sent)) > 0; sent += (uint64_t)n) {
    if (n > BLOCK) n = BLOCK;
    if (write(speaker, sim_audio(n), (size_t)n * 2) < 0) { sent += (uint64_t)n; return; }
  }
}
#ifndef SANDWAKE_DEMO
int vg_app_open(void) {
  int fd = open(SAVE, O_RDONLY);
  if (fd >= 0) {
    uint8_t extra;
    if (read(fd, saved, 4) != 4 || read(fd, &extra, 1) || saved[0] >= REGIONS || saved[1] > 1 || saved[3] > 3) memset(saved, 0, 4);
    close(fd);
  }
  open_speaker();
  ask_for_fingers();
  scene_open();
  sim_open((saved[2] + saved[3] * 256) % WORLDS, saved[0], saved[1]);
  return 0;
}
void vg_app_event(const VgEvent *e) {
  if (e->type >= VG_TOUCH_DOWN && e->type <= VG_TOUCH_UP) touch_lead(e->type, e->x, e->y, e->when);
  else if (e->type >= SLOT_DOWN && e->type <= SLOT_UP) touch_slot(e->type - SLOT_DOWN + TOUCH_DOWN, e->code, e->x, e->y, e->when);
  sounding |= (e->type == VG_TOUCH_DOWN || e->type == SLOT_DOWN) && e->y >= 0; /* as in the browser, sound starts with the first touch */
}
void vg_app_focus(int focused) {
  if (!focused) { sim_pause(); save(1); touch_reset(); }
  last = sent = 0; /* time away does not count */
}
/* The next journey's world is made while this one is walked. The system puts the thread on a core that neither the frames nor the kit's
 * own thread uses, as long as it starts after that one: so from here, not from vg_app_open(). */
static void *make(void *none) { sim_make(); return none; }
static void look_ahead(void) {
  pthread_t thread;
  if (sim_status(0) != 1 || !sim_ahead()) return;
  if (pthread_create(&thread, NULL, make, NULL)) sim_make();
  else pthread_detach(thread);
}
int vg_app_frame(uint64_t now) {
  touch_settle();
  int still = sim_status(0) == 3 && !sim_status(28);
  sim_advance(last ? (float)(now - last) * 1e-6f : 0);
  last = now;
  sound(now);
  save(0);
  static int muted; /* as last drawn: a settled pause menu changes only when its sound button is pressed */
  if (!still || sim_status(0) != 3 || sim_status(28) || sim_status(2) != muted) { muted = sim_status(2); scene_frame(sim_memory()); }
  look_ahead();
  return 0;
}
void vg_app_close(void) {
  save(1);
  if (speaker >= 0) close(speaker);
}
#else
/* The timing build: plays a recorded session by itself, one step a frame, and leaves. It saves nothing. */
int vg_app_open(void) {
  open_speaker();
  demo_open();
  sounding = 1;
  return 0;
}
void vg_app_event(const VgEvent *e) { (void)e; }
void vg_app_focus(int focused) { (void)focused; sent = 0; }
int vg_app_frame(uint64_t now) {
  demo_step();
  sound(now);
  scene_frame(sim_memory());
  return demo_frame >= DEMO_TO;
}
void vg_app_close(void) { if (speaker >= 0) close(speaker); }
#endif
