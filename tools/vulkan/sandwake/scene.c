/* Turns the module's state into this frame's GPU data. The reference's scene code still decides
 * what is where; the functions here take the place of the ones that wrote pixels. */
#include "sandwake.h"
#include "regions.h"
#include <stdio.h>
#include <string.h>
#include "reference.h"
#include "state.h"

float scene_pixel = 720.f / 494, scene_pen = 720.f / 494 - 1;
int scene_counts[8];
typedef struct { float x, y, z; U w; } Rec;
static Rec *rec;
static Frame *frame;
static int faces, tubes, cells, lines, dots, puffs, shards, specks, hides, lees, shadowFaces, shadowTubes, capes;
static inline Rec R4(V p, U w) { return (Rec){p.x, p.y, p.z, w}; }
static inline U bits(float f) { U u; memcpy(&u, &f, 4); return u; }
static inline float real(U u) { float f; memcpy(&f, &u, 4); return f; }
static inline Vec vec(V p, float w) { return (Vec){p.x, p.y, p.z, w}; }
static inline Vec hue(U c) { return (Vec){R(c), G(c), BL(c), 0}; }

/* ---- What goes to the phone's graphics: every transfer takes as long as 30 KB of data, so there are few ---- */
typedef struct { U from, to; } Span;
static Span spans[64];
static int spanned, streamed;
static void changed(int region, U offset, U bytes) {
  U from = vg_regions[region].offset + offset, to = from + bytes;
  if (!bytes) return;
  /* Rows of a picture follow each other; a full list takes the rest into its last entry. */
  if (spanned && (spanned == N(spans) || (from <= spans[spanned - 1].to && to >= spans[spanned - 1].from))) {
    Span *s = &spans[spanned - 1];
    if (from < s->from) s->from = from;
    if (to > s->to) s->to = to;
  } else spans[spanned++] = (Span){from, to};
}
static void sendChanges(void) {
  enum { GAP = 24 << 10 };
  for (int i = 1; i < spanned; i++) for (int j = i; j && spans[j].from < spans[j - 1].from; j--) { Span s = spans[j]; spans[j] = spans[j - 1]; spans[j - 1] = s; }
  for (int i = 0; i < spanned;) {
    U from = spans[i].from, to = spans[i].to;
    for (i++; i < spanned && spans[i].from <= to + GAP; i++) if (spans[i].to > to) to = spans[i].to;
    vg_dirty(VG_ARENA_RANGE, from, to - from);
  }
  spanned = 0;
}
/* Puts a finished list, or the words from `from` on, behind the ones sent before it. */
static void sentWords(int at, int from, int words) {
  static const int lists[] = {AT_CELLS, AT_BANK, AT_ROCKS, AT_TUBES, AT_FACES, AT_CAPE, AT_RINGS, AT_MOUTH, AT_HIDE, AT_LEE, AT_PUFFS, AT_LINES, AT_DOTS, AT_PEBBLES, AT_MARKS, AT_LABELS, AT_CLOTH, AT_SWELL, AT_MOTES, AT_GRAINS, AT_SHELL, AT_SKY};
  int i = 0, first = from / 4, n = (from + words + 3) / 4 - first;
  while (lists[i] != at) i++;
  if (words <= 0) return;
  memcpy((Rec *)vg_region(R_RECORDS) + streamed, rec + at + first, n * sizeof *rec);
  frame->places[i] = streamed - first;
  streamed += n;
}
static void sent(int at, int records) { sentWords(at, 0, records * 4); }

/* ---- The open sky: above each strip's roof nothing is drawn but sky, so the last passes can leave the rest out ---- */
static float roof[ROOFS];
static void under(float left, float right, float top) {
  int a = (int)maxf(0, left * (1.f / 16)), b = (int)minf(ROOFS - 1, right * (1.f / 16));
  if (right < 0) return;
  for (int i = a; i <= b; i++) roof[i] = minf(roof[i], top);
}
/* A capsule from p to q. */
static void around(V p, V q, float r) {
  float a = depthOf(p), b = depthOf(q), u = lateral(p), w = lateral(q);
  if (maxf(a, b) + r < .08f) return;
  if (minf(a, b) - r < .1f) {
    /* Beside the eye or under it: what is not in front of it stays on its side of the picture. */
    float far = F / (maxf(a, b) + r), low = cam.y - maxf(p.y, q.y) - r, l = minf(u, w) - r, m = maxf(u, w) + r;
    under(l > 0 ? mid + l * far - 2 : 0, m < 0 ? mid + m * far + 2 : W, low > 0 ? hor + low * far - 2 : 0);
    return;
  }
  float ia = F / (a - r), oa = F / (a + r), ib = F / (b - r), ob = F / (b + r), h = cam.y - p.y - r, k = cam.y - q.y - r;
  under(mid + minf(minf((u - r) * ia, (u - r) * oa), minf((w - r) * ib, (w - r) * ob)) - 2, mid + maxf(maxf((u + r) * ia, (u + r) * oa), maxf((w + r) * ib, (w + r) * ob)) + 2,
        hor + minf(minf(h * ia, h * oa), minf(k * ib, k * ob)) - 2);
}
static void corners(S a, S b, S c, S d) {
  if (minf(minf(a.z, b.z), minf(c.z, d.z)) < .09f) { under(0, W, maxf(maxf(a.w.y, b.w.y), maxf(c.w.y, d.w.y)) < cam.y ? hor : 0); return; }
  under(minf(minf(a.x, b.x), minf(c.x, d.x)) - 2, maxf(maxf(a.x, b.x), maxf(c.x, d.x)) + 2, minf(minf(a.y, b.y), minf(c.y, d.y)) - 2);
}
/* ---- Where shadows are cast: the rest of the sand need not look for their rims ---- */
static float castL, castR, castT, castB;
/* The shadow of a point, and `r` metres around it. */
static void casting(V p, float r) {
  float h = field(p.x, p.z);
  if (p.y < h) p.y = h;
  V a = onSand(p);
  float z = depthOf(a), u = lateral(a), y = cam.y - a.y;
  if (z + r < .08f) return;
  if (z - r < .1f) { /* across the eye's own plane: only what is lower than the eye has a highest row */
    float top = y > r ? hor + (y - r) * F / (z + r) : 0;
    if (top < H) { castL = 0; castR = W; castB = H; castT = minf(castT, top); }
    return;
  }
  float i = F / (z - r), o = F / (z + r);
  castL = minf(castL, mid + minf((u - r) * i, (u - r) * o)); castR = maxf(castR, mid + maxf((u + r) * i, (u + r) * o));
  castT = minf(castT, hor + minf((y - r) * i, (y - r) * o)); castB = maxf(castB, hor + maxf((y + r) * i, (y + r) * o));
}
static void sendCast(void) {
  /* Two pixels of room for the ink, and the square's own size. */
  float l = maxf(0, castL - 5), r = minf(W, castR + 5), t = maxf(0, castT - 5), b = minf(H, castB + 5);
  frame->cast = l < r && t < b ? (Vec){(l + r) * .5f / W, (t + b) * .5f / H, (r - l) * .5f / W, (b - t) * .5f / H} : (Vec){0, 0, 0, 0};
}
static void sendRoof(void) {
  under(0, W, frame->lip.z);
  if (frame->disc.w > 0) under(frame->disc.x - frame->disc.z - 3, frame->disc.x + frame->disc.z + 3, frame->disc.y - frame->disc.z - 3);
  if (frame->label.x > 0) under(frame->label.x - 30, frame->label.x + 30, frame->label.y - 2);
  /* Room for the ink, which looks two pixels up. */
  int from[ROOFS + 1], n = ROOFS;
  for (int i = 0; i < ROOFS; i++) { roof[i] = maxf(0, 4 * fl(roof[i] * .25f) - 4); from[i] = i; }
  from[ROOFS] = ROOFS;
  /* Join the two neighbours that lose the least sky until few are left. */
  while (n > PANES) {
    int best = 0;
    float least = 1e9f;
    for (int i = 0; i + 1 < n; i++) {
      float low = roof[i] - roof[i + 1], lost = low > 0 ? low * (from[i + 1] - from[i]) : -low * (from[i + 2] - from[i + 1]);
      if (lost < least) { least = lost; best = i; }
    }
    roof[best] = minf(roof[best], roof[best + 1]);
    for (int i = best + 1; i + 1 < n; i++) { roof[i] = roof[i + 1]; from[i] = from[i + 1]; }
    from[--n] = ROOFS;
  }
  for (int i = 0; i < PANES; i++) frame->pane[i] = (Vec){from[i] * 16.f, from[i + 1] * 16.f, roof[i], 0};
  frame->pane[PANES] = (Vec){0, W, 0, 0};
}

