/* Turns the phone's two streams of touches into fingers: every press once, every finger followed until it lifts.
 *
 * The first stream (down, move, up) names no finger and passes to the newest one: when a resting thumb is
 * joined by a second finger it says "up", then "down" elsewhere. The second stream numbers the fingers, but
 *   - starts for a lone finger only after its press, or not at all on a phone that feels one finger,
 *   - misses a tap that begins and ends between two reports,
 *   - comes before the first stream at the bottom edge, where the system waits to see a swipe home,
 *   - can lose a lift there, and then calls that finger's next press a move.
 * So a press counts when either stream brings it first, and the other stream's copy is recognised by its place.
 * A lift in the first stream waits for the rest of the frame's touches, which show whether the finger is still down. */
#include "sandwake.h"
#include <string.h>
enum { NEAR = 64, AGAIN = 50000, AT_ONCE = 1000, EDGE = 1360, FINGERS = 16 }; /* pixels (6 mm); microseconds; where the system starts waiting */
typedef struct { int finger, x, y; uint64_t lifted; } Finger; /* finger 0: none */
static Finger lead, rest, slot[FINGERS]; /* the one the first stream follows, the one it just left, the numbered ones */
static int told[FINGERS];                /* 1: the first stream had this press too. 2: it began in the system's band */
static int numbered, up, count;          /* the lead is one of the numbered fingers; it was said to lift */
static int near(const Finger *f, int x, int y) { return x - f->x <= NEAR && f->x - x <= NEAR && y - f->y <= NEAR && f->y - y <= NEAR; }
static int press(int x, int y) { sim_touch(TOUCH_DOWN, ++count, x, y); return count; }
static void lift(Finger *f) { if (f->finger) sim_touch(TOUCH_UP, f->finger, f->x, f->y); f->finger = 0; }

static Finger *slot_of(int finger) {
  for (int i = 0; i < FINGERS; i++) if (finger && slot[i].finger == finger) return &slot[i];
  return 0;
}

void touch_reset(void) {
  memset(slot, 0, sizeof slot); memset(told, 0, sizeof told);
  lead = rest = (Finger){0};
  numbered = up = 0;
}
void touch_lead(int type, int x, int y, uint64_t when) {
  if (type == TOUCH_UP) { up = 1; lead.lifted = when; return; }
  if (type == TOUCH_MOVE) {
    if (!numbered && lead.finger) sim_touch(type, lead.finger, lead.x = x, lead.y = y);
    return;
  }
  /* An "up" at the very same moment only means that the stream moved to another finger. */
  int moved = up && when - lead.lifted < AT_ONCE;
  Finger before = lead, *held = numbered ? slot_of(lead.finger) : 0;
  if (!numbered) { if (moved) { lift(&rest); rest = lead; } else lift(&lead); }
  int gone = up && !moved && y < EDGE; /* below, the press itself is late */
  up = numbered = 0;
  lead = (Finger){0, x, y, 0};
  for (int i = 0; i < FINGERS; i++) {
    Finger *s = &slot[i];
    if (told[i] || !(s->finger || (s->lifted && when - s->lifted < AGAIN)) || !near(s, x, y)) continue;
    told[i] = numbered = 1;
    lead.finger = s->finger;
    return;
  }
  if (gone && held && held->finger == before.finger) lift(held);
  if (y >= 0) lead.finger = press(x, y); /* above is the system's band */
}
void touch_slot(int type, int i, int x, int y, uint64_t when) {
  if (i < 0 || i >= FINGERS) return;
  Finger *s = &slot[i];
  if (type == TOUCH_UP) { if (s->finger) s->lifted = when; else told[i] = 0; lift(s); return; }
  if (type == TOUCH_DOWN) lift(s); /* its last lift was lost */
  if (!s->finger) {
    int left = rest.finger && near(&rest, x, y), same = left || (lead.finger && !numbered && near(&lead, x, y));
    if (!same && type == TOUCH_DOWN) told[i] = y < 0 ? 2 : 0;
    if (!same && (told[i] == 2 || y < 0)) return;
    *s = (Finger){left ? rest.finger : same ? lead.finger : press(x, y), x, y, 0}; /* keeps the place of the press */
    told[i] = same;
    if (left) rest.finger = 0; else numbered |= same;
    if (!same) return;
  }
  sim_touch(TOUCH_MOVE, s->finger, x, y);
}
/* After a frame's touches. A lone numbered finger can end in the first stream only, when the system takes it away;
 * the second stream has one more frame to show another finger. */
void touch_settle(void) {
  lift(&rest);
  if (!up) return;
  if (!numbered) lift(&lead);
  else {
    if (up++ == 1) return;
    Finger *only = slot_of(lead.finger);
    for (int i = 0; i < FINGERS; i++) if (slot[i].finger && &slot[i] != only) only = 0;
    if (only) lift(only);
  }
  up = lead.finger = 0;
}
