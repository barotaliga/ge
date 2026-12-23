// WHAT A CREATURE'S SHOT DOES WHERE IT LANDS (docs/rendering.md § Splats): the body of
// render/glob.hpp burst over the surface as a wet film with a real thickness. It is thrown out in
// fingers the way it came, stands round at its edges, runs down a wall in drops that slow and hang,
// then goes the way its substance goes: acid froths, smokes and eats a pit; lava lies glowing under
// a crust that closes over it; blood dries dark; nothing at all crawls back into itself.
//
// One landing is ONE RECORD written once (`add_splat`); everything after that is a function of the
// record and the clock on the GPU (render/event_ring.hpp), so a floor full of them costs the CPU
// nothing. `on_body` is a landing on a creature: only what is thrown off it, no film left standing
// in the air when it moves on.
//
// ge:summary A thrown substance's landing: a wet film that spreads, runs, froths, crusts or dries
// ge:keywords render splat splats landing acid lava blood void film runs drips fizz froth etch pit
// ge:keywords crust fumes crown splash monster splat_looks splat_look add_splat prepare_splats
// ge:keywords draw_splat_films draw_splat_thrown splats_live splat_life
// ge:skill render
// ge:test tests/render_glob_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/event_ring.hpp"
#include "render/frame.hpp"
#include "render/goo.hpp"
#include "render/view.hpp"

namespace ge::render {

struct SplatLook {
  std::string_view id;
  std::string_view goo = "goo.acid";
  float radius_m = 0.42f;
  float thick_m = 0.05f;
  float runs_m = 0.5f;  // how far its drops run down a wall
  float wet_s = 7;      // how long the film stands before it is gone
  float stays_s = 6;    // how long its stain is seen after that
  float eats = 0;       // how deep a pit it leaves, 0..1
  float stain = 0;      // how dark the wall is under it, 0..1
  float froth = 0;      // its bubbles, 0..1
  float fumes = 0;      // the vapour off it, 0..1
  float fume_rgb[3] = {0.7f, 0.75f, 0.6f};
  float draws_in = 0;  // 0 spreads out; 1 crawls back to its middle
  float cools_s = 3;   // a hot one's crust closes by e in this
  float glow_s = 3;    // its own light goes out by e in this
  float drops = 14;    // thrown off as it lands, at most kSplatDrops
  float drop_m = 0.028f;
  float throw_mps = 3.4f;
};
// "splat.acid", "splat.phlegm", "splat.lava", "splat.flesh", "splat.void".
std::span<const SplatLook> splat_looks();
const SplatLook* splat_look(std::string_view id);  // null: none by that name
double splat_life(const SplatLook& look);          // when nothing of it is left, s

struct Splat {
  const SplatLook* look = nullptr;  // null: the first
  double at[3]{};                   // on the surface, m
  double normal[3] = {0, 1, 0};     // the surface's, unit
  double way[3] = {0, -1, 0};       // the shot's, unit
  double born_s = 0;
  float scale = 1;
  float light[3] = {1, 1, 1};  // the light on it, whites
  float toward[3]{};           // the way most of it comes from ({0, 0, 0}: from above)
  double floor_y = -1e9;       // what it throws is gone below this, world y
  bool on_body = false;
  uint32_t seed = 0;
};

// splats.wgsl's Splat.
struct GpuSplat {
  float at[3], born;
  float normal[3], radius;
  float way[3], share;
  float light[3], floor_y;
  float to[3];
  uint32_t seed;
  uint32_t look, flags;
  float life, pad;
};
static_assert(sizeof(GpuSplat) == 96, "match splats.wgsl's Splat");
inline constexpr uint32_t kSplatOnBody = 1;
inline constexpr uint32_t kSplatDrops = 22, kSplatPuffs = 5;

GpuSplat splat_record(const Splat& s);  // `born` is the ring's to set

struct Splats {
  EventRing<GpuSplat> events;
  uint32_t height = 0;
  wgpu::Buffer params, looks;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_film = 0, p_thrown = 0;
};

void create_splats(gpu::Device& device, gpu::PipelineSet& pipelines, Splats& s,
                   const wgpu::BindGroupLayout& frame, uint32_t capacity = 96);
void bind_splat_targets(gpu::Device& device, Splats& s, const FrameTargets& targets);
void add_splat(Splats& s, const Splat& splat);
void clear_splats(Splats& s);
inline bool splats_live(const Splats& s) { return events_live(s.events); }
void prepare_splats(gpu::Device& device, Splats& s, const FrameView& view);
// The films, with the marks on the walls; then what flies, with the other see-through things.
void draw_splat_films(const Splats& s, const gpu::PipelineSet& pipelines, OverPass& over,
                      const wgpu::BindGroup& frame);
void draw_splat_thrown(const Splats& s, const gpu::PipelineSet& pipelines, OverPass& over,
                       const wgpu::BindGroup& frame);

}  // namespace ge::render