/* ---- Flat faces, strokes and single marks ---- */
static inline U axis21(float d) { return (U)(int)clamp(d * (float)FACE_STEP + 1048576.5f, 0, 2097151); }
static void store(V a, V b, V c, V d, U color) {
  U *out = (U *)(rec + AT_FACES) + FACE_WORDS * faces++;
  const V *at[4] = {&a, &b, &c, &d};
  int p[4][3], reach = 0, scale = 0;
  for (int i = 0; i < 4; i++) {
    p[i][0] = axis21(at[i]->x - cam.x); p[i][1] = axis21(at[i]->y - cam.y); p[i][2] = axis21(at[i]->z - cam.z);
    for (int k = 0; k < 3; k++) { int far = p[i][k] - p[0][k]; if (far < 0) far = -far; if (far > reach) reach = far; }
  }
  while (reach > 4094 << scale && scale < 15) scale++;
  /* Faces of one scale share a grid, so no gap opens between them. */
  for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) { p[i][k] = (p[i][k] + (1 << scale >> 1)) >> scale << scale; if (p[i][k] > 2097151) p[i][k] -= 1 << scale; }
  *out++ = (U)p[0][0] | (U)p[0][1] << 21;
  *out++ = (U)p[0][1] >> 11 | (U)p[0][2] << 10;
  U high = 0;
  for (int i = 1; i < 4; i++) {
    U far[3];
    for (int k = 0; k < 3; k++) far[k] = (U)((p[i][k] - p[0][k]) >> scale) & 8191;
    *out++ = far[0] | far[1] << 13 | far[2] << 26;
    high |= far[2] >> 6 << 7 * (i - 1);
  }
  *out++ = high;
  *out = color | paint << 24 | (U)scale << 28;
}
static void tri(S a, S b, S c, U color) {
  if (faces >= MAX_FACES || a.z < .09f || b.z < .09f || c.z < .09f) return;
  corners(a, b, c, c);
  store(a.w, b.w, c.w, c.w, color);
}
static void quad(S a, S b, S c, S d, U color) {
  if (faces >= MAX_FACES || (a.z < .09f && b.z < .09f && c.z < .09f && d.z < .09f)) return;
  corners(a, b, c, d);
  store(a.w, b.w, c.w, d.w, color);
}
/* Half of a stroke beyond its end: half a pixel along the longer axis, and what the other axis moves by. Two 16-bit floats. */
static U slant(float dx, float dy) {
  float x, y;
  if (absf(dx) >= absf(dy)) { x = dx < 0 ? -.5f : .5f; y = dx != 0 ? x * dy / dx : 0; }
  else { y = dy < 0 ? -.5f : .5f; x = y * dx / dy; if (absf(x) >= .5f) x = x < 0 ? -.4995f : .4995f; }
  _Float16 h[2] = {(_Float16)x, (_Float16)y};
  U both;
  memcpy(&both, h, 4);
  return both;
}
static void streak(S a, S b, U c, int w) {
  if (lines >= MAX_LINES || a.z < .15f || b.z < .15f || maxf(absf(b.x - a.x), absf(b.y - a.y)) >= W * 2) return;
  under(minf(a.x, b.x) - 2 * w - 2, maxf(a.x, b.x) + 2 * w + 2, minf(a.y, b.y) - 2 * w - 2);
  Rec *r = rec + AT_LINES + 2 * lines++;
  r[0] = (Rec){a.x, a.y, a.z, c | paint << 24 | (U)w << 28};
  r[1] = (Rec){b.x, b.y, b.z, slant(b.x - a.x, b.y - a.y)};
}
/* A place on the browser's own pixel grid, which begins below the status icons: grains keep their weight and place. */
static float gridX(float x) { return fl(x / scene_pixel) * scene_pixel + .01f; }
static float gridY(float y) { return gridX(y - VG_SAFE_TOP) + VG_SAFE_TOP; }
static void mark(float x, float y, float z, U c, int size) {
  if (dots >= MAX_DOTS || x < -size || y < -size || x >= W || y >= H) return;
  under(x - 3, x + 2 * size + 3, y - 3);
  rec[AT_DOTS + dots++] = (Rec){gridX(x), gridY(y), z, c | paint << 24 | (U)size << 28};
}
static void dotP(float x, float y, float z, U c) { mark(x, y, z, c, 1); }

/* ---- The walker ---- */
static void tube(V p, V q, float rw, float ew, int group) {
  S start = project(p), end = project(q);
  if (maxf(rw, ew) * F < minf(start.z, end.z) * .48f) { streak(start, end, cloth[group][3], 1); return; }
  if (tubes >= MAX_TUBES) return;
  around(p, q, maxf(rw, ew));
  Rec *r = rec + AT_TUBES + 2 * tubes++;
  r[0] = R4(p, (U)(rw * 65535 + .5f) | (U)(ew * 65535 + .5f) << 16);
  r[1] = R4(q, group | paint << 4);
}
static void skin(Sample a, Sample b, Sample c, Sample d, int style) {
  /* Only the mantle still comes through here: a 13 x 13 sheet whose u and v are its grid. */
  Sample s[4] = {a, b, c, d};
  for (int i = 0; i < 4; i++) rec[AT_CAPE + (int)(s[i].v * 12 + .5f) * COLS + (int)s[i].u] = R4(s[i].p.w, bits(s[i].l));
  corners(a.p, b.p, c.p, d.p);
  capes = 144;
}
static void figureLight(void) {
  paint = SUIT;
  int face = faces, limb = tubes, cape = capes;
  wanderer();
  /* Its shadow is the same mesh laid on the sand by the vertex shader. */
  if ((hero.ride < .06f && mode != DEAD) && !face && !limb && !cape) {
    shadowFaces = faces; shadowTubes = tubes;
    for (int i = 0; i < tubes; i++) { const Rec *r = rec + AT_TUBES + 2 * i; casting(v(r[0].x, r[0].y, r[0].z), .85f); casting(v(r[1].x, r[1].y, r[1].z), .85f); }
  }
}

/* ---- Dunes ---- */
/* One point of the breaking sand, from the reference's fracture(). */
static void broken(int i, float y, float edge, float stone, float lift) {
  /* Three points of a row at a time, by the highest. */
  static float highest;
  int column = i % BANK_SIDE;
  highest = column % 3 ? maxf(highest, y) : y;
  if (column % 3 == 2 || column == BANK_SIDE - 1) { V p = v(bankX + (column - 1) / 3.f, highest - .4f, bankZ + (i / BANK_SIDE) / 3.f); around(p, p, .42f); }
  rec[AT_BANK + i] = (Rec){y, edge, stone, bits(lift)};
}
/* Light on one grid point of the dunes, from its slope and the sun's horizon: without a pale day, and what that adds.
 * `h` swells here, `beyond` towards the sun. */
typedef struct { const float *elev; const B *occluded, *shade, *curve; } Ground;
static inline __attribute__((always_inline)) float groundLight(Ground g, int k, float h, float beyond, float *paler) {
  const float *e = g.elev + k;
  float slope = -.8f * (e[1] - e[-1]) - .6f * (e[MX] - e[-MX]);
  if (h > .003f) slope += 1.7f * (h - beyond);
  float shadow = g.occluded[k] / 255.f, shades = g.shade[k];
  float exposed = ss(-.24f, .06f, slope), face = ss(-.046f, .073f, slope - .113f * shadow), dark = shadow * (12 + 23 * face);
  *paler = .41f * dark + .047f * shades;
  return 36 + 22 * slope + 10 * exposed + 35 * face + 15 * ss(.05f, .68f, slope) + clamp(2.43f * *e, -9, 11) - dark
      + ss(.11f, .6f, g.curve[k] / 255.f) * (1 - shadow * .84f) * (19 + 8 * (1 - face)) - .152f * shades;
}
static float sandLight(int k, float h, float beyond, float *paler) { return groundLight((Ground){elev, occluded, shade, curve}, k, h, beyond, paler); }
/* Moving sand: the reference's swell for one row of grid points, and the light on them. */
enum { NO_ROW = -1 << 20 };
static int firstSwell, lastSwell, leftSwell, wideSwell;
static float swelled[SWELLS];
static void swells(int z, int from, int to) {
  if (lastSwell == NO_ROW) firstSwell = z;
  if ((z - firstSwell + 1) * wideSwell > SWELLS) return;
  int at = (z - firstSwell) * wideSwell - leftSwell;
  _Float16 (*row)[2] = (_Float16 (*)[2])(rec + AT_SWELL) + at;
  for (int x = from; x <= to; x++) {
    float h = swelled[at + x] = broadSwell(x, z);
    row[x][0] = (_Float16)h;
    if (h > .003f) {
      float paler, lit = sandLight((z + OZ) * MX + x + OX, h, broadSwell(x + .74f, z + .54f), &paler);
      row[x][1] = (_Float16)mix(lit + paler * day, 73, .091f * day);
    }
  }
  lastSwell = z;
}
static void sentSwells(void) {
  frame->still = (Vec){(float)(leftSwell + OX), (float)(firstSwell + OZ), wideSwell, 0};
  if (lastSwell != NO_ROW) sent(AT_SWELL, ((lastSwell - firstSwell + 1) * wideSwell + 3) / 4);
}
/* The part of one grid row inside the view, as indices of its own step. */
static int rowSpan(int j, int step, int x0, int x1, float view, int *from, int *to) {
  float dz = j - OZ - cam.z, pad = 6.f * step, lo = x0 - OX - cam.x, hi = x1 - OX - cam.x;
  /* Each limit is a*dx + b >= 0. */
  const float limit[4][2] = {{sa, dz * ca - .16f}, {-sa, 162 - dz * ca},
      {sa * view - ca, dz * ca * view + dz * sa + pad}, {sa * view + ca, dz * ca * view - dz * sa + pad}};
  for (int k = 0; k < 4; k++) {
    float a = limit[k][0], b = limit[k][1];
    if (absf(a) < 1e-6f) { if (b < 0) return 0; }
    else if (a > 0) lo = maxf(lo, -b / a);
    else hi = minf(hi, -b / a);
  }
  *from = x0 + step * (int)__builtin_ceilf((lo + cam.x + OX - x0) / step);
  *to = x0 + step * (int)fl((hi + cam.x + OX - x0) / step);
  return *from <= *to;
}
/* What the nearer dunes hide. A row of grid points, joined by straight edges, covers all that lies below it farther out,
 * so each strip of the screen keeps the steepest line of sight that is covered. Steepness and screen column of a row: */
enum { STRIP = 8, STRIPS = VIEW_W / STRIP };
typedef struct { float steep[MX], column[MX]; int good; } Sight;
static Sight sights[2];
static float covered[STRIPS];
/* Sand in the table of moving sand has this row's swell on it. */
static void sightOf(Sight *s, int j, int from, int to, int step, int left, int right) {
  float dz = j - OZ - cam.z, off = -dz * sa, away = dz * ca;
  const float *h = elev + j * MX;
  int more = left <= right ? (j - OZ - firstSwell) * wideSwell - leftSwell - OX : 0;
  /* The rule needs rows that every line of sight meets in order. */
  s->good = dz > 1 && from <= to && away + (from - OX - cam.x) * sa > .5f && away + (to - OX - cam.x) * sa > .5f;
  if (!s->good) return;
  for (int x = from; x <= to; x += step) {
    float dx = x - OX - cam.x, over = 1 / (away + dx * sa);
    s->steep[x] = (h[x] + (x >= left && x <= right ? swelled[more + x] : 0) - cam.y) * over;
    s->column[x] = (mid + F * (dx * ca + off) * over) * (1.f / STRIP);
  }
}
/* Whether the ground between two rows, from x to x + span, is hidden. */
static int unseen(const Sight *a, const Sight *b, int x, int span) {
  float top = maxf(maxf(a->steep[x], a->steep[x + span]), maxf(b->steep[x], b->steep[x + span])) + 2e-4f;
  int from = (int)maxf(0, minf(a->column[x], b->column[x]) - .1f), to = (int)minf(STRIPS - 1, maxf(a->column[x + span], b->column[x + span]) + .1f);
  for (int i = from; i <= to; i++) if (covered[i] <= top) return 0;
  return 1;
}
/* A row hides what is behind it, but for the columns from `hole` to `whole`, where the sand is broken. Nothing is drawn
 * before the first row, so where that one lies above the lower edge of the picture there is a gap below it, and no row
 * counts in that strip: `open` is the steepness of that edge. */
