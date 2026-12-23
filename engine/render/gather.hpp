// A CREATURE DRAWING ITS POWER IN BEFORE IT STRIKES (docs/rendering.md § Gathers): the moment
// before the lightning, the bolt or the ball, seen where it comes from. Motes drawn in from the air
// round it on curved ways, faster and thicker as it fills; a light that swells; between two claws
// arcs that leap across; along a blade a heat that climbs from the hilt to the point. It says what
// is coming and when, and then it lets go.
//
// The game hands `prepare_gathers` each one every frame while the creature winds up, since what it
// hangs on (a claw, a throat, a sword) moves; the rest is a function of its age, how long it lasts
// and its seed. Kept a tenth of a second past `lasts_s` it lets go in a flash.
//
// ge:summary The wind-up before a creature's attack: motes drawn in, a swelling light, arcs, heat
// ge:keywords render gather gathers wind-up windup telegraph charge charging claws throat blade
// ge:keywords motes arcs monster attack gather_looks gather_look create_gathers prepare_gathers
// ge:keywords draw_gathers stage_gathers gather_power gather-let-go
// ge:skill render
// ge:test tests/render_swipe_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"

namespace ge::render {

struct GatherLook {
  std::string_view id;
  float rgb[3] = {0.35f, 0.6f, 1.0f};
  float keys = 4;         // its light at its fullest, whites
  float heart_m = 0.07f;  // the light's own size at its fullest
  float reach_m = 0.8f;   // how far off the motes come from
  float mote_m = 0.006f;
  float motes = 24;       // at once, at most kGatherMotes
  float drawn_s = 0.34f;  // how long one takes to come in
  float swirl = 2.2f;     // how far round it goes on the way, rad
  float arcs = 0;         // 0..1: what leaps between the two ends
  float climbs = 0;       // 0..1: the light climbs from the first end to the second
};
// "gather.storm" (lightning between claws), "gather.forge" (a blade heating), "gather.venom" (a
// throat filling), "gather.void" (dark light drawn into a pod), "gather.lava", "gather.charge" (a
// machine's gun), "gather.green" (a great ball's).
std::span<const GatherLook> gather_looks();
const GatherLook* gather_look(std::string_view id);  // null: none by that name

struct Gather {
  const GatherLook* look = nullptr;  // null: not drawn
  double a[3]{}, b[3]{};             // its two ends; the same for a point
  float age_s = 0, lasts_s = 0.5f;
  float scale = 1;
  uint32_t seed = 0;
};
inline constexpr float kGatherLetGo = 0.1f;  // s it flashes after `lasts_s`
// How bright it is, 0..1 of its fullest: what the game's light at it follows.
float gather_power(float age_s, float lasts_s);

inline constexpr uint32_t kGatherMotes = 32;

// gathers.wgsl's Gather, from the eye.
struct GpuGather {
  float a[3], age;
  float b[3], lasts;
  float power, scale;
  uint32_t look, seed;
};
static_assert(sizeof(GpuGather) == 48, "match gathers.wgsl's Gather");

struct Gathers {
  uint32_t capacity = 0;
  std::vector<GpuGather> staged;
  uint32_t count = 0;    // this frame's
  uint32_t dropped = 0;  // past the capacity, last frame
  uint32_t height = 0;
  wgpu::Buffer params, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0;
};

void create_gathers(gpu::Device& device, gpu::PipelineSet& pipelines, Gathers& g,
                    const wgpu::BindGroupLayout& frame, uint32_t capacity = 32);
void bind_gather_targets(gpu::Device& device, Gathers& g, const FrameTargets& targets);
// The CPU's half of `prepare_gathers`: the records, taken from the eye.
void stage_gathers(Gathers& g, std::span<const Gather> gathers, const FrameView& view);
void prepare_gathers(gpu::Device& device, Gathers& g, std::span<const Gather> gathers,
                     const FrameView& view);
void draw_gathers(const Gathers& g, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame);

}  // namespace ge::render
