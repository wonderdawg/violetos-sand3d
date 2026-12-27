/* Replays one recorded browser session: the state after every frame and every sound sample must be the browser's own.
 *   run SESSION.bin OUT     the session comes from compare.py; pictures go to OUT/NNNNN.ppm
 *                           (with SANDWAKE_TALL set, the original's own renderer beside them, OUT/NNNNN.tall.ppm)
 *   run touch               two-finger play in the orders the phone reports it
 *   run demo OUT N...       pictures of these frames of the timing build */
#include "demo.h"
#include "replay.h"
#include "vg.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static uint32_t *words;
static double seconds(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static float real(uint32_t w) { float f; memcpy(&f, &w, 4); return f; }
static void hash(const uint8_t *m, uint32_t at, uint32_t size, uint32_t out[2]) {
  uint32_t a = 0x811c9dc5, c = 0x9e3779b9, w;
  for (uint32_t i = 0; i < size / 4; i++) { memcpy(&w, m + at + 4 * i, 4); a = (a ^ w) * 0x01000193; c = ((c << 5 | c >> 27) ^ w) * 0x85ebca6bu; }
  out[0] = a; out[1] = c;
}
const uint32_t *tall_frame(const uint8_t *memory, int wanted);
static void save(const char *folder, int frame, const char *kind, const uint8_t *bgra, int red) {
  char path[1024];
  snprintf(path, sizeof path, "%s/%05d%s.ppm", folder, frame, kind);
  FILE *f = fopen(path, "wb");
  uint8_t *rgb = malloc(VG_W * VG_H * 3);
  for (int i = 0; i < VG_W * VG_H; i++) for (int k = 0; k < 3; k++) rgb[i * 3 + k] = bgra[i * 4 + (red ? k : 2 - k)];
  fprintf(f, "P6\n%d %d\n255\n", VG_W, VG_H);
  fwrite(rgb, 3, VG_W * VG_H, f);
  fclose(f);
  free(rgb);
}
static int order(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static void spread(const char *name, float *v, int n) {
  float sum = 0;
  for (int i = 0; i < n; i++) sum += v[i];
  qsort(v, n, sizeof *v, order);
  printf("%s mean %.3f p95 %.3f max %.3f ms; ", name, sum / n, v[n * 95 / 100], v[n - 1]);
}
/* "D" "M" "U" name no finger; "d0" "m0" "u0" name finger 0; a number after them is the place; "." ends a frame. */
static struct { const char *name; int x, y; } places[] = {{"home", 200, 1100}, {"ahead", 220, 1000}, {"thumper", 660, 1430}, {"pause", 680, 50}, {"start", 360, 1314}, {"low", 200, 1400}, {"lowahead", 220, 1300}};
static int planted;
static void play(const char *script) {
  static uint64_t now = 1000000;
  char text[400], *word;
  strcpy(text, script);
  for (word = strtok(text, " "); word; word = strtok(0, " ")) {
    if (*word == '.') { for (int n = word[1] ? atoi(word + 1) : 1; n; n--) { touch_settle(); sim_advance(1 / 60.f); planted |= sim_status(15) > 0; } now += 16667; continue; }
    if (*word == '+') { now += 4000; continue; } /* the next report */
    char *at = strchr(word, '@');
    int place = 0, numbered = *word >= 'a', type = strchr("dmu", *word | 32) - "dmu" + TOUCH_DOWN;
    while (strcmp(places[place].name, at + 1)) place++;
    if (numbered) touch_slot(type, word[1] - '0', places[place].x, places[place].y, now);
    else touch_lead(type, places[place].x, places[place].y, now);
  }
}
static int touches(void) {
  static const char thumb[] = "D@home d0@home . + M@ahead m0@ahead .150", low[] = "D@low + M@lowahead m0@lowahead .150";
  static const struct { const char *name, *before, *then; int mode, walks; } cases[] = {
      {"one thumb", thumb, ".", 1, 1},
      {"thumb lifts", thumb, "U@ahead u0@ahead .", 1, 0},
      {"system takes the thumb", thumb, "U@ahead .3", 1, 0},
      {"moving thumb, pause", thumb, "d1@pause . u1@pause .3", 3, 0},
      {"resting thumb, pause", thumb, "U@ahead D@pause d1@pause . + U@pause u1@pause .3", 3, 0},
      {"resting thumb, quick pause", thumb, "U@ahead D@pause + U@pause .3", 3, 0},
      {"moving thumb, thumper", thumb, "d1@thumper .3 + u1@thumper .3", 1, 1},
      {"resting thumb, thumper", thumb, "U@ahead d1@thumper .3 + D@thumper U@thumper u1@thumper .3", 1, 1},
      {"low thumb, thumper", low, "U@lowahead d1@thumper .3 + D@thumper U@thumper u1@thumper .3", 1, 1},
      {"one-finger phone", "D@home . + M@ahead .150", ".", 1, 1},
      {"one-finger phone, lift", "D@home . + M@ahead .150", "U@ahead .", 1, 0}};
  int bad = 0;
  for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
    sim_open(0, 0, 0);
    touch_reset();
    play(".30 D@start d0@start . + U@start u0@start .60");
    play(cases[i].before);
    planted = 0;
    play(cases[i].then);
    play(".90"); /* a plant holds the walker still for a moment */
    int z = sim_status(9);
    play(".60");
    int walked = abs(sim_status(9) - z), wants = strstr(cases[i].name, "thumper") != 0;
    int ok = sim_status(0) == cases[i].mode && (walked > 20) == cases[i].walks && !planted == !wants;
    printf("%-28s mode %d, walked %d cm, thumper %d: %s\n", cases[i].name, sim_status(0), walked, planted, ok ? "right" : "WRONG");
    bad += !ok;
  }
  return bad != 0;
}
static int timing(int argc, char **argv) {
  uint8_t *picture = malloc(VG_W * VG_H * 4);
  if (vg_open()) return 1;
  demo_open();
  for (int i = 3; i < argc; i++) {
    while ((int)demo_frame < DEMO_FROM + atoi(argv[i])) { demo_step(); scene_frame(sim_memory()); }
    if (vg_seal() || vg_submit(picture)) return fprintf(stderr, "%s\n", vg_problem()), 1;
    save(argv[2], atoi(argv[i]), "", picture, 0);
  }
  return 0;
}
int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "touch")) return touches();
  if (argc > 3 && !strcmp(argv[1], "demo")) return timing(argc, argv);
  if (argc < 3) return fprintf(stderr, "usage: run SESSION.bin OUT\n"), 2;
  const char *look = getenv("SANDWAKE_LOOK");
  if (look && !strcmp(look, "sharp")) { scene_pixel = 1; scene_pen = 0; }
  FILE *f = fopen(argv[1], "rb");
  if (!f) return perror(argv[1]), 2;
  fseek(f, 0, SEEK_END);
  long bytes = ftell(f);
  rewind(f);
  words = malloc(bytes);
  if (fread(words, 1, bytes, f) != (size_t)bytes) return 2;
  fclose(f);
  char path[1024];
  snprintf(path, sizeof path, "%s/audio.pcm", argv[2]);
  FILE *sound = fopen(path, "wb");
  uint32_t *w = words, frames = *w++, fields = *w++, blocks = *w++, shots = *w++, *field = w, *block = field + 3 * fields, *shot = block + 2 * blocks;
  w = shot + shots;
  uint8_t *picture = malloc(VG_W * VG_H * 4);
  float *play = malloc(4 * frames), *draw = malloc(4 * frames), *mix = malloc(4 * frames);
  if (vg_open()) return 1;
  scene_open();
  sim_open(0, 0, 0);
  int tall = getenv("SANDWAKE_TALL") != 0;
  int due = 0, drawn = 0, mixed = 0, bad = 0, most[8] = {0};
  uint64_t triangles = 0, peak = 0;
  for (uint32_t frame = 1; frame <= frames; frame++) {
    int painted = *w++;
    for (uint32_t n = *w++; n; n--, w += 4) replay_event(w[0], w[1], w[2] & 15, real(w[2]), real(w[3]));
    if (replay_running && frame > 1) for (due += 800; due >= 2048; due -= 2048) {
      double t = seconds();
      fwrite(sim_audio(2048), 2, 2048, sound);
      mix[mixed++] = (seconds() - t) * 1e3 * 800 / 2048;
    }
    double t = seconds();
    replay_step(frame);
    play[frame - 1] = (seconds() - t) * 1e3;
    int wanted = 0;
    for (uint32_t i = 0; i < shots; i++) wanted |= shot[i] == frame;
    const uint32_t *original = tall && painted ? tall_frame(sim_memory(), wanted) : 0;
    if (painted) { /* the camera's smoothing follows the paints */
      t = seconds();
      scene_frame(sim_memory());
      draw[drawn++] = (seconds() - t) * 1e3;
      for (int i = 0; i < 8; i++) if (scene_counts[i] > most[i]) most[i] = scene_counts[i];
      const VgDraw *d = vg_range(VG_DRAW);
      uint64_t sum = 0;
      for (int i = 0; i < VG_DRAWS; i++) sum += (uint64_t)d[i].count * d[i].instances / 3;
      triangles += sum;
      if (sum > peak) peak = sum;
    }
    if (wanted) {
      if (vg_seal() || vg_submit(picture)) return fprintf(stderr, "frame %u: %s\n", frame, vg_problem()), 1;
      save(argv[2], frame, "", picture, 0);
      if (original) save(argv[2], frame, ".tall", (const uint8_t *)original, 1);
    }
    const uint8_t *m = sim_memory();
    for (uint32_t i = 0; i < fields; i++, w++) {
      uint32_t v = 0;
      memcpy(&v, m + field[3 * i], field[3 * i + 1]);
      /* The page also sets the strike's direction while it draws a warning. */
      if (v != *w && !(field[3 * i + 2] == 1 || (field[3 * i + 2] == 2 && sim_status(4) == 2)) && bad++ < 5)
        fprintf(stderr, "frame %u field %u: %08x, browser %08x\n", frame, i, v, *w);
    }
    for (uint32_t i = 0; i < blocks; i++, w += 2) {
      uint32_t v[2];
      if (!w[0] && !w[1]) continue;
      hash(m, block[2 * i], block[2 * i + 1], v);
      if ((v[0] != w[0] || v[1] != w[1]) && bad++ < 5) fprintf(stderr, "frame %u block %u differs\n", frame, i);
    }
  }
  fclose(sound);
  printf("%u frames, %d state differences; ", frames, bad);
  spread("rules", play, frames); spread("scene", draw, drawn);
  if (mixed) spread("sound", mix, mixed);
  printf("triangles mean %llu most %llu; most faces %d tubes %d cells %d rocks %d puffs %d dots %d lines %d tiles %d\n", (unsigned long long)(triangles / drawn), (unsigned long long)peak,
         most[0], most[1], most[2], most[3], most[4], most[5], most[6], most[7]);
  return bad != 0;
}