enum { UNCOVERED = -1000000000, OPEN_BELOW = 2 * UNCOVERED };
static void shelter(const Sight *s, int from, int to, int step, int hole, int whole, float open) {
  float low[STRIPS], high[STRIPS];
  if (!s->good) return;
  for (int i = 0; i < STRIPS; i++) { low[i] = 1e9f; high[i] = -1e9f; }
  for (int x = from; x < to; x += step) {
    int a = (int)maxf(0, s->column[x]), b = (int)minf(STRIPS - 1, s->column[x + step]);
    float least = x + step >= hole && x <= whole ? UNCOVERED : minf(s->steep[x], s->steep[x + step]), most = maxf(s->steep[x], s->steep[x + step]);
    for (int i = a; i <= b; i++) { low[i] = minf(low[i], least); high[i] = maxf(high[i], most); }
  }
  int first = s->column[from] <= 0 ? 0 : (int)s->column[from] + 1, last = (int)minf(STRIPS, s->column[to]);
  for (int i = first; i < last; i++) {
    if (covered[i] == UNCOVERED && high[i] > open) covered[i] = OPEN_BELOW;
    if (covered[i] != OPEN_BELOW) covered[i] = maxf(covered[i], low[i]);
  }
}
static void dunes(void) {
  int x0 = maxf(4, ((int)(cam.x + OX) - 164) & ~3), x1 = minf(MX - 4, ((int)(cam.x + OX) + 168) & ~3);
  int z0 = maxf(4, ((int)(cam.z + OZ) - 164) & ~3), z1 = minf(MZ - 2, ((int)(cam.z + OZ) + 168) & ~3);
  if (absf(sa) < .001f) z0 = maxf(z0, ((int)(cam.z + OZ) - 1) & ~3);
  float view = maxf(mid, W - mid) / F;
  int cut = breakingSand(), swelling = life > 0 || beast.alpha > 0;
  int cx = (int)fl(impact.x + .5f) - HALF_BANK, cz = (int)fl(impact.z + .5f) - HALF_BANK;
  lastSwell = NO_ROW;
  if (cut) {
    fracture(cx, cz);
    sent(AT_BANK, SIDE * SIDE);
    vg_set_draw(D_BANK, I_BANK, 48 * 48 * 6, 0, 1);
  }
  /* No swell reaches beyond these columns. */
  float west = 1e9f, east = -1e9f;
#define REACH(x, r) (west = minf(west, (x) - (r)), east = maxf(east, (x) + (r)))
  if (life > 0) REACH(lure.x, 10);
  if (beast.alpha > 0) REACH(beast.p.x, 22);
  if (beast.state == BREACH) REACH(impact.x, maxf(14, hitRadius + 12));
  int left = maxf(0, fl(west) - 1 + OX), right = minf(MX - 1, fl(east) + 2 + OX);
  leftSwell = left - OX; wideSwell = right - left + 1;
  U *out = (U *)(rec + AT_CELLS);
  int clear = ca - view * absf(sa) > .05f && cam.y > field(cam.x, cam.z) + .1f;
  for (int i = 0; i < STRIPS; i++) covered[i] = UNCOVERED;
  Sight *now = &sights[0], *past = &sights[1];
  int last = 0, before = 0, wasFrom = 0, wasTo = -1;
  for (int j = z0; j <= z1;) {
    int zi = j - OZ;
    float dz = absf(zi - cam.z);
    int step = dz < 37 ? 1 : dz < 83 ? 2 : 4, from, to;
    /* A lock behind the camera can put its nearest edge far downrange. */
    if ((cut || beast.state == BREACH) && absf(zi - impact.z) < 12) step = 1;
    if (!rowSpan(j, step, x0, x1, view, &from, &to)) { from = 0; to = -1; }
    if (swelling && step == 1 && from <= to) swells(zi, (from > left ? from : left) - OX, (to < right ? to : right) - OX);
    int moved = swelling && step == 1 && lastSwell == zi, near = cut && zi >= cz - 1 && zi <= cz + 2 * HALF_BANK + 1;
    sightOf(now, j, from, to, step, moved ? left : MX, moved ? right : -1);
    if (last && from <= to && wasFrom <= wasTo) {
      int span = step > last ? step : last, gone = cut && zi > cz && zi <= cz + 2 * HALF_BANK;
      int a = from > wasFrom ? from : wasFrom, b = to < wasTo ? to : wasTo;
      a = x0 + (a - x0 + span - 1) / span * span;
      U row = j << 9 | (U)(j - before - 1) << 20, moves = (U)(swelling && last == 1) << 29 | (U)(swelling && step == 1) << 30;
      for (int x = a; x + span <= b && x < x1; x += span) {
        if (cells + 8 > MAX_CELLS) break;
        row = x >= left && x + span <= right ? row | moves : row & ~(3u << 29);
        if (gone && x >= cx + OX && x < cx + OX + 2 * HALF_BANK) continue;
        if (clear && now->good && past->good && unseen(past, now, x, span)) continue;
        if (step == last) { out[cells++] = row | x | (U)__builtin_ctz(step) << 24; continue; }
        /* Two widths meet: one fan from each side. */
        for (int f = x; f < x + span; f += last) out[cells++] = row | f | 1u << 22 | (U)__builtin_ctz(last) << 24 | (U)(x + span - f) << 26;
        for (int f = x; f < x + span; f += step) out[cells++] = row | f | 2u << 22 | (U)__builtin_ctz(step) << 24 | (U)(f - x) << 26;
      }
    }
    if (from <= to) {
      if (now->good) for (int x = from; x <= to; x += step) under((now->column[x] - .1f) * STRIP, (now->column[x + step <= to ? x + step : x] + .1f) * STRIP, hor - F * maxf(now->steep[x], now->steep[x + step <= to ? x + step : x]) - 4);
      else for (int x = from; x <= to; x += step) if (elev[j * MX + x] > cam.y - .6f * swelling - .05f) { under(0, W, 0); break; }
    }
    if (clear) shelter(now, from, to, step, near ? cx + OX - 1 : MX + 1, cx + OX + 2 * HALF_BANK + 1, (hor - H) / F - .01f);
    Sight *old = past; past = now; now = old;
    last = step; before = j; wasFrom = from; wasTo = to;
    /* Step down at aligned boundaries on the approach to the player. */
    j += step - (j & (step - 1));
  }
  sentSwells();
  sent(AT_CELLS, (cells + 3) / 4);
  vg_set_draw(D_DUNES, I_QUADS, (cells < QUADS ? cells : QUADS) * 6, 0, 1);
  vg_set_draw(D_FAR_DUNES, I_QUADS, cells > QUADS ? (cells - QUADS) * 6 : 0, 1, 1);
}

