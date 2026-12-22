// THE SPENT CASES DRAWN (docs/rendering.md § Cases; render/casing.hpp): a ring of records on the
// GPU, each written once as its gun throws it. The vertex shader stands every case where its clock
// says; a frame costs one draw of the cases still about, however many ever flew, and nothing is
// stepped, sorted or uploaded on a frame that throws none.
//
// ge:summary The spent cases' pass: a ring of solved flights, brass and hulls drawn from the clock
// ge:keywords render casings casing-ring brass shell ejection add_casing keep_casing
// ge:keywords prepare_casings draw_casings clear_casings
// ge:skill render
// ge:test tests/render_casing_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/casing.hpp"
#include "render/frame.hpp"

namespace ge::render {

struct CasingSettings {
  uint32_t capacity = 128;  // the oldest is written over
};

struct Casings {
  CasingSettings settings;
  std::vector<GpuCasing> ring;
  uint64_t added = 0, sent = 0;
  uint64_t from = 0;  // the oldest still about
  double epoch = 0;
  uint32_t height = 0;
  wgpu::Buffer params, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0;
};

void create_casings(gpu::Device& device, gpu::PipelineSet& pipelines, Casings& c,
                    const wgpu::BindGroupLayout& frame, const CasingSettings& settings = {});
void bind_casing_targets(gpu::Device& device, Casings& c, const FrameTargets& targets);

// Solves the throw and keeps it. Its landings, for their sounds.
CasingFlight add_casing(Casings& c, const CasingThrow& t, CasingTrace trace, void* world);
// Keeps a flight the caller solved itself (`fly_casing` with the epoch at 0, thrown at `born_s`),
// as a game's step without a GPU does for its sounds.
void keep_casing(Casings& c, const CasingFlight& f, double born_s);
void clear_casings(Casings& c);  // a new map
inline bool casings_live(const Casings& c) { return c.from < c.added; }

void prepare_casings(gpu::Device& device, Casings& c, const FrameView& view);
void draw_casings(const Casings& c, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame);

}  // namespace ge::render
