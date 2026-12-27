/* The arena, the draw records and the per-frame constants of one Sandwake frame. */
#ifndef SANDWAKE_REGIONS_H
#define SANDWAKE_REGIONS_H
#include "vg.h"
#include "shared.h"
enum { R_TONES, R_CRESTS, R_SHEETS, R_FRAME, R_RECORDS, R_LAND, R_HEIGHT, R_BEDS, R_CHIPS, R_ROCKS }; /* in the order they lie */
enum { D_CAPE, D_TUBES, D_FACES, D_MOUTH, D_HIDE, D_SPINES, D_ROCKS, /* four sizes of column */
       D_FLAT_ROCKS = D_ROCKS + 4, D_SCREE, D_BANK, D_DUNES, D_FAR_DUNES, D_PEBBLES, D_PUFFS, D_LINES, D_DOTS, D_MARKS,
       D_CAPE_SHADE, D_TUBE_SHADE, D_FACE_SHADE, D_HIDE_SHADE, D_MOTES, D_GRAINS, D_TILES, D_UNDER, D_OVER, D_PLAIN, D_INK, D_SKY, D_OPEN, D_STORM, D_EDGES, D_COUNT };
/* Index patterns, written once. */
#define QUADS 8192
enum { I_QUADS = 0, I_BANK = QUADS * 6, I_TUBE = I_BANK + 48 * 48 * 6, I_ROCKS = I_TUBE + 96 };

typedef struct { float x, y, z, w; } Vec;
/* Same order as frame.glsl. */
typedef struct {
  Vec cam, lens, view, clock, air, light, strike, rupture, beast, heading, lure, lip, worm, dims, disc;
  Vec sky_low, sky_high, sky_middle, fog, sun, pen, highlight, dust_hue, sand_lit, sand_lee, cloth_low, disc_edge, disc_heart;
  Vec storm_low, storm_high, grain_dark, ridge[3], ridge_edge[3];
  Vec stone[10], scales[65], shale[32], shroud[16], squalls[29], gale, sheet[3], still, turns, label, pane[PANES + 1], cast;
  int places[LISTS];
} Frame;
#endif
