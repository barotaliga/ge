// ge:summary Defines the ground's shade under figures: who has one, its tile from below, its draw
// ge:keywords ground-shade contact-shadow plan_ground_shades shade-atlas tile from-below multiply
// ge:skill brush render
// ge:test tests/brush_ground_shades_test.cpp
#include "brush/app/ground_shades.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "brush/app/ground_shades.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::brush::app {

namespace r = render;

namespace {

// A shade shows whole up to the first of these from the eye and not at all past the second, m.
constexpr float kWholeM = 24, kGoneM = 34;
// A thing smaller than the first (its round, m) has none, one of the second has all of it: a shell
// or a splinter keeps no light off the floor that anyone would see.
constexpr float kSmallM = 0.15f, kSizedM = 0.3f;
// How far past its round a light may stand and still be the figure's own, m: a muzzle's end.
constexpr float kOwnM = 0.25f;
constexpr float kLargeM = 6;  // past it a tile's texel is too coarse for a foot

float risen(float from, float to, float x) {
  const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3 - 2 * t);
}

bool in_sight(const r::FrameUniforms& frame, const float off[3], float round) {
  for (const auto& p : frame.planes)
    if (p[0] * off[0] + p[1] * off[1] + p[2] * off[2] + p[3] < -round) return false;
  return true;
}

// Straight up from under the figure: x and z across the tile, the depth 0 at its round's foot and
// 1 at its head. Turned as a camera's view is (a lamp's is mirrored), so the models, whose tiles
// hold the faces turned from a lamp, leave those turned down here: the soles.
void look_up(const r::RelightFigure& f, r::RelightPair& p) {
  const float half = 1 / f.radius;
  const float foot = f.centre[1] - f.radius;
  std::fill(std::begin(p.view), std::end(p.view), 0.0f);
  p.view[0] = half;
  p.view[2 * 4 + 1] = half;
  p.view[1 * 4 + 2] = half / 2;
  p.view[12] = -f.centre[0] * half;
  p.view[13] = -f.centre[2] * half;
  p.view[14] = -foot * half / 2;
  p.view[15] = 1;
  p.eye[0] = f.centre[0];
  p.eye[1] = foot;
  p.eye[2] = f.centre[2];
}

// The moving lights within `f`'s round, a bit each: his own gun's flash, a rocket that leaves it.
uint32_t lights_in(const r::RelightFigure& f, std::span<const r::RelightGuest> moving) {
  uint32_t in = 0;
  for (uint32_t g = 0; g < std::min<size_t>(moving.size(), r::kRelightGuests); ++g) {
    float far = 0;
    for (int k = 0; k < 3; ++k)
      far += (moving[g].pos[k] - f.centre[k]) * (moving[g].pos[k] - f.centre[k]);
    const float near = f.radius + kOwnM;
    if (moving[g].here && far < near * near) in |= 1u << g;
  }
  return in;
}

}  // namespace

void plan_ground_shades(std::span<const r::RelightFigure> figures, std::span<const float> feet,
                        uint32_t first, const r::FrameUniforms& frame,
                        const GroundShadeSettings& settings,
                        std::span<const r::RelightGuest> moving, std::vector<r::RelightPair>& pairs,
                        std::vector<GroundShade>& shades) {
  shades.clear();
  if (settings.strength <= 0) return;
  struct Near {
    float far = 0, share = 0;
    uint32_t figure = 0;
  };
  std::vector<Near> near;
  for (uint32_t i = 0; i < std::min(figures.size(), feet.size()); ++i) {
    const r::RelightFigure& f = figures[i];
    if (f.radius <= kSmallM || f.radius > kLargeM) continue;
    float off[3], far = 0;
    for (int k = 0; k < 3; ++k) {
      off[k] = f.centre[k] - frame.eye[k];
      far += off[k] * off[k];
    }
    far = std::sqrt(far);
    if (far >= kGoneM || !in_sight(frame, off, f.radius + settings.reach_m)) continue;
    near.push_back({far, (1 - risen(kWholeM, kGoneM, far)) * risen(kSmallM, kSizedM, f.radius), i});
  }
  std::ranges::stable_sort(near, {}, &Near::far);
  // The lamps' tiles fill the atlas from its first on; these from its last back, four to a tile.
  const auto lamps = static_cast<uint32_t>(pairs.size());
  const uint32_t room = r::kRelightPairs - std::min(lamps, r::kRelightPairs);
  near.resize(std::min<size_t>({near.size(), room, kGroundShades}));
  constexpr uint32_t lamps_across = r::kRelightShadeSide / r::kRelightShadeTile;
  for (uint32_t n = 0; n < near.size(); ++n) {
    const r::RelightFigure& f = figures[near[n].figure];
    const uint32_t slot = lamps_across * lamps_across - 1 - n / 4;
    r::RelightPair p;
    p.figure = first + near[n].figure;
    p.x = slot % lamps_across * r::kRelightShadeTile + n % 2 * kGroundTile;
    p.y = slot / lamps_across * r::kRelightShadeTile + n / 2 % 2 * kGroundTile;
    p.side = kGroundTile;
    look_up(f, p);
    pairs.push_back(p);
    const bool known = f.light != nullptr && p.figure < r::kRelightBodies;
    constexpr auto whole = static_cast<float>(r::kRelightShadeSide);
    shades.push_back({{f.centre[0], f.centre[1], f.centre[2], f.radius},
                      {static_cast<float>(p.x) / whole, static_cast<float>(p.y) / whole,
                       static_cast<float>(p.side) / whole, near[n].share},
                      {std::clamp(feet[near[n].figure] - f.centre[1], -f.radius, 0.0f),
                       known ? static_cast<float>(p.figure) : -1.0f,
                       known ? static_cast<float>(lights_in(f, moving)) : 0.0f, 0}});
  }
}

