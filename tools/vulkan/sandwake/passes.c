/* The recorded frame: storm density, scene with depth, cast shadows, then ink, air and interface on the target. */
#include "vg_vulkan.h"
#include "regions.h"
#include <stdio.h>
#include <stdlib.h>
#include "cape_frag.h"
#include "cape_vert.h"
#include "edges_frag.h"
#include "flat_frag.h"
#include "ground_frag.h"
#include "ground_vert.h"
#include "ink_frag.h"
#include "marks_frag.h"
#include "marks_vert.h"
#include "motes_frag.h"
#include "motes_vert.h"
#include "open_frag.h"
#include "plain_frag.h"
#include "plume_frag.h"
#include "puffs_frag.h"
#include "puffs_vert.h"
#include "ridge_frag.h"
#include "rocks_frag.h"
#include "rocks_vert.h"
#include "shade_vert.h"
#include "shadow_frag.h"
#include "sky_vert.h"
#include "strip_vert.h"
#include "things_vert.h"
#include "tiles_frag.h"
#include "tiles_vert.h"
#include "tubes_vert.h"
#include "worm_frag.h"
#include "worm_vert.h"

enum { COLOR = VK_FORMAT_R8G8B8A8_UNORM, DEPTH = VK_FORMAT_D32_SFLOAT, MASK = VK_FORMAT_R8_UNORM, DENSITY = VK_FORMAT_R16G16_SFLOAT, FINAL = VK_FORMAT_B8G8R8A8_UNORM, MARKED = VK_FORMAT_D16_UNORM };
static VkImage scene, depth, mask, plume, edges, marked;
static VkImageView sceneV, depthV, maskV, plumeV, edgesV, markedV;
static VkPipelineLayout layout;
static VkDescriptorSet set;
/* What a draw does with the pixels it covers. */
enum { SOLID, TUBES, STONE, TINT, BACK, SHADOW, OVER, LAYER, PLAIN, INK };
static VkPipeline make(VkShaderModule v, VkShaderModule f, int how) {
  VgPipeline p = {.vertex = v, .fragment = f, .layout = layout, .color = COLOR, .depth = DEPTH, .depth_test = 1, .compare = VK_COMPARE_OP_GREATER_OR_EQUAL};
  /* The scene's alpha holds each pixel's kind for the ink: tints leave it alone. */
  VkPipelineColorBlendAttachmentState keep = {VK_TRUE, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_ADD, 7};
  if (how <= STONE) { p.depth_write = 1; p.compare = VK_COMPARE_OP_GREATER; }
  if (how == TUBES) p.cull = VK_CULL_MODE_FRONT_BIT; /* the far side of a closed tube, by its index order: always hidden, and half the triangles */
  if (how == STONE) p.cull = VK_CULL_MODE_BACK_BIT; /* the same */
  if (how == TINT) { p.blend = VG_CUSTOM; p.custom = keep; }
  if (how == SHADOW) { p.color = MASK; p.depth = 0; p.depth_test = 0; p.blend = VG_ADD; }
  if (how >= OVER) { p.color = FINAL; p.depth = MARKED; p.depth_test = how == INK; p.depth_write = how == PLAIN; p.compare = VK_COMPARE_OP_GREATER; p.blend = how >= PLAIN ? VG_REPLACE : how == LAYER ? VG_PREMULTIPLIED : VG_ALPHA; }
  return vg_pipeline(&p);
}
static VkPipeline storm, edging, plain, ink, open, things, tubes, cape, worm, rocks, ground, puffs, marks, sky, shade, air, tiles;
void vg_setup(void) {
  const VkImageUsageFlags drawn = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  scene = vg_private_image(VG_W, VG_H, COLOR, drawn, &sceneV);
  depth = vg_private_image(VG_W, VG_H, DEPTH, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &depthV);
  mask = vg_private_image(VG_W, VG_H, MASK, drawn, &maskV);
  plume = vg_private_image(PLUME_W, PLUME_H, DENSITY, drawn, &plumeV);
  edges = vg_private_image(VG_W / 2, VG_H / 2, MASK, drawn, &edgesV);
  marked = vg_private_image(VG_W, VG_H, MARKED, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, &markedV);
  VkSampler near = vg_sampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE), soft = vg_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE),
      around = vg_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT);
  const VkShaderStageFlags V = VK_SHADER_STAGE_VERTEX_BIT, P = VK_SHADER_STAGE_FRAGMENT_BIT;
  const VkDescriptorType image = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, data = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  const VkImageLayout read = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
