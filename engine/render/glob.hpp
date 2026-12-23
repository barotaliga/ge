// WHAT A CREATURE THROWS, IN THE AIR (docs/rendering.md § Globs): a body of acid, lava, flesh or
// nothing at all, wet or burning, that quivers, stretches, tumbles and sheds drops as it flies. Not
// a sprite and not a cloud of particles: each is one card on the screen whose pixels march their
// ray into the body itself, so it has a lit side, a wet glint that slides over it, a thickness its
// own light and what is behind it come through, and a shape no two moments share.
//
// The game hands `prepare_globs` every one in the air each frame, as it hands over its energy balls
// (render/orb.hpp), and keeps nothing. All that is seen is a function of its age and its seed. THE
// DROPS it sheds are too: the k-th let go at its own moment, falling from where the body was then,
// so they hang behind it in the air for as long as they fall. When the body lands, the game keeps
// handing it in for `glob_after_s` with `gone_s` set and `at` where it landed: its last drops
// finish their fall.
//
// THE LOOK says what it is made of (render/goo.hpp) and how it moves: a liquid wobbles between
// shapes and trails lobes of itself, a lump tumbles, a dark one stands in spikes that breathe.
//
// ge:summary Living projectiles: a body of acid, lava, flesh or void marched per pixel, its drops
// ge:keywords render glob globs projectile monster spit acid lava-ball flesh gib void pod spikes
// ge:keywords drip drops wobble tumble glob_looks glob_look create_globs prepare_globs draw_globs
// ge:keywords stage_globs glob_after_s
// ge:skill render
// ge:test tests/render_glob_test.cpp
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

struct GlobLook {
  std::string_view id;
  std::string_view goo = "goo.acid";
  float radius_m = 0.12f;
  float trails = 0.8f;  // how far lobes of it hang behind, radii
  float wobble = 1;     // how much a liquid quivers
  float lump = 0;       // how broken its surface is, radii
  float spikes = 0;     // how far they stand out of it, radii
  float bone = 0;       // a splinter of bone through it, its radii long
  float turns_hz = 0;   // how fast it tumbles
  float molten = 1;     // how much of a hot one is bare of crust when it leaves
  float cools_s = 6;    // how long that takes to go by e
  float drops_hz = 24;  // how often it sheds a drop
  float drop_m = 0.022f;
  float drop_s = 0.7f;  // how long each is seen
  float grow_s = 0.05f;
};
// "glob.acid" (a spat drop), "glob.phlegm", "glob.lava" (a great one), "glob.flesh" (a torn piece),
// "glob.void" (a spiked dark pod).
std::span<const GlobLook> glob_looks();
const GlobLook* glob_look(std::string_view id);  // null: none by that name

struct Glob {
  const GlobLook* look = nullptr;  // null: not drawn
  double at[3]{};                  // its middle, m
  float way[3] = {1, 0, 0};        // its flight, unit
  float speed = 0;                 // m/s
  float age_s = 0;                 // since it was thrown
  float gone_s = 0;                // > 0: it landed this long ago, at `at`: only its drops are left
  float scale = 1;                 // against the look's size
  // The light where it is, whites, and the way most of it comes from ({0, 0, 0}: from above).
  float light[3] = {1, 1, 1};
  float toward[3]{};
  uint32_t seed = 0;
};
// How long after it landed a glob may still have drops in the air.
float glob_after_s(const GlobLook& look);

// globs.wgsl's Glob, from the eye.
struct GpuGlob {
  float at[3], radius;
  float way[3], speed;
  float light[3], share;
  float to[3], age;
  float gone;
  uint32_t look, seed, pad;
};
static_assert(sizeof(GpuGlob) == 80, "match globs.wgsl's Glob");

inline constexpr uint32_t kGlobDrops = 14;  // of one, in the air at once

struct Globs {
  uint32_t capacity = 0;
  std::vector<GpuGlob> staged;
  uint32_t count = 0;    // this frame's
  uint32_t dropped = 0;  // past the capacity, last frame
  uint32_t height = 0;
  wgpu::Buffer params, looks, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0;
};

void create_globs(gpu::Device& device, gpu::PipelineSet& pipelines, Globs& g,
                  const wgpu::BindGroupLayout& frame, uint32_t capacity = 96);
void bind_glob_targets(gpu::Device& device, Globs& g, const FrameTargets& targets);
// The CPU's half of `prepare_globs`: the records, taken from the eye.
void stage_globs(Globs& g, std::span<const Glob> globs, const FrameView& view);
void prepare_globs(gpu::Device& device, Globs& g, std::span<const Glob> globs,
                   const FrameView& view);
void draw_globs(const Globs& g, const gpu::PipelineSet& pipelines, OverPass& over,
                const wgpu::BindGroup& frame);

}  // namespace ge::render