/* ---- Rock ---- */
enum { CLASSES = 6 };
/* A small stone counts as five levels: its 30 faces all have one colour each. */
static const int rockSides[CLASSES] = {19, 19, 13, 9, 9, 6}, rockLevels[CLASSES] = {16, 10, 10, 6, 6, 2};
static Rec rocks[CLASSES][MAX_ROCKS][2];
static int nrock[CLASSES];
/* Finished rocks. They never change, so each is built when first seen and kept. */
enum { SHELF = 4096 };
static struct { U id; float w, h; int kind, at; } shelf[SHELF];
static int stored, shelved;
static Rec corner(V p, float light) { return (Rec){p.x, p.y, p.z, bits(light)}; }
/* The reference's column, from its foot. Large ones share corners in rows of 32; flat ones list four a side. */
static int buildBluff(Rec *out, float w, float h, U id, int n, int levels, int flat) {
  float rake = (randf(id + 5) - .5f) * 1.55f, turn = randf(id + 217) * TAU, shear = (randf(id + 431) - .5f) * .72f;
  float breadth = .56f + .33f * randf(id + 14), cap = .16f + .44f * randf(id + 95), strata = randf(id + 64) * 47;
  float width[21], drop[21], lighting[21];
  V normal[21];
  Rec grid[17][21];
  for (int j = 0; j <= n; j++) {
    float a = TAU * (j % n) / n + turn, m = randf(id + 97 * (j % n));
    V norm = normal[j] = v(cs(a), 0, sine(a));
    width[j] = .78f + .12f * cs(3 * a) + .17f * m + .092f * cs(5 * a + 1.4f);
    drop[j] = .19f * rake * norm.x + .14f * (randf(id + 571 * (j % n)) - .65f);
    float light = norm.x * .89f + norm.z * .58f;
    lighting[j] = 15 + 68 * ss(-.08f, .83f, light) + 10 * light + (m - .5f) * 18;
  }
  V top = {0};
  for (int j = 0; j <= levels; j++) {
    float t = j / (float)levels, taper = mix(1.12f, cap, ss(.04f, .93f, t)), bed = noise(t * h * 1.61f, strata);
    float erosion = 1 + .21f * (bed - .5f) - .16f * ss(.82f, 1, t);
    V p = top = v(w * rake * t, h * (j ? t - .051f : -.59f), w * shear * t);
    for (int k = 0; k <= n; k++) {
      float joint = randf(id + (k % n) * 331 + j * 54), a = w * taper * width[k] * (erosion + .128f * (joint - .5f));
      V q = add(p, v(normal[k].x * a, h * t * drop[k] + .084f * w * (joint - .51f), normal[k].z * a * breadth));
      grid[j][k] = corner(q, lighting[k] * (.65f + .37f * t) + 13 * t + 19 * (bed - .5f) + 11 * (joint - .5f) + (j == levels ? 24 : 0));
    }
  }
  Rec tip = corner(add(top, v(.12f * w, h * .031f, 0)), 101);
  if (!flat) {
    for (int j = 0; j <= levels; j++) memcpy(out + 32 * j, grid[j], (n + 1) * sizeof *out);
    for (int k = 0; k <= n; k++) out[576 + k] = tip;
    return 577 + n;
  }
  for (int j = 0; j < levels; j++) for (int k = 0; k < n; k++, out += 4) {
    Rec *a = grid[j] + k, *b = grid[j + 1] + k;
    out[0] = a[0]; out[1] = a[1]; out[2] = b[1]; out[3] = b[0];
    out[0].w = out[2].w = bits(clamp((real(b[0].w) + real(b[1].w)) * .5f, 0, 127));
  }
  for (int k = 0; k < n; k++, out += 4) { out[0] = grid[levels][k]; out[1] = out[3] = grid[levels][k + 1]; out[2] = tip; } /* the second triangle is the first from behind */
  return 4 * n * (levels + 1);
}
/* A small stone: two rings of six sides, each side two triangles, then six to the peak. */
static int buildScree(Rec *out, float w, float h, U id) {
  float j = randf(id), tilt = randf(id + 3) - .5f, r0 = randf(id + 7) * TAU;
  V ring[3][7];
  for (int a = 0; a <= 2; a++) for (int i = 0; i <= 6; i++) {
    float t = a * .5f, ang = r0 + TAU * (i % 6) / 6, k = w * (1 - .64f * (.32f * t)) * (a == 2 ? .58f : 1) * (.79f + .33f * randf(id + 213 * (i % 6)));
    float y = h * (t * (1 + .21f * cs(ang) * tilt + .07f * randf(id + 103 * (i % 6))) - (a == 0 ? .5f : .095f));
    ring[a][i] = v(w * tilt * t + k * cs(ang), y, k * sine(ang) * (.5f + .41f * j));
  }
  V peak = v(w * tilt, h * 1.05f, 0);
  for (int a = 1; a <= 2; a++) for (int i = 0; i < 6; i++, out += 8) {
    float angle = r0 + TAU * (i + .5f) / 6, light = cs(angle) * .85f + sine(angle) * .54f;
    float l = clamp(21 + (light > 0 ? light * 75 : light * 15) + 12 * a + randf(id + i * 31 + a * 321) * 15 + 20 * (a - 1), 4, 123);
    V *p = ring[a - 1] + i, *q = ring[a] + i;
    out[0] = corner(p[0], l); out[1] = corner(q[1], l); out[2] = out[3] = corner(q[0], l);
    out[4] = corner(p[0], l + 1000); out[5] = corner(p[1], l + 1000); out[6] = out[7] = corner(q[1], l + 1000);
  }
  for (int i = 0; i < 6; i++, out += 4) {
    float l = 72 + 30 * randf(id + i);
    out[0] = corner(ring[2][i], l); out[1] = out[3] = corner(ring[2][i + 1], l); out[2] = corner(peak, l);
  }
  return 120;
}
static int rockAt(U id, float w, float h, int k) {
  int slot = hash(id * 7 + k + bits(w) + bits(h) * 31) % SHELF;
  while (shelf[slot].at && !(shelf[slot].id == id && shelf[slot].w == w && shelf[slot].h == h && shelf[slot].kind == k)) slot = (slot + 1) % SHELF;
  if (!shelf[slot].at) {
    Rec *out = (Rec *)vg_region(R_ROCKS) + stored;
    int n = k == 5 ? buildScree(out, w, h, id) : buildBluff(out, w, h, id, rockSides[k], rockLevels[k], k == 4);
    changed(R_ROCKS, stored * 16, n * 16);
    shelf[slot].id = id; shelf[slot].w = w; shelf[slot].h = h; shelf[slot].kind = k; shelf[slot].at = stored + 1;
    stored += n; shelved++;
  }
  return shelf[slot].at - 1;
}
/* Starts the store afresh between frames, before a single frame's rocks could overfill it. */
static void sweepRocks(void) {
  if (stored < ROCK_POINTS - 640 * MAX_ROCKS / 4 && shelved < SHELF * 3 / 4) return;
  memset(shelf, 0, sizeof shelf);
  stored = shelved = 0;
}
static void crag(V base, float w, float h, U id, int major) {
  if (!visible(base, maxf(w, h))) return;
  float z = depthOf(base), scale = w * F / z;
  if (scale < .47f) return;
  if (h > .46f && inSightline(base, w * 1.31f, .72f)) return;
  if (scale < 2) { S a = project(base); dotP(a.x, a.y - 1, z - .02f, haze(rock[20], z)); return; }
  /* Under 5.3 pixels a column has one light a side; between that and 7 it keeps its beds on a small mesh. */
  int k = !major && scale <= 7 ? 5 : scale > 20 ? 0 : scale > 17 ? 1 : scale > 7 ? 2 : scale > 5.3f ? 3 : 4;
  if (nrock[k] >= MAX_ROCKS || stored + 640 > ROCK_POINTS) return;
  around(base, v(base.x, base.y + h * 1.1f, base.z), w * 1.6f);
  Rec *r = rocks[k][nrock[k]++];
  r[0] = R4(base, bits(w));
  r[1] = (Rec){real(rockAt(id, w, h, k)), randf(id + 172) * 41, real(rockSides[k] | (k == 5 ? 5 : rockLevels[k]) << 5), bits(randf(id + 64) * 47)};
}
static void sendRocks(void) {
  static const int count[CLASSES] = {304 * 6 + 114, 190 * 6 + 114, 130 * 6 + 78, 54 * 6 + 54, 63 * 6, 30 * 6};
  int first = I_ROCKS, at = 0;
  for (int k = 0; k < CLASSES; k++) {
    int n = nrock[k];
    if (at + n > MAX_ROCKS) n = MAX_ROCKS - at;
    memcpy(rec + AT_ROCKS + 2 * at, rocks[k], n * sizeof rocks[k][0]);
    vg_set_draw(D_ROCKS + k, k < 4 ? first : I_QUADS, n ? count[k] : 0, at, n);
    at += n;
    first += count[k];
  }
  sent(AT_ROCKS, at * 2);
  scene_counts[3] = at;
}
static inline U short10(float d) { return (U)(int)fl(clamp(d * (float)PEBBLE_STEP, -511, 511) + .5f) & 1023; }
static void pebbles(void) {
  int r = 31, u = (int)cam.x, z = (int)cam.z;
  for (int i = z - r; i <= z + r; i++) for (int j = u - r; j <= u + r; j++) {
    int key = i * 391 + j * 69833;
    float a = (j - cam.x) * sa + (i - cam.z) * ca;
    if (a < -3 || absf((j - cam.x) * ca - (i - cam.z) * sa) > (a + 9) * 1.81f + 5) continue;
    for (int l = 0; l < 2; l++) {
      U id = hash(key + 613 * l);
      if (l && id % 5 != 0) continue;
      float x = j + randf(id + 1), zz = i + randf(id + 2), depth = (zz - cam.z) * ca + (x - cam.x) * sa;
      if (depth < 1 || depth > 30 || absf(mid + ((x - cam.x) * ca - (zz - cam.z) * sa) * F / depth - W * .5f) > W * .5f + 8) continue;
      V p = land(x, zz);
      p.y += swell(x, zz) + .012f;
      S t = project(p);
      if (t.y < -3 || t.y >= H + 7) continue;
      float f = randf(id + 9), size = (.017f + .087f * f * f * f) * F / t.z;
      if (size >= 1.57f) {
        if (shards >= MAX_PEBBLES) continue;
        around(p, p, .15f);
        U *r = (U *)(rec + AT_PEBBLES) + PEBBLE_WORDS * shards++;
        float turn = .53f * randf(id + 63);
        size = .017f + .087f * f * f * f;
        V tip = add(p, v(size * .18f, size * .23f, 0));
        r[0] = bits(tip.x); r[1] = bits(tip.y); r[2] = bits(tip.z); r[3] = tint(sandLit, sandLee, .17f + .27f * randf(id + 22));
        for (int n = 0; n < 5; n++) {
          float ang = TAU * n / 5 + turn, w = size * (.69f + .42f * randf(id + n)), px = p.x + w * cs(ang), pz = p.z + .69f * w * sine(ang);
          r[n + 4] = short10(px - tip.x) | short10(field(px, pz) + swell(px, pz) + .011f - tip.y) << 10 | short10(pz - tip.z) << 20;
        }
      } else if (specks < MAX_PEBBLES && t.x >= 0 && t.y >= 0 && t.x < W && t.y < H) {
        U ink = tint(pen, sandLit, .23f + .38f * randf(id + 5) + .4f * ss(13, 30, t.z));
        under(t.x - 4, t.x + 6, t.y - 4);
        rec[AT_MARKS + specks++] = (Rec){gridX(t.x), gridY(t.y), t.z, ink | (U)(255 * sat(1.39f * size / scene_pixel) + .5f) << 24};
      }
    }
  }
}

