#include "regions.h"
#define PAGES(bytes) (((bytes) + 4095) & ~4095)
/* What changes every frame lies together, so that it goes over in one piece. */
enum { TONES_AT = 0, CRESTS_AT = TONES_AT + PAGES(TONES * 1024), SHEETS_AT = CRESTS_AT + PAGES(VIEW_W * 8), FRAME_AT = SHEETS_AT + PAGES(SHEETS_W * SHEETS_H * 2),
       RECORDS_AT = FRAME_AT + 4096, LAND_AT = RECORDS_AT + PAGES(AT_END * 16), HEIGHT_AT = LAND_AT + PAGES(MAP_X * MAP_Z * 4),
       BEDS_AT = HEIGHT_AT + PAGES(MAP_X * MAP_Z * 4), CHIPS_AT = BEDS_AT + BEDS_W * BEDS_H * 2, ROCKS_AT = CHIPS_AT + CHIPS_W * CHIPS_H * 2 };
const VgRegion vg_regions[] = {
    [R_FRAME] = {"frame", VG_UNIFORMS, FRAME_AT, 4096, 0, 0, 0},
    [R_TONES] = {"tones", VG_IMAGE, TONES_AT, PAGES(TONES * 1024), 256, TONES, VK_FORMAT_B8G8R8A8_UNORM},
    [R_RECORDS] = {"records", VG_STORAGE, RECORDS_AT, PAGES(AT_END * 16), 0, 0, 0},
    [R_LAND] = {"land", VG_STORAGE, LAND_AT, PAGES(MAP_X * MAP_Z * 4), 0, 0, 0},
    [R_HEIGHT] = {"height", VG_STORAGE, HEIGHT_AT, PAGES(MAP_X * MAP_Z * 4), 0, 0, 0},
    [R_CRESTS] = {"crests", VG_IMAGE, CRESTS_AT, PAGES(VIEW_W * 8), VIEW_W, 1, VK_FORMAT_R32G32_UINT},
    [R_BEDS] = {"beds", VG_IMAGE, BEDS_AT, BEDS_W * BEDS_H * 2, BEDS_W, BEDS_H, VK_FORMAT_R16_UNORM},
    [R_CHIPS] = {"chips", VG_IMAGE, CHIPS_AT, CHIPS_W * CHIPS_H * 2, CHIPS_W, CHIPS_H, VK_FORMAT_R16_UNORM},
    [R_SHEETS] = {"sheets", VG_IMAGE, SHEETS_AT, PAGES(SHEETS_W * SHEETS_H * 2), SHEETS_W, SHEETS_H, VK_FORMAT_R16_UNORM},
    [R_ROCKS] = {"rocks", VG_STORAGE, ROCKS_AT, ROCK_POINTS * 16, 0, 0, 0},
};
const unsigned vg_region_count = sizeof vg_regions / sizeof *vg_regions;