#define PART(r) VG_ARENA_RANGE, vg_regions[r].offset, vg_regions[r].bytes, 0, 0, 0
  VgBinding b[] = {
      {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, V | P, PART(R_FRAME)}, {1, data, V, PART(R_HEIGHT)}, {2, data, V, PART(R_LAND)},
      {3, data, V, PART(R_RECORDS)}, {4, data, V | P, PART(R_RECORDS)},
      {5, image, P, 0, 0, 0, vg_region_view(R_TONES), near, VK_IMAGE_LAYOUT_GENERAL}, {6, image, V | P, 0, 0, 0, sceneV, soft, read},
      {7, image, V | P, 0, 0, 0, depthV, near, read}, {8, image, P, 0, 0, 0, maskV, soft, read}, {9, image, V | P, 0, 0, 0, plumeV, soft, read}, {10, data, V, PART(R_ROCKS)},
      {11, image, P, 0, 0, 0, vg_region_view(R_SHEETS), soft, VK_IMAGE_LAYOUT_GENERAL},
      {12, image, P, 0, 0, 0, edgesV, near, read}, {13, image, P, 0, 0, 0, vg_region_view(R_CRESTS), near, VK_IMAGE_LAYOUT_GENERAL},
      {14, image, P, 0, 0, 0, vg_region_view(R_BEDS), around, VK_IMAGE_LAYOUT_GENERAL}, {15, image, P, 0, 0, 0, vg_region_view(R_CHIPS), around, VK_IMAGE_LAYOUT_GENERAL}};
  VkDescriptorSetLayout sl;
  set = vg_set(b, 16, &sl);
  layout = vg_layout(&sl, 1, V | P, 4);
  /* The phone keeps every pipeline in 256 KiB, so one pipeline draws all parts of a kind. */
  VkShaderModule flat = VG_SHADER(flat_frag);
  things = make(VG_SHADER(things_vert), flat, SOLID);
  tubes = make(VG_SHADER(tubes_vert), flat, TUBES);
  cape = make(VG_SHADER(cape_vert), VG_SHADER(cape_frag), SOLID);
  worm = make(VG_SHADER(worm_vert), VG_SHADER(worm_frag), SOLID);
  rocks = make(VG_SHADER(rocks_vert), VG_SHADER(rocks_frag), STONE);
  ground = make(VG_SHADER(ground_vert), VG_SHADER(ground_frag), SOLID);
  puffs = make(VG_SHADER(puffs_vert), VG_SHADER(puffs_frag), SOLID);
  marks = make(VG_SHADER(marks_vert), VG_SHADER(marks_frag), TINT);
  VkShaderModule clipped = VG_SHADER(strip_vert), strips = VG_SHADER(sky_vert);
  sky = make(strips, VG_SHADER(ridge_frag), BACK);
  shade = make(VG_SHADER(shade_vert), VG_SHADER(shadow_frag), SHADOW);
  air = make(VG_SHADER(motes_vert), VG_SHADER(motes_frag), OVER);
  tiles = make(VG_SHADER(tiles_vert), VG_SHADER(tiles_frag), LAYER);
  storm = vg_pipeline(&(VgPipeline){.vertex = clipped, .fragment = VG_SHADER(plume_frag), .color = DENSITY, .width = PLUME_W, .height = PLUME_H, .layout = layout});
  edging = vg_pipeline(&(VgPipeline){.vertex = clipped, .fragment = VG_SHADER(edges_frag), .color = MASK, .width = VG_W / 2, .height = VG_H / 2, .layout = layout});
  open = make(strips, VG_SHADER(open_frag), PLAIN);
  plain = make(clipped, VG_SHADER(plain_frag), PLAIN);
  ink = make(clipped, VG_SHADER(ink_frag), INK);
}
static const VkPipelineStageFlags OUT = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, READ = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
static void drawn(VkCommandBuffer c, VkImage im) {
  vg_image_barrier(c, im, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, READ, 0, OUT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
}
static void readable(VkCommandBuffer c, VkImage im) {
  vg_image_barrier(c, im, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, OUT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, READ, VK_ACCESS_SHADER_READ_BIT);
}
static VkPipeline bound;
static int is;
static void draw(VkCommandBuffer c, VkPipeline pipe, int slot, int part) {
  if (pipe != bound) { vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe); bound = pipe; is = -1; }
  if (part != is) vkCmdPushConstants(c, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4, &part);
  is = part;
  vg_draw(c, slot);
}
static void bind(VkCommandBuffer c) {
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, NULL);
  vkCmdBindIndexBuffer(c, vg.buffers[VG_INDEX], 0, VK_INDEX_TYPE_UINT16);
  bound = 0;
}
/* Ink, air and interface on the target. A command buffer of its own: the phone runs commands in parts of 16 KiB. */
static void finish(VkCommandBuffer c) {
  bind(c);
  /* The first draw leaves a mark in the depth of this pass where there may be ink, and the second goes only there. */
  vg_begin(c, vg.target, markedV, VG_W, VG_H, NULL, NULL);
  draw(c, open, D_OPEN, 1);
  draw(c, plain, D_PLAIN, 0);
  draw(c, ink, D_INK, 0);
  draw(c, air, D_MOTES, PART_MOTES);
  draw(c, air, D_GRAINS, PART_GRAINS);
  draw(c, air, D_UNDER, PART_COVER);
  draw(c, tiles, D_TILES, 0);
  draw(c, air, D_OVER, PART_COVER);
  vg_end(c);
}
static PFN_vkCmdExecuteCommands execute;
static void sure(int fine, const char *what) { if (!fine) { fprintf(stderr, "sandwake: %s failed\n", what); exit(1); } }
/* Recorded once, on the Mac. Family 0 is the graphics queue of both drivers. */
static VkCommandBuffer second(void) {
  extern PFN_vkVoidFunction vg_instance_proc(const char *);
  VkCommandPool pool;
  VkCommandBuffer c;
  execute = (PFN_vkCmdExecuteCommands)vg_instance_proc("vkCmdExecuteCommands");
  sure(execute != 0, "vkCmdExecuteCommands");
  sure(!vkCreateCommandPool(vg.device, &(VkCommandPoolCreateInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}, NULL, &pool), "second command pool");
  sure(!vkAllocateCommandBuffers(vg.device, &(VkCommandBufferAllocateInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_SECONDARY, .commandBufferCount = 1}, &c), "second command buffer");
  VkCommandBufferInheritanceInfo none = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO};
  sure(!vkBeginCommandBuffer(c, &(VkCommandBufferBeginInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .pInheritanceInfo = &none}), "second recording");
  finish(c);
  sure(!vkEndCommandBuffer(c), "second recording");
  return c;
}
void vg_commands(VkCommandBuffer c) {
  const VkPipelineStageFlags tests = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
  const float none[4] = {0};
  bind(c);
  drawn(c, plume); drawn(c, scene); drawn(c, mask); drawn(c, edges);
  vg_image_barrier(c, depth, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, READ, 0, tests, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
  vg_image_barrier(c, marked, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, tests, 0, tests, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
  vg_begin(c, plumeV, VK_NULL_HANDLE, PLUME_W, PLUME_H, NULL, NULL);
  draw(c, storm, D_STORM, 0);
  vg_end(c);
  readable(c, plume);

  /* Both colour and depth stay: the ink reads them. */
  VkRenderingAttachmentInfo color = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = sceneV, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
  VkRenderingAttachmentInfo far = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = depthV, .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
  VkRenderingInfo info = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {VG_W, VG_H}}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &color, .pDepthAttachment = &far};
  vkCmdBeginRendering(c, &info);
  /* Near things first: what they hide is never shaded. */
  draw(c, cape, D_CAPE, 0);
  draw(c, tubes, D_TUBES, PART_TUBES);
  draw(c, things, D_FACES, PART_FACES);
  draw(c, things, D_LINES, PART_LINES);
  draw(c, worm, D_MOUTH, PART_MOUTH);
  draw(c, worm, D_HIDE, PART_HIDE);
  draw(c, worm, D_SPINES, PART_SPINES);
  for (int i = 0; i < 4; i++) draw(c, rocks, D_ROCKS + i, PART_FINE);
  draw(c, rocks, D_FLAT_ROCKS, PART_FLAT);
  draw(c, rocks, D_SCREE, PART_FLAT);
  draw(c, things, D_PEBBLES, PART_PEBBLES);
  draw(c, ground, D_BANK, PART_BANK);
  draw(c, ground, D_DUNES, PART_DUNES);
  draw(c, ground, D_FAR_DUNES, PART_DUNES);
  draw(c, puffs, D_PUFFS, 0);
  draw(c, things, D_DOTS, PART_DOTS);
  draw(c, marks, D_MARKS, PART_MARKS);
  draw(c, sky, D_SKY, 0);
  vg_end(c);
  readable(c, scene);
  vg_image_barrier(c, depth, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, tests, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, READ, VK_ACCESS_SHADER_READ_BIT);

  vg_begin(c, maskV, VK_NULL_HANDLE, VG_W, VG_H, none, NULL);
  draw(c, shade, D_CAPE_SHADE, PART_CAPE_SHADE);
  draw(c, shade, D_TUBE_SHADE, PART_TUBES);
  draw(c, shade, D_FACE_SHADE, PART_FACES);
  draw(c, shade, D_HIDE_SHADE, PART_HIDE_SHADE);
  vg_end(c);
  readable(c, mask);

  vg_begin(c, edgesV, VK_NULL_HANDLE, VG_W / 2, VG_H / 2, NULL, NULL);
  draw(c, edging, D_EDGES, 0);
  vg_end(c);
  readable(c, edges);

  VkCommandBuffer last = second();
  execute(c, 1, &last);
}
