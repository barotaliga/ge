// THE STRANDS DRAWN (render/strand.hpp): every trail in the world as nodes in one ring on the GPU,
// one card a length of gas, the gas along each pixel's ray added up in closed form.
//
// A game begins a strand for a thing in flight, lays its place every frame and ends it when the
// thing is gone; the smoke lives on by itself. `lay_strand` keeps a node every
// `StrandLook::spacing_m` whatever the frame rate and one more at the thing itself, so the trail
// always reaches it; that one node is all a flying thing writes a frame. A look that SEEPS
// (`StrandLook::every_s`) keeps a node a beat instead, moving or not. `draw_strands` draws the
// nodes young enough to show, found without a walk.
//
// `gust` is a blast: smoke laid before it is thrown aside from it, in the shader, whatever strand
// it is of.
//
// ge:summary The trails' pass: strands begun, laid and ended, the node ring, gusts, the draw
// ge:keywords render strands trail-ring begin_strand lay_strand end_strand lay_line gust blast-wind
// ge:keywords prepare_strands draw_strands clear_strands smoke bubbles underwater
// ge:skill render
// ge:test tests/render_strand_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/strand.hpp"

namespace ge::render {

struct StrandSettings {
  uint32_t capacity = 4096;  // nodes kept: the oldest is written over
  uint32_t flying = 256;     // strands laid at once: past it the longest untouched is let go
};

// Where a thing is now, and the air there.
struct StrandPoint {
  double at[3]{};
  double t_s = 0;
  float light[3]{1, 1, 1};  // as Strike::light: on a white face there
  uint32_t tint = 0;        // 0xRRGGBB: what shines in it, 0 the look's own
  bool wet = false;
};

inline constexpr int kStrandGusts = 8;

struct Strands {
  struct Flying {
    uint32_t id = 0;  // 0 free
    uint32_t look = 0, seed = 0;
    uint32_t head = kStrandNone;   // the node at the thing itself, moved every frame
    uint32_t held = kStrandNone;   // the last one left behind
    double at[3]{}, t_s = 0;       // of the last one left behind
    double last_s = 0, last[3]{};  // the last it was laid
    float pace[3]{};               // m/s: how it moves, evened out over a few frames
    bool fresh = false;            // laid once: its pace is not known yet
    double along = 0;
  };
  struct Gust {
    float at[3], t, reach, push, pad[2];
  };

  StrandSettings settings;
  std::vector<GpuStrandNode> ring;
  std::vector<Flying> flying;
  std::vector<uint32_t> moved;  // heads rewritten since the last frame, by serial
  uint32_t added = 0, sent = 0, from = 0;
  uint32_t next_id = 1;
  uint32_t wet_until = 0;  // the last wet node's serial and one
  double epoch = 0;
  float now = 0;
  uint32_t height = 0;
  Gust gusts[kStrandGusts]{};
  uint32_t gust = 0;
  wgpu::Buffer params, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t gas = 0, bubbles = 0;
};

void create_strands(gpu::Device& device, gpu::PipelineSet& pipelines, Strands& s,
                    const wgpu::BindGroupLayout& frame, const StrandSettings& settings = {});
void bind_strand_targets(gpu::Device& device, Strands& s, const FrameTargets& targets);
// The rings alone, for a test: what create_strands does before it meets the device.
void reset_strands(Strands& s, const StrandSettings& settings = {});

// A strand of `look` begun: its id, never 0.
uint32_t begin_strand(Strands& s, const StrandLook& look, uint32_t seed);
// The thing is at `p`. A jump (over 6 m, or a quarter of a second unlaid) leaves a gap. An id that
// was let go is no strand: false, and the game begins another.
bool lay_strand(Strands& s, uint32_t id, const StrandPoint& p);
void end_strand(Strands& s, uint32_t id);
// A whole strand at once, from `a` to `b`: a slug's, a pellet's.
void lay_line(Strands& s, const StrandLook& look, uint32_t seed, const StrandPoint& a,
              const StrandPoint& b);
// A blast at `at`: smoke within about `reach_m` is thrown up to `push_m` away.
void gust(Strands& s, const double at[3], double t_s, float reach_m, float push_m);
void clear_strands(Strands& s);  // a new map

void prepare_strands(gpu::Device& device, Strands& s, const FrameView& view);
bool strands_live(const Strands& s);
void draw_strands(const Strands& s, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame);

}  // namespace ge::render
