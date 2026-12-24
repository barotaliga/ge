// WHAT A CREATURE HOLDS ANOTHER BY (docs/rendering.md § Tethers): a tongue it drinks through, a
// cable it works through, an arm that whips out. A real tube in the room's light, built by the
// vertex shader: it leaps out with a wave running down it, pulls taut, sags when it is slack, and
// what passes through it is seen passing, as swellings a wet tongue swallows down or as light
// running along a cable.
//
// The game hands `prepare_tethers` every one each frame, as both its ends move; the rest is a
// function of its age and seed. Keep handing it in for `kTetherLetGo` with `gone_s` set once it has
// let go: the far end snaps back.
//
// ge:summary A tongue, cable or tentacle between two creatures: a lit tube with pulses in it
// ge:keywords render tether tethers tongue cable tentacle drain leech heal grapple tube pulse bulge
// ge:keywords sag whip monster tether_looks tether_look create_tethers prepare_tethers
// ge:keywords draw_tethers stage_tethers tether-let-go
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
#include "render/goo.hpp"
#include "render/view.hpp"

namespace ge::render {

struct TetherLook {
  std::string_view id;
  std::string_view goo = "goo.flesh";
  float radius_m = 0.035f;
  float narrows = 0.75f;      // the far end's radius against the near's
  float swells = 0.7f;        // how much a pulse widens it, 0 none
  float pulses_m = 0.55f;     // between two pulses
  float runs_mps = -2.6f;     // how fast they run, from the near end to the far (negative: back)
  float rings = 0;            // how deep its ridges are, 0..1
  float sag = 0.06f;          // how far it hangs, its lengths, when slack
  float whip = 0.12f;         // the wave that runs down it as it leaps, its lengths
  float reach_s = 0.09f;      // how long it takes to get there
  float glow[3] = {0, 0, 0};  // a pulse's light
  float glow_keys = 0;
};
// "tether.tongue" (drinks), "tether.lick" (a thin one that drinks), "tether.cable" (a machine's,
// light running out along it), "tether.tentacle", "tether.hook" (a taut line).
std::span<const TetherLook> tether_looks();
const TetherLook* tether_look(std::string_view id);  // null: none by that name

struct Tether {
  const TetherLook* look = nullptr;  // null: not drawn
  double from[3]{}, to[3]{};         // the creature's end, the other's
  float age_s = 0;
  float gone_s = 0;            // > 0: let go this long ago
  float light[3] = {1, 1, 1};  // the light on it, whites
  float toward[3]{};           // the way most of it comes from ({0, 0, 0}: from above)
  uint32_t seed = 0;
};
inline constexpr float kTetherLetGo = 0.16f;

// tethers.wgsl's Tether, from the eye.
struct GpuTether {
  float from[3], age;
  float to[3], gone;
  float light[3], share;
  float way[3];
  uint32_t look;
  uint32_t seed, pad[3];
};
static_assert(sizeof(GpuTether) == 80, "match tethers.wgsl's Tether");

inline constexpr uint32_t kTetherRings = 56, kTetherSides = 9;

struct Tethers {
  uint32_t capacity = 0;
  std::vector<GpuTether> staged;
  uint32_t count = 0;    // this frame's
  uint32_t dropped = 0;  // past the capacity, last frame
  uint32_t height = 0;
  wgpu::Buffer params, looks, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0;
};

void create_tethers(gpu::Device& device, gpu::PipelineSet& pipelines, Tethers& t,
                    const wgpu::BindGroupLayout& frame, uint32_t capacity = 24);
void bind_tether_targets(gpu::Device& device, Tethers& t, const FrameTargets& targets);
// The CPU's half of `prepare_tethers`: the records, taken from the eye.
void stage_tethers(Tethers& t, std::span<const Tether> tethers, const FrameView& view);
void prepare_tethers(gpu::Device& device, Tethers& t, std::span<const Tether> tethers,
                     const FrameView& view);
void draw_tethers(const Tethers& t, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame);

}  // namespace ge::render