/* ---- Sand in the air ---- */
static void puff(V p, float size, float lift, float amount, float key, U id) {
  if (amount < .022f || puffs >= MAX_PUFFS) return;
  size *= ss(.016f, .3f, amount);
  /* Keep the near bank of lifted sand low in the player's sightline. */
  if (knocked || stagger > .1f || beast.state == BREACH) {
    V q = sub(p, cam), axis = unit(sub(add(hero.p, v(0, .47f + footLift, 0)), cam));
    float radius = root(dot(q, q) - SQ(dot(q, axis)));
    if (depthOf(p) < depthOf(hero.p) + size) size *= ss(.48f, 1.06f + size, radius);
  }
  S s = project(p);
  if (s.z < size + .45f) return;
  float w = F * size / s.z, h = w * lift;
  if (w < 1 || s.x + w < 0 || s.x - w >= W || s.y + h < 0 || s.y - h >= H) return;
  /* Low dust carries the lee colour. The taller plume catches direct sunlight. */
  float high = ss(.17f, 1.08f, size), bounced = .21f + .26f * ss(88, 33, key) + .078f * randf(id);
  int ix = clamp(p.x + OX, 1, MX - 2), iz = clamp(p.z + OZ, 1, MZ - 2), pos = ix + MX * iz;
  float shelter = ss(-.28f, .35f, elev[pos + 1] - elev[pos - 1] + .6f * (elev[pos + MX] - elev[pos - MX]));
  U bank = tint(sand[110], sand[56], bounced + .35f * shelter * (1 - high));
  under(s.x - w - 1, s.x + w + 1, s.y - h - 1);
  Rec *r = rec + AT_PUFFS + 2 * puffs++;
  r[0] = (Rec){s.x, s.y, s.z, bits(w)};
  r[1] = (Rec){h, size, (randf(id + 45) - .5f) * .58f, haze(tint(bank, dustHue, high * .63f), s.z)};
}

/* ---- The worm ---- */
typedef struct { V p, x, y, f; float w; } Hoop;
static Hoop rings[JOINTS + 1];
static int shoulderReady;
static float shellRadius;
/* The recessed, scalloped lip, the throat behind it and four rows of teeth. The outermost ring is the shell's own. */
static void gape(int n, float radius, float open) {
  static const float depth[] = {.106f, .149f, .041f, -.43f, -1.08f}, span[] = {.939f, .863f, .808f, .682f, .32f}, shine[] = {68, 46, 25, 12, 5};
  V p = body[0], x = rings[0].x, y = rings[0].y, dir = rings[0].f, throat = sub(p, mul(dir, radius * 1.08f));
  float z = depthOf(p);
  for (int j = 0; j <= n; j++) {
    float a = (j % n) * TAU / n, grit = randf(j % n) * 26;
    V u = add(mul(x, cs(a)), mul(y, sine(a)));
    float lip = .055f * cs(5 * a) + .026f * sine(13 * a) + .019f * cs(17 * a), fold = 1 + .034f * cs(3 * a) + .02f * cs(7 * a);
    for (int k = 0; k < 5; k++)
      rec[AT_MOUTH + k * 57 + j] = R4(add(add(p, mul(dir, radius * (depth[k] + lip))), mul(u, radius * (span[k] * fold * mix(1, open, ss(0, 2, k))))),
                                      bits(shine[k] + (u.x * 28 + u.y * 23 + grit) * (1 - .22f * k)));
  }
  Rec *deep = rec + AT_MOUTH + 4 * 57;
  for (int j = 1; j <= n; j++)
    tri(project(v(deep[j - 1].x, deep[j - 1].y, deep[j - 1].z)), project(v(deep[j].x, deep[j].y, deep[j].z)), project(throat), haze(0x03070b, z));
  sent(AT_MOUTH, 5 * 57);
  vg_set_draw(D_MOUTH, I_QUADS, n * 6, 0, 5);
  for (int j = 3; j >= 0; j--) for (int i = 0; i < n * 3; i++) {
    float a = TAU * (i + .31f * j) / (n * 3), uneven = randf(479 * j + i), fold = 1 + .034f * cs(3 * a) + .02f * cs(7 * a);
    V u = add(mul(x, cs(a)), mul(y, sine(a))), ortho = cross(u, dir);
    V q = add(p, mul(dir, radius * (.108f - .212f * j + .055f * cs(a * 5) + .024f * sine(13 * a))));
    V s = add(q, mul(u, radius * (.845f - .063f * j) * open * fold));
    V e = add(add(q, mul(u, radius * (.542f - .065f * j + .229f * uneven) * open)), mul(dir, radius * (.112f + .02f * uneven)));
    e = add(e, mul(ortho, .041f * radius * sine(i * 34)));
    V bend = add(lerp(s, e, .55f), mul(dir, radius * .047f));
    S root = project(s), side = project(add(s, mul(ortho, radius * .023f))), tip = project(e), m = project(bend);
    U color = haze(tint(rock[30], sand[124], (.36f + .64f * randf(i + 923 * j)) * (1 - j * .29f)), z);
    quad(side, root, m, tip, color);
    if ((!j && i % 2 == 0) || i % 3 == 1) streak(m, tip, color, 1);
    if (j == 0 && i % 3 == 0) streak(root, m, haze(rock[67], z), 1);
  }
}
/* One ring of plates: its ribs, and the light on them. */
static void plates(int i, int n, float radius) {
  static const float edge[4] = {-16, 22, 0, -6};
  V p = rings[i].p, x = rings[i].x, y = rings[i].y, f = rings[i].f;
  float w = rings[i].w;
  int16_t (*out)[4] = (int16_t (*)[4])(rec + AT_SHELL) + i * 57;
  const float step = 32767 / (float)SHELL_REACH;
  for (int j = 0; j < n; j++) {
    float a = j * TAU / n, c = cs(a), s = sine(a), nx = x.x * c + y.x * s, ny = x.y * c + y.y * s, nz = x.z * c + y.z * s;
    float grow = w * (1 + .024f * sine(3 * a + i * .072f) + .016f * cs(11 * a + i * .16f) + .014f * cs(a * 21 + .12f * i) + .014f * (randf(328 * j + 71 * (i / 4)) - .5f));
    float slip = radius * (.025f * sine(5 * a + i * .19f) + .019f * cs(12 * a + i * .32f));
    float ox = nx * grow + f.x * slip, oy = ny * grow + f.y * slip, oz = nz * grow + f.z * slip, px = p.x + ox, py = p.y + oy, pz = p.z + oz;
    float tx = cam.x - px, ty = cam.y - py, tz = cam.z - pz, l = nx * .74f + ny * .63f + nz * .33f;
    float rim = ss(.53f, .015f, absf(nx * tx + ny * ty + nz * tz) / __builtin_sqrtf(tx * tx + ty * ty + tz * tz + 1e-8f));
    float key = 24 + 43 * ss(-.07f, .83f, l) + 10 * l + 1.02f * edge[i & 3] + rim * (9 + 40 * ss(-.13f, .41f, l)) + 8 * (randf(j * 511 + i * 35) - .5f);
    if (!i) key = 38 + 63 * ss(-.4f, .82f, l);
    out[j][0] = (int16_t)fl(ox * step + .5f); out[j][1] = (int16_t)fl(oy * step + .5f); out[j][2] = (int16_t)fl(oz * step + .5f); out[j][3] = (int16_t)(key * 128);
  }
  memcpy(out[n], out[0], sizeof *out);
}
static void shell(int length, float radius, float open) {
  V axis = v(1, 0, 0);
  int n = mode == TITLE ? 52 : beast.state != RIDE && F < 430 ? 40 : 56, ready = 0;
  float bore = 0;
  U *hide = (U *)(rec + AT_HIDE), *lee = (U *)(rec + AT_LEE);
  shoulderReady = 0;
  shellRadius = radius;
  for (int i = 0; i < length; i++) {
    V p = body[i], f = unit(sub(body[i ? i - 1 : 0], body[i + 1]));
    if (!i) {
      axis = unit(cross(f, up));
      if (dot(axis, axis) < .1f) axis = v(1, 0, 0);
    } else {
      bore += len(dist(p, body[i - 1]), p.y - body[i - 1].y);
      axis = unit(sub(axis, mul(f, dot(axis, f))));
    }
    float ring = i % 4 == 1 ? 1.087f : i % 4 == 2 ? 1.019f : i % 4 == 3 ? .978f : .949f;
    float w = i ? radius * ring * (1 - .079f * ss(5, 26, bore) + .022f * sine(.4f * bore - time * 2.3f)) : radius;
    rings[i].p = p; rings[i].x = axis; rings[i].y = unit(cross(axis, f)); rings[i].f = f; rings[i].w = w;
    Rec *r = rec + AT_RINGS + 3 * i;
    r[0] = R4(p, bits(w)); r[1] = R4(axis, 0); r[2] = R4(f, 0);
    int away = p.y < field(p.x, p.z) - radius * 1.85f;
    int followed = i > 0 && away && body[i - 1].y < field(body[i - 1].x, body[i - 1].z) - radius * 1.85f;
    if (i && depthOf(p) > -radius * 1.3f && !followed) hide[hides++] = i;
    if (ready && !away) lee[lees++] = i;
    ready = !away;
  }
  int from = 0, to = 0;
  char used[JOINTS + 1] = {1};
  for (int k = 0; k < hides; k++) used[hide[k]] = used[hide[k] - 1] = 1;
  for (int k = 0; k < lees; k++) used[lee[k]] = used[lee[k] - 1] = 1;
  for (int i = 0; i < length; i++) if (used[i]) { plates(i, n, radius); to = i; }
  sentWords(AT_SHELL, from * 114, (to + 1 - from) * 114);
  frame->worm = (Vec){radius, open, n, 0};
  for (int k = 0; k < hides; k++) around(rings[hide[k]].p, rings[hide[k] - 1].p, radius * 1.45f);
  if (depthOf(body[0]) >= .5f) { around(body[0], body[0], radius * 1.7f); gape(n, radius, open); }
  for (int k = 0; k < lees; k++) for (int i = lee[k] - 1; i <= (int)lee[k]; i++) {
    const Hoop *g = &rings[i];
    for (int s = -1; s < 2; s += 2) { casting(add(g->p, mul(g->x, g->w * 1.1f * s)), radius * .75f); casting(add(g->p, mul(g->y, g->w * 1.1f * s)), radius * .75f); }
  }
  sent(AT_RINGS, length * 3);
  sent(AT_HIDE, (hides + 3) / 4);
  sent(AT_LEE, (lees + 3) / 4);
  vg_set_draw(D_HIDE, I_QUADS, n * 6, 0, hides);
  vg_set_draw(D_SPINES, I_QUADS, n * 6, 0, hides);
  vg_set_draw(D_HIDE_SHADE, I_QUADS, n * 3, 0, lees);
}
/* The shoulder plates under the rider's boots, only while someone stands there. */
static float underBoot(V p) {
  if (!shoulderReady) {
    for (int i = 0; i < N(shoulder); i++) for (int j = 0; j <= 56; j++) {
      float a = (j % 56) * TAU / 56;
      V normal = add(mul(rings[i].x, cs(a)), mul(rings[i].y, sine(a)));
      V e = add(rings[i].p, mul(normal, rings[i].w * hideScale(j % 56, a, i)));
      shoulder[i][j] = add(e, mul(rings[i].f, shellRadius * (.025f * sine(5 * a + i * .19f) + .019f * cs(12 * a + i * .32f))));
    }
    shoulderReady = 1;
  }
  float h = p.y - 1.1f;
  for (int i = 1; i < N(shoulder); i++) for (int j = 1; j < 57; j++) {
    V a = shoulder[i - 1][j - 1], b = shoulder[i - 1][j], c = shoulder[i][j], d = shoulder[i][j - 1];
    if (maxf(maxf(a.y, b.y), maxf(c.y, d.y)) < h) continue;
    h = probePlate(p, a, b, c, h); h = probePlate(p, c, d, a, h);
  }
  return h;
}
static void disc(float x, float y, float radius, U edge, U heart, float opacity) {
  frame->disc = (Vec){x, y, radius, opacity};
  frame->disc_edge = hue(edge); frame->disc_heart = hue(heart);
}