void create_ground_shades(gpu::Device& device, gpu::PipelineSet& pipelines,
                          const r::Relight& relight, GroundShades& ground) {
  if (ground.made) return;
  ground.layout =
      r::make_layout(device, "ground.shades", {r::Slot::uniform, r::Slot::depth, r::Slot::depth},
                     wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  ground.list = r::make_buffer(device, "ground.shades",
                               sizeof(float[4]) + uint64_t{kGroundShades} * sizeof(GroundShade),
                               wgpu::BufferUsage::Uniform);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::ground_shades, "ground.shades");
  // Black over what is there, by the share of its light the body keeps.
  wgpu::BlendState less{};
  less.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::OneMinusSrc};
  less.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = r::kHdrFormat;
  colours[0].blend = &less;
  colours[1].format = r::kMotionFormat;
  colours[1].writeMask = wgpu::ColorWriteMask::None;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_shade";
  fragment.targetCount = 2;
  fragment.targets = colours;
  // The far side of the box round the shade, whatever stands before it: the point on the ground
  // is read from the depth, and the eye may be in the box.
  wgpu::DepthStencilState depth{};
  depth.format = r::kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Always;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "ground.shades";
  desc.layout = r::make_pipeline_layout(
      device, "ground.shades",
      {r::frame_layout(device, r::kFrameBlock), ground.layout, nullptr, relight.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_shade";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::Front;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  ground.pipeline = pipelines.add_render(device, desc);
  ground.made = true;
}

void prepare_ground_shades(gpu::Device& device, GroundShades& ground, r::Relight& relight,
                           std::span<const r::RelightFigure> figures, std::span<const float> feet,
                           uint32_t first, const r::FrameUniforms& frame,
                           const wgpu::TextureView& depth, const GroundShadeSettings& settings) {
  ground.shades.clear();
  if (!ground.made) return;
  plan_ground_shades(figures, feet, first, frame, settings, relight.guest, relight.pairs,
                     ground.shades);
  if (ground.shades.empty()) return;
  if (ground.atlas.Get() != relight.shade_view.Get() || ground.depth.Get() != depth.Get()) {
    ground.atlas = relight.shade_view;
    ground.depth = depth;
    ground.group = r::make_group(device, "ground.shades", ground.layout,
                                 {ground.list, ground.atlas, ground.depth});
  }
  const float how[4] = {settings.strength, settings.reach_m, 0, 0};
  device.queue.WriteBuffer(ground.list, 0, how, sizeof how);
  device.queue.WriteBuffer(ground.list, sizeof how, ground.shades.data(),
                           ground.shades.size() * sizeof(GroundShade));
}

void draw_ground_shades(const GroundShades& ground, const r::Relight& relight,
                        const gpu::PipelineSet& pipelines, r::OverPass& over,
                        const r::FrameGroup& frame) {
  if (ground.shades.empty()) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetPipeline(pipelines.render(ground.pipeline));
  pass.SetBindGroup(0, frame.block);
  pass.SetBindGroup(1, ground.group);
  pass.SetBindGroup(r::kRelightGroup, relight.group);
  pass.Draw(36, static_cast<uint32_t>(ground.shades.size()));
  over.rec.current().draws++;
}

}  // namespace ge::brush::app
