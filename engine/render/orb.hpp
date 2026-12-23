// THE ENERGY BALLS: what a plasma gun, a blaster or a great cannon throws, as long as it flies. A
// ball of light with a skin: a white-hot heart, a body of charge whose veins crawl round it as it
// turns, and a corona of short arcs that reach past its edge and let go. The trail it leaves is a
// strand's (render/strand.hpp), what it does where it lands a strike's (render/strike.hpp), and
// the light it throws the game's `LocalLight`.
//
// A game keeps nothing: it hands every ball in the air to `stage_orbs` each frame. A ball is a
// function of its age and seed alone, one card on the screen, its surface and its heart met by
// each pixel's ray in closed form.
//
// ge:summary Energy balls in flight: plasma, blaster bolts, a great cannon's ball, their looks
// ge:keywords render orb orbs plasma ball blaster bolt hyperblaster bfg energy projectile
// ge:keywords corona veins orb_looks orb_look create_orbs stage_orbs prepare_orbs draw_orbs tint
// ge:skill render
// ge:test tests/render_orb_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

struct OrbLook {
  std::string_view id;
  float radius_m = 0.14f;          // the skin's
  float long_by = 1;               // times as long along its flight as it is wide
  float heart = 0.32f;             // the white heart's radius, a share of the skin's
  float heart_keys = 7;            // times a lit white face
  float heart_rgb[3] = {1, 1, 1};  // a quarter of the look's own colour goes in it
  float body_keys = 1.6f;
  float rgb[3] = {0.05f, 0.22f, 1.0f};
  float veins = 0.8f;       // 0 an even glow, 1 all of its body in its veins
  float vein_scale = 1.2f;  // how many go round it
  float turns_hz = 1.5f;
  float corona = 0.5f;   // how strongly it arcs past its edge
  float grow_s = 0.03f;  // from nothing to its size as it leaves the barrel
};

// Every look: plasma, bolt (a blaster's and a hyperblaster's), cannon (the great ball), spit (a
// creature's).
std::span<const OrbLook> orb_looks();
const OrbLook* orb_look(std::string_view id);  // null when there is none

struct Orb {
  double at[3]{};
  float way[3]{0, 0, 1};  // unit, where it flies
  float age_s = 0;
  const OrbLook* look = nullptr;
  uint32_t tint = 0;  // 0xRRGGBB in place of the look's colour; 0 the look's own
  uint32_t seed = 0;
};

// orbs.wgsl's Orb.
struct GpuOrb {
  float at[3], age;  // from the eye
  float way[3];
  uint32_t look;
  uint32_t tint, seed, pad[2];
};
static_assert(sizeof(GpuOrb) == 48);

struct Orbs {
  std::vector<GpuOrb> staged;  // reserved at create
  uint32_t capacity = 0, count = 0, dropped = 0;
  uint32_t height = 0;
  wgpu::Buffer params, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t draw = 0;
};

void create_orbs(gpu::Device& device, gpu::PipelineSet& pipelines, Orbs& o,
                 const wgpu::BindGroupLayout& frame, uint32_t capacity = 256);
void bind_orb_targets(gpu::Device& device, Orbs& o, const FrameTargets& targets);
// This frame's balls, from `view`'s eye; past the reserve they are dropped and counted.
void stage_orbs(Orbs& o, std::span<const Orb> orbs, const FrameView& view);
void prepare_orbs(gpu::Device& device, Orbs& o, std::span<const Orb> orbs, const FrameView& view);
void draw_orbs(const Orbs& o, const gpu::PipelineSet& pipelines, OverPass& over,
               const wgpu::BindGroup& frame);

}  // namespace ge::render