/* ---- The interface: a layer of 240 x 509 cells below the status icons, kept only where something is drawn ---- */
static U layer[MAX_TILES][256], sentLayer[MAX_TILES][256], place[MAX_TILES];
static short tileAt[3][32][15];
static int tiles, look, dimmed;
static U *cellAt(int x, int y) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return 0;
  short *t = &tileAt[look][y >> 4][x >> 4];
  if (!*t) {
    if (tiles >= MAX_TILES) return 0;
    memset(layer[tiles], 0, sizeof layer[0]);
    place[tiles] = x >> 4 | (y >> 4) << 8 | look << 16;
    *t = ++tiles;
  }
  return &layer[*t - 1][(y & 15) * 16 + (x & 15)];
}
static void glaze(int x, int y, U c, float strength) {
  U *p = cellAt(x, y);
  if (!p) return;
  U f = (int)(sat(strength) * 256), g = 256 - f, a = *p, even = c >> 16 | (c & 255) << 16, odd = (c >> 8 & 255) | 255u << 16;
  *p = ((((a & 0xff00ff) * g + even * f) >> 8) & 0xff00ff) | (((a >> 8 & 0xff00ff) * g + odd * f) & 0xff00ff00);
}
static void point(int x, int y, U c) { U *p = cellAt(x, y); if (p) *p = R(c) | G(c) << 8 | BL(c) << 16 | 255u << 24; }
static void dim(float a) { if (a > 0) { if (dimmed) frame->dims.y = a; else frame->dims.x = a; } }
static void metresLabel(int x, int y, const char *m) {
  frame->label = (Vec){x * 3, (y - 10) * 3 + VG_SAFE_TOP, 0, 0};
  look = 1;
  lettering(clamp(x - measure(m, 1) / 2, padL + 3, W - padR - measure(m, 1) - 3), y - 14, m, 7, 1, 0x483b31, TEXT_PLAIN, typeAge);
  look = 2;
  label(x, y - 14, m, 1, 1, PALE, 1);
  look = 0;
}
static void ui(void) {
  static int shown = -1;
  int w = W, h = H;
  float level = hor;
  const float s = 1.f / 3;
  if (mode != shown) { shown = mode; previousHint = 0; }
  memset(tileAt, 0, sizeof tileAt);
  tiles = 0;
  dimmed = mode == WALK;
  uiFactor = 3; W /= 3; H = VG_SAFE_H / 3; hor -= VG_SAFE_TOP;
  F *= s; mid *= s; hor *= s; stickX *= s; stickY *= s; downX *= s; downY *= s;
  labels();
  F *= 3; mid *= 3; hor = level;
  W = w; H = h; uiFactor = 1;
  U *heads = (U *)(rec + AT_LABELS);
  for (int i = 0; i < tiles; i++) {
    heads[i] = place[i];
    if (memcmp(sentLayer[i], layer[i], sizeof layer[0])) {
      memcpy(sentLayer[i], layer[i], sizeof layer[0]);
      memcpy((Rec *)vg_region(R_RECORDS) + AT_TILES + i * 64, layer[i], sizeof layer[0]);
      changed(R_RECORDS, (AT_TILES + i * 64) * 16, sizeof layer[0]);
    }
  }
  sentWords(AT_LABELS, 0, tiles);
  vg_set_draw(D_TILES, I_QUADS, tiles * 6, 0, 1);
}

/* ---- Dust in the air: what is in view of a box of specks that moves with the lens ---- */
static int hung, grains;
static void seen(float *x, float *y, float *z, V p) {
  float d = depthOf(p), s = F / maxf(.08f, d);
  *x = mid + lateral(p) * s; *y = hor + (cam.y - p.y) * s; *z = d;
}
static void motes(void) {
  static float chance[MAX_MOTES][4];
  static int ready;
  if (!ready) for (int i = ready = 0; i < MAX_MOTES; i++) {
    U s = hash(7121 * i + 33);
    chance[i][0] = randf(s); chance[i][1] = randf(s + 4); chance[i][2] = randf(s + 2); chance[i][3] = randf(s + 17);
  }
  ready = 1;
  float ox = (blownX * .39f - cam.x) / 58, oy = -.31f * time - cam.y, oz = (blownZ * .36f - cam.z) / 58;
  for (int i = 0; i < MAX_MOTES; i++) {
    float dx = fract(chance[i][0] + ox) * 58 - 29;
    if (absf(dx) > 27) continue;
    float dz = fract(chance[i][2] + oz) * 58 - 29;
    if (absf(dz) > 27 || dz * ca + dx * sa < 1.9f) continue;
    float dy = fract(chance[i][1] + (.51f * sine(.62f * time + i) + oy) / 26) * 26 - 13, x, y, z;
    if (dy < -.7f) continue;
    seen(&x, &y, &z, v(cam.x + dx, cam.y + dy, cam.z + dz));
    if (z < 2 || x < 2 || x >= W - 2 || y < 2 || y >= H - 2 || y > hor + 6) continue;
    float r = minf(1.86f, (.008f + .011f * chance[i][3]) * F / (z * scene_pixel));
    float w = ss(1.5f, 6, z) * ss(27, 21, z) * ss(13, 10, dy) * ss(29, 25, absf(dx)) * ss(29, 25, absf(dz));
    U *out = (U *)(rec + AT_MOTES) + MOTE_WORDS * hung++;
    _Float16 h[2] = {(_Float16)(.81f * w * (1 - .71f * paleDay)), (_Float16)r};
    out[0] = (U)(x * 32) | (U)(y * 32) << 16;
    out[1] = bits(z);
    memcpy(out + 2, h, 4);
  }
}
static void driven(int n) {
  static float chance[MAX_GRAINS][5];
  static int ready;
  if (!ready) for (int i = 0; i < MAX_GRAINS; i++) {
    chance[i][0] = randf(i); chance[i][1] = randf(i + 33); chance[i][2] = randf(i + 404); chance[i][3] = randf(i + 7424); chance[i][4] = randf(i + 99);
  }
  ready = 1;
  if (n > MAX_GRAINS) n = MAX_GRAINS;
  for (int i = 0; i < n; i++) {
    float dz = fract(chance[i][3] - cam.z / 24) * 24 + 1.35f;
    float dx = fract(chance[i][0] + ((.79f + .42f * chance[i][1]) * drift - cam.x) / 28) * 28 - 14;
    float dy = fract(chance[i][2] + (.63f * cs(time * 2 + i) - cam.y) / 13) * 13 - 7;
    float x, y, z, u, w, d;
    seen(&x, &y, &z, v(cam.x + dx, cam.y + dy, cam.z + dz));
    if (!(x > 1 && x <= W - 2 && y >= 0 && y < H - 1) || z < .02f) continue;
    seen(&u, &w, &d, v(cam.x + dx - .032f - .096f * gust, cam.y + dy + .022f * sine(i + time), cam.z + dz));
    Vec *out = (Vec *)rec + AT_GRAINS + 2 * grains++;
    float weight = (.15f + .31f * chance[i][4]) * storm;
    out[0] = (Vec){x, y, z, i % 4 ? weight : -weight};
    out[1] = (Vec){u, w, real(slant(u - x, w - y)), dz};
  }
}

