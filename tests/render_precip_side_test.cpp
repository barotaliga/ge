// engine/render/precip_side.hpp on a device that draws on Vulkan (lavapipe in the container and on
// CI's Linux rows; elsewhere it returns at once): the precip flight run on the native side
// device's compute queue from the frame's starting particles and the frame's parameters matches
// the frame's own flight (the same WGSL in Dawn's frame) bit for bit, frame after frame, while it
// is submitted and returned from before it ends; a clear day flies nothing.
//
// ge:summary Tests for the precip flight on the side device's async compute queue against Dawn's
// ge:keywords test render precip async-compute side-path vulkan particles flight spirv
// ge:skill render testing
#include <cstring>
#include <iterator>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/precip.hpp"
#include "render/precip_side.hpp"
#include "render/precip_sim_sim.spv.hpp"
#include "render/sky.hpp"

namespace {

namespace r = ge::render;

// One frame's flight in Dawn: the parameters uploaded (kept in `precip.uniform` for the side)
// and the pass submitted.
void fly_in_frame(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                  r::Precip& precip, const r::PrecipFrame& at) {
  rec.begin_frame(d);
  r::prepare_precip(d, precip, at);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  r::encode_precip_sim(precip, pipelines, rec, e);
  rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  rec.after_submit(d);
}

}  // namespace

TEST(the_side_flight_matches_the_frames_flight_bit_for_bit) {
  auto device = ge::test::test_device();
  if (!device || device->report.backend != "vulkan") return;
  ge::gpu::Device& d = *device;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(d, &why);
  if (!side || std::size(ge::spirv::precip_sim_sim) < 5) return;  // no side device, or no Tint

  ge::gpu::PipelineSet pipelines;
  r::Precip precip;
  r::PrecipSettings settings;
  settings.particles = 4096;
  settings.box = 20.0f;
  const wgpu::BindGroupLayout layout = r::frame_layout(d);
  r::create_precip(d, pipelines, precip, layout, settings);
  CHECK(pipelines.finish(d));
  ge::gpu::end_load(d);
  r::FrameRecorder rec;
  rec.init(d, "test.timer", 4);

  r::PrecipSide flight;
  const std::vector<float> start = r::read_particles(d, precip);
  CHECK(r::create_precip_side(*side, precip, start, flight, &why));
  if (flight.pipeline == 0) return;

  r::PrecipFrame at;
  at.eye[0] = 30;
  at.eye[1] = 4;
  at.eye[2] = -12;
  at.wind[0] = 6;
  at.wind[2] = -2;
  at.fall = 0.75;  // three quarters of the particles fly
  at.rain = 0.3;
  at.swirl = 0.8;
  for (int f = 0; f < 4; ++f) {
    at.dt = 1.0 / 60;
    at.time = 3.5 + f / 60.0;
    fly_in_frame(d, pipelines, rec, precip, at);
    CHECK(r::fly_precip_side(flight, precip, &why));
    CHECK(flight.flight != 0);  // in the air: ended by the next flight or the read
  }
  std::vector<float> ours;
  CHECK(r::read_precip_side(flight, &ours, &why));
  const std::vector<float> frames = r::read_particles(d, precip);
  CHECK(ours.size() == frames.size());
  if (ours.size() != frames.size()) return;
  CHECK(std::memcmp(ours.data(), frames.data(), ours.size() * sizeof(float)) == 0);
  CHECK(std::memcmp(ours.data(), start.data(), ours.size() * sizeof(float)) != 0);  // they flew

  // A clear day flies nothing: no flight goes up and the particles stay where they were.
  at.fall = 0;
  fly_in_frame(d, pipelines, rec, precip, at);
  CHECK(r::fly_precip_side(flight, precip, &why));
  CHECK(flight.flight == 0);
  std::vector<float> after;
  CHECK(r::read_precip_side(flight, &after, &why));
  CHECK(after == ours);
  CHECK(d.errors.load() == 0);
}
