// The precip flight on the side device: its pipeline from the build's SPIR-V, the buffers, the
// submit with the frame's parameters, the hand-over into the frame's buffer and the read-back.
//
// ge:summary The precip flight on the native side device: pipeline, buffers, submit, hand-over
// ge:keywords render precip async-compute side-path vulkan particles flight spirv dispatch
// ge:skill render gpu
// ge:test tests/render_precip_side_test.cpp
#include "render/precip_side.hpp"

#include <cstring>
#include <iterator>

#include "render/precip_sim_sim.spv.hpp"

namespace ge::render {

namespace {

constexpr uint32_t kGroup = 64;      // precip_sim.wgsl's workgroup size
constexpr size_t kParamBytes = 256;  // room for PrecipParams (176 bytes) and what it grows by

// The last flight ended (none is in the air after).
bool land(PrecipSide& s, std::string* why) {
  if (s.flight == 0) return true;
  const bool ok = s.side->finish(s.flight, why);
  s.flight = 0;
  return ok;
}

}  // namespace

bool create_precip_side(gpu::VulkanSide& side, const Precip& precip, std::span<const float> start,
                        PrecipSide& out, std::string* why) {
  if (std::size(spirv::precip_sim_sim) < 5) {
    *why = "This build has no SPIR-V of the precip flight (it was built without Tint).";
    return false;
  }
  if (start.size() != size_t{precip.settings.particles} * 4) {
    *why = "The side's particles start from the frame's: 4 floats for every particle in the box.";
    return false;
  }
  out = {};
  out.side = &side;
  out.count = precip.settings.particles;
  gpu::VulkanSide::MeshInputs inputs;
  inputs.storage_buffers = 2;  // binding 0 the parameters, binding 1 the particles
  inputs.uniform_mask = 1u;
  out.pipeline = side.compute_pipeline(spirv::precip_sim_sim, why, inputs, "sim");
  if (out.pipeline == 0) return false;
  std::vector<uint8_t> bytes(start.size_bytes());
  std::memcpy(bytes.data(), start.data(), bytes.size());
  out.particles = side.make_buffer(bytes, why);
  // A frame writes the parameters before each flight.
  out.params = side.make_buffer(std::vector<uint8_t>(kParamBytes, 0), why);
  return out.particles != 0 && out.params != 0;
}

bool fly_precip_side(PrecipSide& s, const Precip& precip, std::string* why) {
  if (!land(s, why)) return false;
  if (precip.drawn == 0) return true;  // a clear day flies nothing, as in the frame
  if (!s.side->write_buffer(s.params, precip.uniform, why)) return false;
  const uint32_t groups[3] = {(precip.drawn + kGroup - 1) / kGroup, 1, 1};
  const gpu::VulkanSide::BufferId buffers[2] = {s.params, s.particles};
  s.flight = s.side->dispatch(s.pipeline, groups, why, buffers);
  return s.flight != 0;
}

bool hand_precip_side(gpu::Device& device, PrecipSide& s, Precip& precip, std::string* why) {
  if (!land(s, why)) return false;
  std::vector<uint8_t> bytes;
  if (!s.side->read_buffer(s.particles, &bytes, why)) return false;
  const size_t size = size_t{s.count} * 4 * sizeof(float);
  if (bytes.size() < size || !precip.particles || precip.particles.GetSize() < size) {
    *why = "The side's particles do not fit the frame's buffer.";
    return false;
  }
  device.queue.WriteBuffer(precip.particles, 0, bytes.data(), size);
  precip.flown_aside = true;
  return true;
}

bool read_precip_side(PrecipSide& s, std::vector<float>* out, std::string* why) {
  if (!land(s, why)) return false;
  std::vector<uint8_t> bytes;
  if (!s.side->read_buffer(s.particles, &bytes, why)) return false;
  out->assign(size_t{s.count} * 4, 0.0f);
  std::memcpy(out->data(), bytes.data(), out->size() * sizeof(float));
  return true;
}

}  // namespace ge::render