/* ---- A frame ---- */
#define COPY(name, at, size) _Static_assert(sizeof name == size, #name); memcpy(&name, m + at, size);
#define FLAG(name, at, size) name = m[at];
#define FIELD(name, i, at) memcpy((float *)&name + i, m + at, 4);
/* The ground as the shaders read it, from any copy of the module's memory and on any thread. */
void scene_land(const uint8_t *m, U *out) {
#pragma push_macro("COPY")
#undef COPY
#define COPY(name, at, size) name##At = at,
  enum { SAND_WORLD };
#pragma pop_macro("COPY")
  const B *solids = m + solidAt;
  const Ground g = {(const float *)(m + elevAt), m + occludedAt, m + shadeAt, m + curveAt};
  for (int i = 0; i < MX * MZ; i++) out[i] = solids[i];
  for (int i = MX + 1; i < MX * (MZ - 1) - 1; i++) {
    float paler, lit = groundLight(g, i, 0, 0, &paler);
    out[i] |= (U)clamp((lit + (float)LIT_BASE) / (float)LIT_STEP + .5f, 0, 8191) << 8 | (U)clamp(paler / (float)DAY_STEP + .5f, 0, 2047) << 21;
  }
}
static void newWorld(const uint8_t *m) {
  SAND_WORLD
  const U *made = sim_land();
  if (made) memcpy(vg_region(R_LAND), made, sizeof elev);
  else scene_land(m, vg_region(R_LAND));
  memcpy(vg_region(R_HEIGHT), elev, sizeof elev);
  changed(R_LAND, 0, sizeof elev);
  changed(R_HEIGHT, 0, sizeof elev);
}
static int known = -1;
static void palette(void) {
  static float hour = -1;
  static int from, to;
  if (hour == progress && from == firstLight && to == secondLight) return;
  hour = progress; from = firstLight; to = secondLight;
  light(); pigments(); fabrics();
  sandLit = sand[103]; sandLee = sand[33]; dustHue = tint(sand[123], sun, .38f);
  ground();
  U pitch = vg_region_pitch(R_TONES);
  for (int j = 0; j < TONE_SKY; j++) {
    U *out = (U *)((B *)vg_region(R_TONES) + j * pitch), differs = 0;
    for (int i = 0; i < 256; i++) {
      U c = 0xff000000 | (j < 12 ? sandTone[i][j] : j < 20 ? rockTone[i][j - 12] : j == 20 ? deepRamp[i] : crestRamp[i]);
      differs |= out[i] ^ c;
      out[i] = c;
    }
    if (differs) changed(R_TONES, j * pitch, pitch);
  }
  Frame *f = frame;
  Vec *table = (Vec *)rec;
  for (int i = 0; i < 12; i++) table[AT_SANDS + i] = hue(sand[i ? i * 11 - 2 : 0]);
  for (int i = 0; i < 10; i++) f->stone[i] = hue(rock[i ? i * 13 - 3 : 0]);
  for (int i = 0; i < 16; i++) {
    U c = scaleInk[i];
    f->scales[i] = hue(c); f->scales[16 + i] = hue(tint(pen, c, .28f)); f->scales[32 + i] = hue(tint(c, sandLit, .56f)); f->scales[48 + i] = hue(tint(c, pen, .43f));
    f->shale[i] = hue(stoneInk[i]); f->shale[16 + i] = hue(tint(stoneInk[i], pen, .73f));
    f->shroud[i] = hue(shroud[i]);
  }
  f->scales[64] = hue(pen);
  for (int i = 0; i < 64; i++) table[AT_CLOTH + i] = hue(cloth[i / 8][i % 8]);
  for (int i = 0; i < 3; i++) {
    U c = tint(fog, rock[32], (.105f + .072f * i) * (1 - .39f * paleDay));
    f->ridge[i] = hue(c); f->ridge_edge[i] = hue(tint(c, rock[12], .08f + .042f * i));
  }
  f->sky_low = hue(skyA); f->sky_high = hue(skyB); f->fog = hue(fog); f->sun = hue(sun); f->pen = hue(pen); f->highlight = hue(highlight);
  f->dust_hue = hue(dustHue); f->sand_lit = hue(sandLit); f->sand_lee = hue(sandLee); f->cloth_low = hue(clothLow);
  U low = sand[42], high = tint(sand[109], fog, .47f);
  for (int i = 0; i < 29; i++) {
    U c = tint(low, high, i / 28.f);
    f->squalls[i] = (Vec){R(c) / 255.f, G(c) / 255.f, BL(c) / 255.f, 0};
  }
  f->storm_low = hue(low); f->storm_high = hue(high); f->grain_dark = hue(rock[8]);
}
/* The sky between two colours that depend only on the height above the horizon. */
static void skyTones(void) {
  static U was[3];
  const U now[3] = {skyA, skyB, skyMiddle};
  if (!memcmp(was, now, sizeof was)) return;
  memcpy(was, now, sizeof was);
  U pitch = vg_region_pitch(R_TONES), *low = (U *)((B *)vg_region(R_TONES) + TONE_SKY * pitch), *high = (U *)((B *)low + pitch);
  for (int i = 0; i < 255; i++) { low[i] = 0xff000000 | tint(skyA, skyB, i / 256.f); high[i] = 0xff000000 | tint(skyMiddle, skyB, i / 256.f); }
  low[255] = high[255] = 0xff37251b; /* under everything */
  changed(R_TONES, TONE_SKY * pitch, 2 * pitch);
}
/* The rows between the sky's bands, each short enough that its curves are straight, with the share of low air and the
 * darkness overhead. The bands lie at fixed places above the horizon; under the status icons they go on past its top. */
static void skyRows(void) {
  const float top = VG_SAFE_TOP, level = maxf(1, hor - top), end = frame->lip.w;
  for (int part = 0; part < 2; part++) for (int i = 0; i < PANES; i++) {
    Vec *out = (Vec *)rec + AT_SKY + (part * PANES + i) * SKY_ROWS;
    float open = frame->pane[i].z;
    for (int k = -SKY_ABOVE; k <= SKY_STRIPS - SKY_ABOVE; k++) {
      float y = k > 60 ? end : top + (k < 0 ? k * 24 : k <= 24 ? k * (.73f / 24) * level : (.73f + (k - 24) * (.27f / 36)) * level);
      y = part ? minf(y, open) : clamp(y, open - 4, end);
      float h = minf(1, (y - top - .5f) / level);
      *out++ = (Vec){y, ss(.73f, .999f, h) * .79f, .43f * ss(.8f, -.16f, h), 0};
    }
    out[0] = (Vec){end, 1, 0, 0}; out[1] = (Vec){H, 1, 0, 0};
  }
  sent(AT_SKY, 2 * PANES * SKY_ROWS);
}
/* noise() along a line: neighbours mostly share a cell. */
typedef struct { int a, b, known; float at[4]; } Cell;
static float along(Cell *c, float x, float y) {
  int a = (int)fl(x), b = (int)fl(y);
  if (!c->known || a != c->a || b != c->b) {
    U k = a + b * 4793;
    *c = (Cell){a, b, 1, {randf(k), randf(k + 1), randf(k + 4793), randf(k + 4794)}};
  }
  float f = ease(x - a), g = ease(y - b);
  return mix(mix(c->at[0], c->at[1], f), mix(c->at[2], c->at[3], f), g);
}
/* The random grid behind noise() around the eye. A row belongs to one line of the grid and starts anywhere; it is
 * written when that line comes near, and again before the eye leaves its middle. */
