// A BLADE, A CLAW OR A SAW CUTTING THE AIR (docs/rendering.md § Swipes): the sheet its edge sweeps
// through as it swings, seen as the eye sees something too fast to follow. The metal smeared along
// its own way in streaks, its edge drawn as one bright line, a glint that runs down the sheet where
// it catches the room's light, gone in a fifth of a second. Claws leave each its own blur;
// a hot blade burns its way through the air and leaves it glowing.
//
// The game lays the edge's two ends each frame while the thing swings (`lay_swipe`): where the hilt
// (or the wrist) is and where the tip. A node is written once and aged on the GPU
// (render/event_ring.hpp); between two nodes the sheet is a curve through them and the one before,
// so a swing seen at thirty frames a second is still an arc.
//
// ge:summary The sheet a swung blade, claw or saw sweeps through the air, laid by its edge's ends
// ge:keywords render swipe swipes swing sword blade claw claws rake chainsaw saw melee slash arc
// ge:keywords motion smear edge glint swipe_looks swipe_look begin_swipe lay_swipe create_swipes
// ge:keywords prepare_swipes draw_swipes swipes_live
// ge:skill render
// ge:test tests/render_swipe_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/event_ring.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"

namespace ge::render {

struct SwipeLook {
  std::string_view id;
  float life_s = 0.2f;
  float smear = 0.3f;                    // how much the smeared thing hides, 0..1
  float body[3] = {0.55f, 0.56f, 0.6f};  // its colour in white light
  float lines = 0;            // 0 a whole edge; else that many points raking side by side
  float line_m = 0.012f;      // how wide each is
  float edge = 1;             // the tip's bright line, 0..1
  float glint = 1;            // how it catches the light
  float from = 0.25f;         // how far out from the root the sheet starts, 0..1
  float glow[3] = {0, 0, 0};  // what it burns with
  float glow_keys = 0;
};
// "swipe.blade", "swipe.hot" (a burning sword), "swipe.claws", "swipe.saw", "swipe.tail" (a heavy
// blunt thing: air and dust only).
std::span<const SwipeLook> swipe_looks();
const SwipeLook* swipe_look(std::string_view id);  // null: none by that name

struct SwipeNode {
  double root[3]{}, tip[3]{};
  double t_s = 0;
  float light[3] = {1, 1, 1};  // the light there, whites
};

// swipes.wgsl's Node.
struct GpuSwipeNode {
  float root[3], born;
  float tip[3];
  uint32_t serial;
  float light[3];
  uint32_t look;
  uint32_t prev, seed;
  float along;     // m the tip has come since the swing began
  uint32_t swing;  // its place in Swipes::swings
};
static_assert(sizeof(GpuSwipeNode) == 64, "match swipes.wgsl's Node");
inline constexpr uint32_t kNoSwipeNode = 0xffffffffu;
inline constexpr uint32_t kSwipeSwings = 32;  // going at once

struct Swipes {
  EventRing<GpuSwipeNode> events;
  struct Swing {
    uint32_t id = 0, last = kNoSwipeNode, seed = 0;
    const SwipeLook* look = nullptr;
    float along = 0;
    double tip[3]{}, t_s = 0;
  };
  Swing swings[kSwipeSwings];
  uint32_t begun = 0;
  uint32_t height = 0;
  wgpu::Buffer params;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0;
};

void create_swipes(gpu::Device& device, gpu::PipelineSet& pipelines, Swipes& s,
                   const wgpu::BindGroupLayout& frame, uint32_t capacity = 512);
void bind_swipe_targets(gpu::Device& device, Swipes& s, const FrameTargets& targets);
// A swing begun: the id its nodes are laid with. One laid after 32 newer swings began is dropped.
uint32_t begin_swipe(Swipes& s, const SwipeLook& look, uint32_t seed);
void lay_swipe(Swipes& s, uint32_t id, const SwipeNode& node);
void clear_swipes(Swipes& s);
inline bool swipes_live(const Swipes& s) { return events_live(s.events); }
void prepare_swipes(gpu::Device& device, Swipes& s, const FrameView& view);
void draw_swipes(const Swipes& s, const gpu::PipelineSet& pipelines, OverPass& over,
                 const wgpu::BindGroup& frame);

}  // namespace ge::render
