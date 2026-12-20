// WHAT FALLS, FLOWN ON THE SIDE (M105j): the precip pass's flight (render/precip_sim.wgsl, the
// same WGSL compiled to SPIR-V by Tint at build time, `ge_wgsl_spirv`) run on the native side
// device's compute queue (gpu/native/vulkan_side.hpp) instead of in Dawn's frame: submitted with
// the frame's parameters and returned from at once, so the flight runs beside whatever the frame
// draws, on a queue of its own where the GPU has one. Its particles match the frame's flight bit
// for bit from the same start and the same parameters (render_precip_side_test, on lavapipe).
//
// What it is for: the first engine pass on async compute. THE HAND-OVER: the frame's draw reads
// the particles from Dawn's buffer, so `hand_precip_side` lands the flight and puts the side's
// particles there, and `Precip::flown_aside` keeps the frame's own flight from running too. The
// pinned Dawn imports no buffers, so the hand-over goes through host memory: the side's buffer is
// host-visible, and handing it is one upload on Dawn's queue (`Queue::WriteBuffer`), no read on
// the GPU. A frame overlaps the flight by drawing the particles the last frame's flight made:
// hand, then fly the next, then encode.
//
// ge:summary The precip pass's particle flight run on the native side device's async compute queue
// ge:keywords render precip async-compute side-path native-side-path vulkan particles flight spirv
// ge:keywords hand_precip_side flown_aside hand-over
// ge:skill render gpu
// ge:test tests/render_precip_side_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

#include "gpu/native/vulkan_side.hpp"
#include "render/precip.hpp"

namespace ge::render {

struct PrecipSide {
  gpu::VulkanSide* side = nullptr;
  gpu::VulkanSide::PipelineId pipeline = 0;
  gpu::VulkanSide::BufferId params = 0, particles = 0;
  uint32_t count = 0;                  // the particles in the box
  gpu::VulkanSide::Ticket flight = 0;  // the flight in the air, 0 when none
};

// The side's pipeline and buffers for `precip`, its particles starting at `start` (4 floats a
// particle, `read_particles`). False with `why` where the side device or the build cannot run it.
bool create_precip_side(gpu::VulkanSide& side, const Precip& precip, std::span<const float> start,
                        PrecipSide& out, std::string* why);

// This frame's flight (the parameters `prepare_precip` uploaded, its particles drawn) submitted,
// after the last flight has ended; returned from before it ends.
bool fly_precip_side(PrecipSide& s, const Precip& precip, std::string* why);

// The last flight waited for and its particles put into `precip.particles` for the frame's draw
// (written on `device`'s queue before the frame's next submit). Sets `precip.flown_aside`.
bool hand_precip_side(gpu::Device& device, PrecipSide& s, Precip& precip, std::string* why);

// The last flight waited for and the particles read back (4 floats a particle).
bool read_precip_side(PrecipSide& s, std::vector<float>* out, std::string* why);

}  // namespace ge::render
