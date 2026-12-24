// A TELEPORTER'S WATER (docs/rendering.md § Portal water): water that stands upright in its frame
// where a level has a teleporter's face. The room behind is seen through it, bent and tinted; the
// room before it and whoever stands there are mirrored on it; threads of light and motes turn
// slowly in its depth; it swells toward a body that comes near, closes round it, and throws drops
// out sideways for whatever goes through.
//
// - IT IS PLANNED WITH THE WINDOWS (glass::Face::portal, render/glass.hpp): the rooms kept inside
//   the panes, the level turned over their planes and the one mirror's figures serve both, so a
//   game that has its windows wired hands over a few more faces and gets the portals' mirrors.
// - THE SURFACE is engine/water/standing.hpp's, stepped on the CPU for the few portals in view and
//   uploaded as a small field; the sheet is drawn as a grid that stands out by it, so the arms
//   round a player are real shapes. Shots, bodies and those who cross stir that one field.
// - WHAT IS BEHIND comes from a copy of the picture, made only where a portal lies on the screen.
//   The water writes picture and depth outright, so what the game draws over the world afterwards
//   (glass, smoke, beams) meets it as it meets a wall.
//
// The frame, with the windows' (render/glass.hpp):
//   prepare_glass(...);
//   prepare_portal_water(...);               the clock's step, the fields, the rows
//   ... the kept rooms, the mirror's figures, encode_glass_shape, the world and its sky ...
//   encode_portal_water(...);                the copy and the water; then draw_glass and the rest
// When something happens:
//   shoot_portals(water, from, to, ...)      a shot's or a missile's way this frame
//   cross_portal(water, at, way, ...)        somebody taken by one, or come out of one
//
// ge:summary A teleporter's standing water: seen through, mirroring, reaching for whoever is near
// ge:keywords render portal teleporter water standing-water reflection refraction volume splash
// ge:keywords grab create_portal_water set_portals prepare_portal_water encode_portal_water
// ge:keywords shoot_portals cross_portal arms threads motes
// ge:skill render water
// ge:test tests/render_portal_water_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/glass.hpp"
#include "render/view.hpp"
#include "water/standing.hpp"

namespace ge::render {

inline constexpr size_t kMaxPortalWaters = 4;  // that move at once, the nearest; the rest lie still

// What a portal's water looks like; a game gives its own colours. Lights are in whites: 1 is as
// bright as a white wall.
struct PortalLook {
  float keep[3] = {0.30f, 0.76f, 0.84f};  // what half a metre of it lets through
  float thread[3] = {0.05f, 0.46f, 0.60f};
  float mote[3] = {0.30f, 0.24f, 0.66f};
  float milk = 0.10f;        // of the rooms' light it scatters
  float deep = 0.85f;        // m: how deep the threads lie
  float mirror = 0.36f;      // of the room before it, straight on; bare water gives back 0.02
  float mirror_who = 0.66f;  // of whoever stands before it
  float bend = 2.2f;         // of the view behind
  float ripple = 0.024f;     // the small ripples' steepness
  float spread = 0.05f;      // how far apart the colours are bent, of the bend
};

struct PortalSettings {
  PortalLook look;
  water::StandingSettings water;
  double see_m = 60;  // portals farther off are drawn lying still
};

// Somebody near a portal: the middle of the body, world m.
struct PortalBody {
  uint32_t id = 0;
  double at[3] = {0, 0, 0};
  double half_wide = 0.40, half_high = 0.78;
};

struct PortalWater {
  PortalSettings settings;
  // One body of water: a slab's two faces share it.
  struct Pool {
    uint32_t front = 0;  // the sheet whose frame the water lies in
    int back = -1;       // the other face's
    water::StandingWater water;
    bool in_view = false;  // and one of those that move
  };
  std::vector<Pool> pools;
  glass::Plan plan;  // the portals' sheets, as the glass has them

  // This frame's faces, the farthest first: the pool, its layer, and which side.
  struct Face {
    uint32_t pool = 0, layer = 0, sheet = 0;
    float side = 1;
    uint32_t vertices = 0;
  };
  std::vector<Face> faces;
  uint32_t drop_count = 0;
  uint32_t rect[4] = {0, 0, 0, 0};  // of the picture, px: where the water may lie
  double clock = 0;
  bool started = false;

  std::vector<float> field;      // scratch
  std::vector<uint16_t> halves;  // scratch
  std::vector<float> drop_rows;

  wgpu::BindGroupLayout layout, copy_layout;
  uint32_t rows_held = 0;  // faces `rows` has room for
  uint32_t p_sheet = 0, p_drop = 0, p_copy = 0;
  wgpu::Buffer rows, look, drops, corner;
  wgpu::Texture fields, threads, behind;
  wgpu::TextureView fields_view, threads_view, behind_view;
  wgpu::Sampler clamped, repeated;
  wgpu::BindGroup group, copy_group;
  uint32_t width = 0, height = 0;
};

// The pipelines into the manifest. `glass` is created already: the water binds its rooms.
void create_portal_water(gpu::Device& device, gpu::PipelineSet& pipelines, PortalWater& water,
                         const Glass& glass, const PortalSettings& settings = {});
// The frame's targets, again whenever they are made anew.
void bind_portal_targets(gpu::Device& device, PortalWater& water, const FrameTargets& targets);
// The level's portals: the sheets of kind `portal` in the plan `set_glass` was handed.
void set_portals(PortalWater& water, const glass::Plan& plan);

// Whatever flew from `from` to `to` (world m) since the last frame: every portal it went through
// is dented and splashes out of both its faces. `weight` 1: a bullet; a rocket's 4. How many it
// met.
int shoot_portals(PortalWater& water, const double from[3], const double to[3], double weight = 1);
// Somebody gone into the portal nearest `at` (their middle) or come out of it, moving along `way`
// (m/s). The splash flies out of the face they go in by, or the one they leave by. False with no
// portal within 2 m.
bool cross_portal(PortalWater& water, const double at[3], const double way[3], bool leaving,
                  double half_wide = 0.40);

// The frame's step, after `prepare_glass` with the same view.
void prepare_portal_water(gpu::Device& device, PortalWater& water, const Glass& glass,
                          const FrameView& view, const FrameUniforms& frame,
                          std::span<const PortalBody> bodies, std::span<const uint8_t> hidden = {});
// The rows "portal.copy" and "portal.water"; nothing at all with no portal in view.
void encode_portal_water(const PortalWater& water, const Glass& glass,
                         const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                         const FrameGroup& frame);

// The threads' picture: `side`^3 texels, four bytes each (threads, clouds, motes, finer threads),
// repeating every way.
std::vector<uint8_t> portal_threads(uint32_t side);

}  // namespace ge::render
