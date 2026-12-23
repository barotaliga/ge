// The engine's own frame interpolator (frame_interp.hpp): its pipelines, its motion field and its
// one timed compute pass of four dispatches.
//
// ge:summary Frame interpolator in compute: pipelines, the motion field, the timed pass
// ge:keywords render frame-generation frame_interp interpolator compute motion-field
// ge:skill render
// ge:test tests/render_frame_interp_test.cpp
#include "render/frame_interp.hpp"

#include <string_view>

#include "render/frame.hpp"

#include "render/frame_interp.wgsl.hpp"

namespace ge::render {

namespace {

constexpr uint32_t kCell = 2;   // frame_interp.wgsl's kCell
constexpr uint32_t kGroup = 8;  // its workgroups' side

// frame_interp.wgsl's `Params`.
struct Params {
  uint32_t size[2];
  uint32_t cells[2];
};

uint32_t cells_of(uint32_t pixels) { return (pixels + kCell - 1) / kCell; }
uint32_t groups_of(uint32_t n) { return (n + kGroup - 1) / kGroup; }

}  // namespace

void create_frame_interp(gpu::Device& device, gpu::PipelineSet& pipelines, FrameInterp& fi) {
  fi.layout = make_layout(device, "frameinterp",
                          {Slot::uniform, Slot::texture, Slot::texture, Slot::texture_raw,
                           Slot::texture_raw, Slot::texture_raw, Slot::storage, Slot::storage,
                           Slot::store_rgba8, Slot::sampler, Slot::storage},
                          wgpu::ShaderStage::Compute);
  fi.params = make_buffer(device, "frameinterp.params", sizeof(Params), wgpu::BufferUsage::Uniform);
  wgpu::SamplerDescriptor sd{};
  sd.label = "frameinterp.linear";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  fi.sampler = device.device.CreateSampler(&sd);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::frame_interp, "frameinterp");
  const wgpu::PipelineLayout layout = make_pipeline_layout(device, "frameinterp", {fi.layout});
  const auto add = [&](std::string_view label, std::string_view entry) {
    wgpu::ComputePipelineDescriptor desc{};
    desc.label = label;
    desc.layout = layout;
    desc.compute.module = module;
    desc.compute.entryPoint = entry;
    return pipelines.add_compute(device, desc);
  };
  fi.p_clear = add("frameinterp.clear", "clear_field");
  fi.p_depth = add("frameinterp.depth", "throw_depth");
  fi.p_motion = add("frameinterp.motion", "throw_motion");
  fi.p_overlay = add("frameinterp.overlay", "mark_overlay");
  fi.p_make = add("frameinterp.make", "make_frame");
  fi.timer.init(device, "frameinterp", 1);
}

void create_frame_interp_targets(gpu::Device& device, FrameInterp& fi,
                                 const FrameInterpImages& images, uint32_t width, uint32_t height) {
  fi.width = width;
  fi.height = height;
  const Params p{{width, height}, {cells_of(width), cells_of(height)}};
  device.queue.WriteBuffer(fi.params, 0, &p, sizeof p);
  const uint64_t field = uint64_t{p.cells[0]} * p.cells[1] * sizeof(uint32_t);
  fi.field_depth =
      make_buffer(device, "frameinterp.field.depth", field, wgpu::BufferUsage::Storage);
  fi.field_motion =
      make_buffer(device, "frameinterp.field.motion", field, wgpu::BufferUsage::Storage);
  fi.overlay = make_buffer(device, "frameinterp.overlay", field, wgpu::BufferUsage::Storage);
  for (int now = 0; now < 2; ++now) {
    fi.groups[now] =
        make_group(device, now ? "frameinterp.1" : "frameinterp.0", fi.layout,
                   {fi.params, images.frame[1 - now], images.frame[now], images.depth[1 - now],
                    images.depth[now], images.motion, fi.field_depth, fi.field_motion, images.made,
                    fi.sampler, fi.overlay});
  }
}

void encode_frame_interp(FrameInterp& fi, const gpu::PipelineSet& pipelines,
                         wgpu::CommandEncoder& encoder, uint32_t now) {
  wgpu::ComputePassDescriptor desc{};
  desc.label = "frameinterp";
  desc.timestampWrites = fi.timer.writes(0);
  wgpu::ComputePassEncoder pass = encoder.BeginComputePass(&desc);
  pass.SetBindGroup(0, fi.groups[now & 1]);
  const uint32_t cx = groups_of(cells_of(fi.width)), cy = groups_of(cells_of(fi.height));
  for (const uint32_t p : {fi.p_clear, fi.p_depth, fi.p_motion, fi.p_overlay}) {
    pass.SetPipeline(pipelines.compute(p));
    pass.DispatchWorkgroups(cx, cy);
  }
  pass.SetPipeline(pipelines.compute(fi.p_make));
  pass.DispatchWorkgroups(groups_of(fi.width), groups_of(fi.height));
  pass.End();
  fi.timer.resolve(encoder);
}

double take_frame_interp_ms(gpu::Device& device, FrameInterp& fi) {
  fi.timer.ready(device);
  const double ms = fi.timer.ms(0);
  fi.timer.request(device);
  return ms;
}

}  // namespace ge::render
