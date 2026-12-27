/* Sizes and places both C and the shaders use. Records are in units of vec4 inside one arena region. */
#ifndef SANDWAKE_SHARED_H
#define SANDWAKE_SHARED_H
#define MAP_X 448          /* the reference's 1 m height grid */
#define MAP_Z 1610
#define BANK_SIDE 49       /* broken sand: 16 m at 3 points a metre */
#define PLUME_W 181        /* storm density, one sample every 4 pixels */
#define PLUME_H 401
#define SHEETS_W 64        /* the random grids of the storm's three sheets, 64, 32 and 128 lines */
#define SHEETS_H 224
/* What a square of 2 x 2 pixels is, 0 to 1. The last pass writes it as its depth, and the ink goes where that is below a half. */
#define EDGE_INK 0.0       /* there may be an edge in it */
#define EDGE_NONE 0.8
#define EDGE_CAST 1.0      /* all in shadow */
#define VIEW_W 720
#define TONES 24           /* 12 sands, 8 stones, 2 broken edges, in 256 distance bands */
#define TONE_SKY 22        /* the sky's darker and lighter side, by its share of low air */
#define SKY_ABOVE 3        /* bands of 24 pixels under the status icons, above the rest of the sky */
#define SKY_STRIPS (SKY_ABOVE + 61)
#define SKY_ROWS (SKY_STRIPS + 3)   /* between the bands, and the two of one more band below the sky */
#define ROOFS 45           /* strips of 16 pixels across, each with the row above which there is only sky */
#define PANES 4            /* the same in few wide parts: thin ones cost the phone more than they save */
#define LIT_BASE 128.0     /* packed light of the dunes */
#define LIT_STEP (384.0 / 8192.0)
#define DAY_STEP (32.0 / 2048.0)
#define BEDS_W 256         /* the reference's random grid near the eye, wrapping: beds of stone */
#define BEDS_H 256
#define CHIPS_W 512        /* and the chips in them */
#define CHIPS_H 1024

#define MAX_CELLS 16384    /* two draws of 8192 */
#define MAX_ROCKS 768
#define ROCK_POINTS 409600  /* finished rock corners, kept until the store is full */
#define MAX_TUBES 640
#define MAX_FACES 4096
#define FACE_WORDS 7       /* a face: two words for its first corner, one and a part of the sixth for each other, then colour, kind and scale */
#define FACE_STEP 4096.0   /* the first corner is 21 bits an axis from the eye, in steps of 1 / 4096 m; the others 13 bits from there, in steps that fit */
#define MAX_RINGS 96
#define SHELL_REACH 8.0    /* a point of the shell lies within this of its ring's middle */
#define MAX_PUFFS 640
#define MAX_LINES 2048
#define MAX_DOTS 6144
#define MAX_PEBBLES 1536
#define PEBBLE_WORDS 9     /* a pebble: its tip and colour, then five corners from there, 10 bits an axis */
#define PEBBLE_STEP 3400.0
#define MOTE_WORDS 3       /* place in 1 / 32 pixels, distance, weight with radius */
#define MAX_TILES 512      /* interface tiles of 16 x 16 cells */

/* The processor's lists have these places. Each frame sends them packed one behind the other, all but the tiles,
 * and the shaders find each one's start among the frame's constants: one transfer in place of twenty. */
#define LISTS 24
#define AT_CELLS 0
#define AT_BANK (AT_CELLS + MAX_CELLS / 4)
#define AT_ROCKS (AT_BANK + BANK_SIDE * BANK_SIDE)
#define AT_TUBES (AT_ROCKS + MAX_ROCKS * 2)
#define AT_FACES (AT_TUBES + MAX_TUBES * 2)
#define AT_CAPE (AT_FACES + MAX_FACES * FACE_WORDS / 4)
#define AT_RINGS (AT_CAPE + 13 * 13)
#define AT_MOUTH (AT_RINGS + MAX_RINGS * 3)    /* five rings of 57 */
#define AT_HIDE (AT_MOUTH + 5 * 57)     /* rings joined to the one before */
#define AT_LEE (AT_HIDE + MAX_RINGS / 4)       /* the same, for its shadow */
#define AT_PUFFS (AT_LEE + MAX_RINGS / 4)
#define AT_LINES (AT_PUFFS + MAX_PUFFS * 2)
#define AT_DOTS (AT_LINES + MAX_LINES * 2)
#define AT_PEBBLES (AT_DOTS + MAX_DOTS)
#define AT_MARKS (AT_PEBBLES + MAX_PEBBLES * 6)    /* pebbles too small for a shape */
#define AT_LABELS (AT_MARKS + MAX_PEBBLES)
#define AT_CLOTH (AT_LABELS + MAX_TILES)   /* eight fabrics in eight lights */
#define AT_SANDS (AT_CLOTH + 64)
#define AT_SWELL (AT_SANDS + 12)       /* moving sand on the 1 m grid: its height and light */
#define SWELLS 16384
#define MAX_MOTES 2350     /* dust in the air, then what a storm drives past the lens */
#define MAX_GRAINS 1740
#define AT_MOTES (AT_SWELL + SWELLS / 2)
#define AT_GRAINS (AT_MOTES + MAX_MOTES * 2)
#define AT_SKY (AT_GRAINS + MAX_GRAINS * 2)
#define AT_SHELL (AT_SKY + 2 * PANES * SKY_ROWS)   /* rings of 57: place and light, two words each */
#define AT_TILES (AT_SHELL + MAX_RINGS * 57 / 2)
#define AT_END (AT_TILES + MAX_TILES * 64)

/* A pipeline draws several parts; a push constant says which. */
#define PART_TUBES 0       /* flat-coloured things */
#define PART_FACES 1
#define PART_LINES 2
#define PART_DOTS 3
#define PART_PEBBLES 4
#define PART_HIDE 0        /* the worm */
#define PART_MOUTH 1
#define PART_SPINES 2
#define PART_FLAT 0        /* rocks */
#define PART_FINE 1
#define PART_DUNES 0       /* the ground */
#define PART_BANK 1
#define PART_CAPE_SHADE 2  /* shadows; tubes and faces as above */
#define PART_HIDE_SHADE 3
#define PART_MOTES 0       /* the air */
#define PART_GRAINS 1
#define PART_COVER 2
#define PART_MARKS 0       /* tints of the scene */
#endif