typedef struct { int line, from; } Kept;
static void lattice(int region, Kept *kept, int wide, int high, float x, float y, float reachX, float reachY) {
  int left = (int)fl(x - reachX) - 1, right = (int)fl(x + reachX) + 2, top = (int)fl(y - reachY) - 1, end = (int)fl(y + reachY) + 4;
  int spare = 24, pitch = vg_region_pitch(region), from = (left + right - wide) / 2;
  if (right - left > wide) { left = from; right = from + wide; }
  if (end - top > high) end = top + high;
  for (int line = top; line < end; line++) {
    int row = line & (high - 1);
    Kept *k = &kept[row];
    int held = k->line == line && left >= k->from && right <= k->from + wide;
    if (held && (absf(k->from - from) < (wide - right + left) / 2 - 24 || spare-- <= 0)) continue;
    *k = (Kept){line, from};
    uint16_t *out = (uint16_t *)((B *)vg_region(region) + row * pitch);
    for (int a = from; a < from + wide; a++) out[a & (wide - 1)] = (uint16_t)(randf(a + line * 4793) * 65535 + .5f);
    changed(region, row * pitch, wide * 2);
  }
}
static Kept bedRows[BEDS_H], chipRows[CHIPS_H];
static void shelves(void) {
  float side = maxf(absf(mid), absf(W - mid)) / F, r = 24.2f * __builtin_sqrtf(1 + side * side);
  lattice(R_BEDS, bedRows, BEDS_W, BEDS_H, (cam.x + .36f * cam.z) * 1.66f, cam.z * 3.16f, r * 1.765f, r * 3.16f);
  lattice(R_CHIPS, chipRows, CHIPS_W, CHIPS_H, cam.x * 6.1f + cam.z * 1.68f, cam.z * 12.4f, r * 6.33f, r * 12.4f);
}
/* Three far sheets of dunes, one height a column. */
static void crests(void) {
  U *out = vg_region(R_CRESTS);
  float highest = 1e9f, bottom = fl(clamp(hor + VG_SAFE_H * .23f, 0, H));
  if (bottom > 0) for (int l = 0; l < 3; l++) {
    Cell broad = {0}, bluff = {0}, crag = {0};
    float r = 1.f / (385 - l * 69), span = F * (.052f - .011f * l);
    for (int x = 0; x < W; x++) {
      float off = (x - mid) / F, u = sa + ca * off + cam.x * r, w = ca - sa * off + cam.z * r;
      float b = along(&bluff, 12 * u, 11 * w + 15 * l), h = along(&broad, 3.82f * u + 13 * l, 4 * w) + .35f * b + .09f;
      if (!l && b > .53f) h += ss(.53f, .89f, b) * (.42f + .58f * along(&crag, 71 * u, 57 * w));
      h = hor - span * h + l * .008f * F;
      /* 20 bits each, in steps of 1 / 256 of a row */
      U step = (U)(int)clamp(h * 256, 0, 1048575);
      if (!l) { out[2 * x] = step; out[2 * x + 1] = 0; }
      else if (l == 1) { out[2 * x] |= step << 20; out[2 * x + 1] = step >> 12; }
      else out[2 * x + 1] |= step << 8;
      highest = minf(highest, h);
    }
  }
  changed(R_CRESTS, 0, W * 8);
  frame->lip.z = clamp(fl(highest) - 1, 0, bottom);
  frame->lip.w = bottom;
}
/* The random grids under the storm's three sheets, for plume.frag. */
static const float weave[3][2] = {{.076f, .162f}, {.34f, 1.03f}, {.61f, 4.26f}};
static void storms(void) {
  static int held[3][2] = {{-99999, -99999}, {-99999, -99999}, {-99999, -99999}};
  if (frame->air.z <= 0) return;
  const int lines[3] = {64, 32, 128};
  const float near = minf(6, frame->air.w * .9f), far = frame->air.w + 15, push[3] = {.54f, 1, 1.08f}, bend[3] = {.04f * cam.z, .11f * cam.z, 0};
  uint32_t pitch = vg_region_pitch(R_SHEETS);
  for (int i = 0, row = 0; i < 3; row += lines[i++]) {
    float reach = i ? near : far, drifted = frame->air.x * push[i], left = -mid * ca / F + sa, right = (W - mid) * ca / F + sa;
    float x = cam.x + reach * minf(left, right) - drifted, y = (cam.y + (hor - H) / F * reach) * weave[i][1] + bend[i];
    /* Kept until the view leaves it, then centred again. */
    int left_ = (int)fl(x * weave[i][0]) - 1, end = left_ + 4 + (int)(reach * absf(right - left) * weave[i][0]), low = (int)fl(y) - 1, top = low + 6 + (int)(H / F * reach * weave[i][1]);
    int *from = held[i], keep = left_ >= from[0] && end <= from[0] + SHEETS_W && low >= from[1] && top <= from[1] + lines[i];
    if (!keep) { from[0] = (left_ + end - SHEETS_W) / 2; from[1] = top - low < lines[i] ? (low + top - lines[i]) / 2 : low; }
    frame->sheet[i] = (Vec){reach, drifted, row - from[1], -from[0]};
    if (keep) continue;
    for (int j = 0; j < lines[i]; j++) {
      uint16_t *out = (uint16_t *)((B *)vg_region(R_SHEETS) + (row + j) * pitch);
      for (int k = 0; k < SHEETS_W; k++) out[k] = (uint16_t)(randf(from[0] + k + (from[1] + j) * 4793) * 65535 + .5f);
    }
    changed(R_SHEETS, row * pitch, lines[i] * pitch);
  }
}
static void constants(void) {
  Frame *f = frame;
  f->cam = vec(cam, F);
  f->lens = (Vec){mid, hor, ca, sa};
  f->view = (Vec){W, H, scene_pixel, scene_pen};
  f->clock = (Vec){time, wind, blownX, blownZ};
  f->air = (Vec){drift, gust, inStorm() && mode != TITLE ? storm : 0, depthOf(hero.p)};
  f->light = (Vec){amberLight, paleDay, day, storm * storm * (.79f + .29f * gust)};
  f->strike = (Vec){impact.x, impact.z, hitRadius, breakingSand()};
  f->rupture = (Vec){ruptureTime(), warningSpan, bankX, bankZ};
  /* What the shadows need to know of the moving sand. */
  int breach = beast.state == BREACH, still = mode == DEAD;
  f->beast = (Vec){beast.p.x, beast.p.z, still ? 0 : beast.alpha * (breach ? ss(.33f, 0, beast.age) : 1), hitRadius + 21 * (beast.age - .074f)};
  f->heading = (Vec){beast.dir.x, beast.dir.z, breach && !still ? ss(1.45f, .2f, beast.age) : 0, beast.age * 13};
  f->lure = (Vec){lure.x, lure.z, still ? 0 : life, 0};
  f->lip.x = lipX; f->lip.y = lipZ;
  f->sky_middle = hue(skyMiddle);
  f->disc_edge.w = orbit * F;
  f->gale = (Vec){1 / (f->air.w - .4f), -.4f / (f->air.w - .4f), .31f * f->light.w, 1.81f * f->light.w};
  /* The cover counts in steps of 1 / 256 and is at most 4.315 times this sum: a thinner storm shows only on the dust and the label, which look at air.z. */
  f->dims.w = (f->gale.z + f->gale.w) * 4.32f * 256 >= .99f;
  storms();
  f->turns = (Vec){3, 5, 6, 8};
}
void scene_open(void) {
  uint16_t *ix = vg_range(VG_INDEX);
  static const int corner[6] = {0, 1, 2, 2, 3, 0}, side[12] = {0, 1, 3, 3, 2, 0, 0, 2, 4, 3, 1, 5};
  for (int q = 0; q < QUADS; q++) for (int k = 0; k < 6; k++) *ix++ = q * 4 + corner[k];
  for (int j = 0; j < 48; j++) for (int i = 0; i < 48; i++) {
    int a = j * BANK_SIDE + i, at[4] = {a, a + 1, a + BANK_SIDE + 1, a + BANK_SIDE};
    for (int k = 0; k < 6; k++) *ix++ = at[corner[k]];
  }
  for (int q = 0; q < 8; q++) for (int k = 0; k < 12; k++) *ix++ = q * 6 + side[k];
  for (int c = 0; c < 4; c++) {
    int n = c == 3 ? 9 : rockSides[c], levels = c == 3 ? 6 : rockLevels[c];
    for (int j = 0; j < levels; j++) for (int i = 0; i < n; i++) {
      int a = j * 32 + i, at[4] = {a, a + 1, a + 33, a + 32};
      for (int k = 0; k < 6; k++) *ix++ = at[corner[k]];
    }
    for (int i = 0; i < n; i++) { *ix++ = levels * 32 + i; *ix++ = levels * 32 + i + 1; *ix++ = 576 + i + 1; }
    /* The tip can fold over, so its sides are drawn from behind too. */
    for (int i = 0; i < n; i++) { *ix++ = levels * 32 + i + 1; *ix++ = levels * 32 + i; *ix++ = 576 + i + 1; }
  }
  vg_dirty(VG_INDEX, 0, (char *)ix - (char *)vg_range(VG_INDEX));
  static Rec lists[AT_TILES];
  rec = lists;
  frame = vg_region(R_FRAME);
  known = -1;
  for (int i = 0; i < BEDS_H; i++) bedRows[i].line = -99999;
  for (int i = 0; i < CHIPS_H; i++) chipRows[i].line = -99999;
  clearanceTime = clearanceSlope = 0;
}
void scene_frame(const uint8_t *m) {
  int world;
  memcpy(&world, m + SAND_WORLD_SEED, 4);
  if (world != known) { newWorld(m); known = world; }
  SAND_COPY
  W = VG_W; H = VG_SAFE_H;
  downX *= 720.f / 494; stickX *= 720.f / 494; downY *= 1528.f / 1049; stickY *= 1528.f / 1049;
  faces = tubes = cells = lines = dots = puffs = shards = specks = hides = lees = shadowFaces = shadowTubes = capes = 0;
  memset(nrock, 0, sizeof nrock);
  streamed = 0;
  memset(frame->places, 0, sizeof frame->places);
  for (int i = 0; i < D_COUNT; i++) vg_set_draw(i, 0, 0, 0, 0);
  frame->dims = (Vec){0, 0, flash > .01f && mode == WALK ? flash : 0, 0};
  sweepRocks();
  frame->disc.w = 0;
  frame->label.x = 0;
  castL = castT = 1e9f; castR = castB = -1e9f;
  for (int i = 0; i < ROOFS; i++) roof[i] = H;
  camera();
  /* The camera frames the part below the status icons. All that is drawn in it counts rows from the top of the glass. */
  hor += VG_SAFE_TOP; H = VG_H;
  palette(); sky(); skyTones(); crests(); shelves(); dunes(); pebbles();
  paint = CRAG; stones(); sendRocks();
  int mounted = beast.state == RIDE && boarding < .06f;
  if (!mounted) figureLight();
  paint = CHIP; tracks(); paint = HIDE; worm();
  if (mounted) figureLight();
  constants();
  hung = grains = 0;
  motes();
  if (frame->air.z > 0) driven((int)(MAX_GRAINS * storm));
  sentWords(AT_MOTES, 0, hung * MOTE_WORDS); sent(AT_GRAINS, grains * 2);
  ui();
  if (capes) sent(AT_CAPE, 169);
  sent(AT_TUBES, tubes * 2); sentWords(AT_FACES, 0, faces * FACE_WORDS); sent(AT_PUFFS, puffs * 2); sent(AT_LINES, lines * 2); sent(AT_DOTS, dots);
  sentWords(AT_PEBBLES, 0, shards * PEBBLE_WORDS); sent(AT_MARKS, specks);
  sendRoof(); skyRows(); sendCast();
  sent(AT_CLOTH, 64 + 12);
  changed(R_FRAME, 0, 4096); changed(R_RECORDS, 0, streamed * 16);
  sendChanges();
  vg_set_draw(D_CAPE, I_QUADS, capes * 6, 0, 1);
  vg_set_draw(D_TUBES, I_TUBE, 96, 0, tubes);
  vg_set_draw(D_FACES, I_QUADS, faces * 6, 0, 1);
  vg_set_draw(D_PEBBLES, I_QUADS, 30, 0, shards < VG_INSTANCES ? shards : VG_INSTANCES);
  vg_set_draw(D_PUFFS, I_QUADS, puffs * 6, 0, 1);
  vg_set_draw(D_LINES, I_QUADS, lines * 6, 0, 1);
  vg_set_draw(D_DOTS, I_QUADS, dots * 6, 0, 1);
  vg_set_draw(D_MARKS, I_QUADS, specks * 6, 0, 1);
  vg_set_draw(D_CAPE_SHADE, I_QUADS, shadowTubes ? capes * 6 : 0, 0, 1);
  vg_set_draw(D_TUBE_SHADE, I_TUBE, 96, 0, shadowTubes);
  vg_set_draw(D_FACE_SHADE, I_QUADS, shadowFaces * 6, 0, 1);
  vg_set_draw(D_MOTES, I_QUADS, hung * 6, 0, 1);
  vg_set_draw(D_GRAINS, I_QUADS, grains * 6, 0, 1);
  vg_set_draw(D_SKY, I_QUADS, (SKY_STRIPS + 1) * 6, 0, PANES);
  vg_set_draw(D_OPEN, I_QUADS, SKY_STRIPS * 6, 0, PANES);
  vg_set_draw(D_STORM, I_QUADS, frame->dims.w > 0 || frame->air.z > 0 ? 6 : 0, PANES, 1);
  vg_set_draw(D_EDGES, I_QUADS, 6, 0, PANES);
  vg_set_draw(D_PLAIN, I_QUADS, 6, 0, PANES);
  vg_set_draw(D_INK, I_QUADS, 6, 0, PANES);
  vg_set_draw(D_UNDER, I_QUADS, frame->dims.x > 0 ? 6 : 0, 0, 1);
  int over = frame->dims.y > 0, flash = frame->dims.z > 0;
  vg_set_draw(D_OVER, I_QUADS, over || flash ? 6 : 0, over ? 1 : 2, over + flash);
  scene_counts[0] = faces; scene_counts[1] = tubes; scene_counts[2] = cells; scene_counts[4] = puffs; scene_counts[5] = dots; scene_counts[6] = lines; scene_counts[7] = tiles;
}
