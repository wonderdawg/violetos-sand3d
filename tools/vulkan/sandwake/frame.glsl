/* Per-frame constants, record access and the reference's own arithmetic. */
#extension GL_GOOGLE_include_directive : require
#include "shared.h"
/* What a pixel shows. Kept in alpha for the ink. Same order as the reference. */
#define AIR 0
#define DUNE 1
#define LEE 2
#define FLOOR 3
#define CAST 4
#define CRAG 5
#define HIDE 6
#define SUIT 7
#define SHAWL 8
#define DUST 9
#define CHIP 10
layout(set = 0, binding = 0, std140) uniform Frame {
  vec4 cam;       /* eye, focal length in pixels */
  vec4 lens;      /* centre x, horizon y, cos and sin of the orbit */
  vec4 view;      /* width, height, pixels per reference pixel, strength of the outer half of the ink */
  vec4 clock;     /* time, wind, blownX, blownZ */
  vec4 air;       /* drift, gust, storm (0 = clear), distance to the walker */
  vec4 light;     /* amber, pale day, day, storm density */
  vec4 strike;    /* impact x and z, hit radius, 1 while sand is breaking */
  vec4 rupture;   /* rupture time, warning span, first bank x and z */
  vec4 beast;     /* x, z, how much sand it lifts, how far the wave of its breach has run */
  vec4 heading;   /* x, z, how much the ground still rings after a breach, and the phase of that */
  vec4 lure;      /* x, z, life, animation phase */
  vec4 lip;       /* sun slope x and z; rows where the far dunes and what lies below them begin */
  vec4 worm;      /* radius, opening, points around, 0 */
  vec4 dims;      /* under the interface, arrival, flash, 1 while the storm is thick enough to change a colour */
  vec4 disc;      /* setting sun: x, y, radius, opacity */
  vec4 sky_low, sky_high, sky_middle, fog, sun, pen, highlight, dust_hue, sand_lit, sand_lee, cloth_low, disc_edge /* and the sky turn in pixels */, disc_heart;
  vec4 storm_low, storm_high, grain_dark;
  vec4 ridge[3], ridge_edge[3];
  vec4 stone[10];
  vec4 scales[65]; /* the plates' sixteen tones: plain, near a crack, in the sun, in a groove; then the pen */
  vec4 shale[32]; /* basalt's sixteen tones, plain and along a vein */
  vec4 shroud[16];
  vec4 squalls[29]; /* the storm's colours, 0 to 1 */
  vec4 gale;       /* the storm's cover: how distance nears the walker, slope and start; its thickness, least and by density */
  vec4 curtain[3];   /* the storm's sheets: distance, drift, and the corner of each one's random grid */
  vec4 still;      /* the table of moving sand: first column and row on the grid, and its width */
  vec4 turns;      /* 3, 5, 6, 8: loop counts the compiler cannot know, so it keeps one copy of the body */
  vec4 label;      /* where the distance label looks at the sky behind it */
  vec4 pane[PANES + 1]; /* parts of the screen side by side: left, right, and the row above which there is only sky; then all of it */
  vec4 shadowed;      /* where cast shadows may lie in the picture: middle, half its size */
  ivec4 places[LISTS / 4]; /* where each list starts this frame, in records */
};
/* The tiles stay where the processor's lists end. */
const int TILES_AT = AT_TILES;
#undef AT_TILES
#define AT_TILES TILES_AT
#undef AT_CELLS
#define AT_CELLS places[0].x
#undef AT_BANK
#define AT_BANK places[0].y
#undef AT_ROCKS
#define AT_ROCKS places[0].z
#undef AT_TUBES
#define AT_TUBES places[0].w
#undef AT_FACES
#define AT_FACES places[1].x
#undef AT_CAPE
#define AT_CAPE places[1].y
#undef AT_RINGS
#define AT_RINGS places[1].z
#undef AT_MOUTH
#define AT_MOUTH places[1].w
#undef AT_HIDE
#define AT_HIDE places[2].x
#undef AT_LEE
#define AT_LEE places[2].y
#undef AT_PUFFS
#define AT_PUFFS places[2].z
#undef AT_LINES
#define AT_LINES places[2].w
#undef AT_DOTS
#define AT_DOTS places[3].x
#undef AT_PEBBLES
#define AT_PEBBLES places[3].y
#undef AT_MARKS
#define AT_MARKS places[3].z
#undef AT_LABELS
#define AT_LABELS places[3].w
#undef AT_CLOTH
#define AT_CLOTH places[4].x
#undef AT_SWELL
#define AT_SWELL places[4].y
#undef AT_MOTES
#define AT_MOTES places[4].z
#undef AT_GRAINS
#define AT_GRAINS places[4].w
#undef AT_SHELL
#define AT_SHELL places[5].x
#undef AT_SKY
#define AT_SKY places[5].y
#undef AT_SANDS
#define AT_SANDS (AT_CLOTH + 64)
#define TAU 6.28318531
#define PI 3.14159265
const float NEAR = 0.08;
float sat(float x) { return clamp(x, 0.0, 1.0); }
float ease(float a) { a = sat(a); return a * a * (3.0 - 2.0 * a); }
float ss(float a, float b, float v) { return ease((v - a) / (b - a)); }
float sine(float x) { float t = fract(x * (1.0 / TAU) + 0.5) * 2.0 - 1.0; t = 4.0 * t * (1.0 - abs(t)); return t * (0.775 + 0.225 * abs(t)); }
float cs(float x) { return sine(x + PI * 0.5); }
uint hash(uint n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; return n ^ (n >> 16); }
float randf(uint n) { return float(hash(n) >> 8) * (1.0 / 16777216.0); }
float randi(int n) { return randf(uint(n)); }
float noise(float x, float y) {
  int a = int(floor(x)), b = int(floor(y));
  float f = ease(x - float(a)), g = ease(y - float(b));
  int k = a + b * 4793;
  return mix(mix(randi(k), randi(k + 1), f), mix(randi(k + 4793), randi(k + 4794), f), g);
}
/* Colours are 0 to 255 and mix in whole steps, as the reference's integers do. */
vec3 tint(vec3 a, vec3 b, float t) { float f = floor(sat(t) * 256.0); return floor((a * (256.0 - f) + b * f) * (1.0 / 256.0)); }
float mist(float z) { return 0.59 * ss(7.0, 169.0, z) + 0.32 * ss(8.0, 82.0, z); }
vec3 haze(vec3 c, float z) { return tint(c, fog.rgb, mist(z)); }
/* A colour in the mist for the target, which rounds where the reference cuts. */
vec3 misted(vec3 c, float mist) { float f = floor(mist * 256.0) / 256.0; return c * ((1.0 - f) / 255.0) + (fog.rgb * f - 0.498) / 255.0; }
vec3 rgb(uint c) { return vec3((c >> 16) & 255u, (c >> 8) & 255u, c & 255u); }
vec3 rock(int i) { return stone[min(9, (i + 3) / 13)].rgb; }
vec3 unit(vec3 a) { return a / sqrt(max(dot(a, a), 0.00000001)); }
