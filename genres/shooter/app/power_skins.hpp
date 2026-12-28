// THE POWERS DRAWN (r_powerups): what a power does to the thing that holds it, told by the thing
// itself. The model is not wrapped in a glow: it is changed.
//
// - STRENGTH breaks it into plates that four beats drive off it, each harder than the last, over a
//   heart too bright to hold; arcs leap across it and to the floor.
// - A PACT is a ward that was paid for: it burns black, grows thorns and horns, and stands over a
//   burning star.
// - A WARD covers it in wet black fluid that a charge stands up in needles.
// - A VEIL leads the light round it: the wall behind is seen through it as through a drop of glass,
//   and one band of its own body wanders over it.
// - HASTE burns the air on it: a glowing fore side, and fire torn back off it in threads.
// - MENDING makes it clear, a heart beating behind its ribs and every beat running out its veins.
// - FLIGHT gives it two wings of light; dust and grit rise from the floor under it.
// - A FILM is a soap film's thickness of colour between it and the world, with drops running off.
// - A GUARD grows crystals out of it.
//
// A caller hands over a body's triangles as its own drawer posed them, whoever drew it and in
// whatever format, and the power's kind and colours (shooter/powers.hpp). The paint on every piece
// is read off the picture under it, so a game's own textures and light stay on what is moved. Each
// body keeps the first pose it was seen in as its rest, and its cracks hold to that.
//
// Drawn after everything solid, before what is see-through; nothing is kept on the GPU between
// frames, so a frame's picture is a function of its bodies and its clock.
//
// ge:summary Powerups and their carriers changed by their power: plates, hellfire, fluid, wings
// ge:keywords powerup power-skins add_power prepare_powers encode_powers aura
// ge:keywords carrier quad pentagram invisibility haste regeneration arcs plates black-fluid lens
// ge:keywords hellfire wings crystals thin-film r_powerups
// ge:skill shooter render
// ge:test tests/shooter_power_skins_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "shooter/powers.hpp"

namespace ge::shooter::app {

inline constexpr uint32_t kMaxPowerBodies = 48;
inline constexpr uint32_t kMaxPowerVerts = 96 * 1024;  // three a triangle, all the bodies'
inline constexpr uint32_t kPowerInstances = 64;        // power_skins.wgsl's kPerBody
inline constexpr uint32_t kMaxPowerCuts = 8;

// One thing under a power this frame.
struct PowerBody {
  int64_t id = 0;  // its own from frame to frame: its rest pose is kept by it
  PowerTint tint;
  bool worn = false;  // a carrier; false: the item itself
  // The weapon in the viewer's own hands: an arm's length off, and drawn in front of the world, in
  // a slice of the depth of its own (PowerSkins::held_floor).
  bool held = false;
  float amount = 1;  // how much of the look shows, 0..1 (coming on, running out)
  float age_s = 0;
  float going[3] = {0, 0, 0};  // m/s, world
  float face = 0;              // the way it looks, round from +x to +z
  // A carrier with a head of his own: the middle of him in plan (world x and z, m), under which
  // his head is looked for.
  bool head = false;
  double middle[2] = {0, 0};
  double feet = 0;  // the floor under it, world y (m)
  float keys = 1;   // its light, times the look's own
};

// power_skins.wgsl's Vert and Body.
struct GpuPowerVert {
  float pos[3];
  uint32_t normal;
  float rest[3];
  uint32_t pad;
};
struct GpuPowerBody {
  float centre[3], radius;
  float rgb[3];
  uint32_t kind;
  float hot[3], amount;
  float going[3], feet;
  uint32_t first, count, cuts, seed;
  float cell, age, worn, keys;
  float head[3], face;
};
static_assert(sizeof(GpuPowerVert) == 32 && sizeof(GpuPowerBody) == 112);

struct PowerSkins {
  std::vector<GpuPowerVert> verts;  // staged, reserved at create
  std::vector<GpuPowerBody> bodies;
  uint32_t dropped = 0;  // bodies past the reserves this frame
  struct Rest {
    std::vector<float> points;
    std::vector<uint32_t> one;  // each point's number among those that lie apart, `shared` of them
    uint32_t shared = 0;
    double seen_s = 0;
  };
  std::unordered_map<int64_t, Rest> rests;
  float pixel = 0;  // a pixel's size at 1 m
  // The weapon in hand is drawn in a slice of the depth of its own: where its slice begins and its
  // nearest depth over the world's (render/viewmodel.hpp).
  float held_floor = 0, held_near = 1;
  bool held_late = false;  // the frame draws the weapon last, over the smoke: its look after it

  wgpu::Buffer params, body_list, vert_list;
  wgpu::Texture under, room;  // the picture before any of this, and it shrunk for the mirrors
  wgpu::TextureView under_view, room_view;
  wgpu::BindGroupLayout layout, copy_layout;
  wgpu::BindGroup group, copy_group, room_group;
  uint32_t p_copy = 0, p_room = 0, p_solid = 0, p_horns = 0, p_spikes = 0, p_wings = 0, p_sigil = 0,
           p_sheer = 0, p_lash = 0, p_mote = 0;
};

void create_powers(gpu::Device& device, gpu::PipelineSet& pipelines, PowerSkins& p,
                   const wgpu::BindGroupLayout& frame);
void bind_power_targets(gpu::Device& device, PowerSkins& p, const render::FrameTargets& targets);

// A frame's bodies: begun, each added, then sent. `at` its triangles in the world (m, nine floats a
// triangle) and `local` the same points in the model's own frame (any frame that turns and moves
// with it). One past the reserves, or with no power, is left out; adding the nearest first keeps
// those.
void begin_powers(PowerSkins& p, const render::FrameView& view, uint32_t target_height);
bool add_power(PowerSkins& p, const PowerBody& body, std::span<const float> at,
               std::span<const float> local, const render::FrameView& view);
void prepare_powers(gpu::Device& device, PowerSkins& p, const render::FrameView& view);
// The world's (`late` false), before what is see-through; and, where the frame draws the weapon in
// hand last (PowerSkins::held_late), what it wears after it. Each costs its loads and stores, so a
// weapon drawn with the world has its look there too.
void encode_powers(const PowerSkins& p, const gpu::PipelineSet& pipelines,
                   render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                   const render::FrameTargets& targets, const wgpu::BindGroup& frame, bool late);

}  // namespace ge::shooter::app
