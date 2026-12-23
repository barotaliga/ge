// THE STRIKES DRAWN: every round's crater, the pieces it throws and the nail it leaves
// (render/strike.hpp), from a ring of records on the GPU. A hit is written once, when it lands;
// after that a frame costs a clock and three draws however many hits stand on the walls:
//
// - `draw_strike_marks`, once the opaque world and the sky are drawn: a box round each crater,
//   whose pixels are placed on the wall by the depth behind them (nothing is clipped on the CPU,
//   and a crater wraps the edge it breaks), then marched into the crater's own height and lit by
//   the light that is on the wall. It MULTIPLIES what is there, so the wall's texture runs on
//   into the hole.
// - `draw_strike_flying`, with the see-through: the nails standing in the walls, and for the hits
//   of the last seconds only (the ring's newest run, found without a walk) the chips, sparks and
//   powder, each placed by the vertex shader from its age.
//
// `add_strike` is a copy into the ring; `prepare_strikes` uploads the records added since the last
// frame, and nothing on a frame with none.
//
// ge:summary The strikes' pass: a ring of hits, craters by depth projection, chips, sparks, nails
// ge:keywords render strikes strike-ring crater bullet-hole decal-projection parallax chips sparks
// ge:keywords powder stuck-nail add_strike prepare_strikes draw_strike_marks draw_strike_flying
// ge:keywords clear_strikes
// ge:skill render
// ge:test tests/render_strike_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/strike.hpp"

namespace ge::render {

struct StrikeSettings {
  uint32_t capacity = 512;  // the hits kept: the oldest is written over
};

struct StrikeRun {
  uint64_t from, to;
};

struct Strikes {
  StrikeSettings settings;
  std::vector<GpuStrike> ring;  // what the GPU holds
  uint64_t added = 0;           // hits ever added: the next goes to added % capacity
  uint64_t sent = 0;            // of those, uploaded
  std::vector<uint64_t> recut;  // cuts gone over again since the last frame, to upload once more
  double epoch = 0;             // the clock's zero (the first hit's), kept so a float holds the age
  double now_s = 0;
  uint32_t width = 0, height = 0;  // the targets', px
  uint32_t live = 0;               // records drawn this frame
  uint64_t flying_from = 0;        // the oldest hit with something of it in the air
  // What of the ring can be on the screen, oldest first, counted as `added` is: a frame with no
  // crater in sight opens no pass, and the ones behind the eye cost no vertices.
  std::vector<StrikeRun> marks_seen, nails_seen;
  wgpu::Buffer params, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t marks = 0, nails = 0, flying = 0;
};

void create_strikes(gpu::Device& device, gpu::PipelineSet& pipelines, Strikes& s,
                    const wgpu::BindGroupLayout& frame, const StrikeSettings& settings = {});
void bind_strike_targets(gpu::Device& device, Strikes& s, const FrameTargets& targets);

// A hit, taken as it lands; a blade's, still in its last cut, goes over that one again. A hit older
// than one already added is taken as new.
void add_strike(Strikes& s, const Strike& hit);
void clear_strikes(Strikes& s);  // a new map

// Uploads what is new and finds what of the ring `view` can see: another view of the same frame (a
// mirror's) prepares again before it draws.
void prepare_strikes(gpu::Device& device, Strikes& s, const FrameView& view);
void draw_strike_marks(const Strikes& s, const gpu::PipelineSet& pipelines, OverPass& over,
                       const wgpu::BindGroup& frame);
void draw_strike_flying(const Strikes& s, const gpu::PipelineSet& pipelines, OverPass& over,
                        const wgpu::BindGroup& frame);

}  // namespace ge::render
