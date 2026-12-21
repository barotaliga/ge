// Frame generation in the window (frame_gen.hpp): the side device, the shared images handed to
// Dawn, the pack (MetalFX's own pack shader), the interpolation and the show pass.
//
// ge:summary Frame generation in the window: shared images, the pack, the interpolation, the show
// ge:keywords render frame-generation frame_gen metalfx interpolator native-side-path show
// ge:skill render
// ge:test tests/render_frame_gen_test.cpp
#include "render/frame_gen.hpp"

#include <string>

#include "core/num_text.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"

#include "render/frame_gen_show.wgsl.hpp"
#include "render/metalfx_pack.wgsl.hpp"

namespace ge::render {

namespace {

using Side = gpu::MetalSide;

bool share_all(gpu::Device& device, FrameGen& fg, std::string* why) {
  bool ok = true;
  for (int i = 0; i < 2; ++i) {
    fg.frame_t[i] = fg.side->share(fg.frame[i], device, why);
    ok = ok && static_cast<bool>(fg.frame_t[i]);
  }
  fg.depth_t = fg.side->share(fg.depth, device, why);
  fg.motion_t = fg.side->share(fg.motion, device, why);
  fg.output_t = fg.side->share(fg.output, device, why);
  return ok && fg.depth_t && fg.motion_t && fg.output_t;
}

bool give_back_all(gpu::Device& device, FrameGen& fg, std::string* why) {
  bool ok = fg.side->give_back(fg.frame[0], device, why);
  ok = fg.side->give_back(fg.frame[1], device, why) && ok;
  ok = fg.side->give_back(fg.depth, device, why) && ok;
  ok = fg.side->give_back(fg.motion, device, why) && ok;
  return fg.side->give_back(fg.output, device, why) && ok;
}

// Every this many frames with side work, a line with the side path's mean GPU time a frame.
constexpr uint32_t kSideGpuLogFrames = 600;

void take_side_gpu_time(FrameGen& fg) {
  double ms = 0;
  uint32_t buffers = 0;
  fg.side->take_gpu_time(&ms, &buffers);
  if (buffers == 0) return;
  fg.side_gpu_ms = ms;
  fg.side_gpu_sum += ms;
  if (++fg.side_gpu_frames < kSideGpuLogFrames) return;
  core::output::info("framegen: the side path's GPU time is " +
                     core::num::to_fixed(fg.side_gpu_sum / fg.side_gpu_frames, 2) +
                     " ms a frame (mean of " + std::to_string(fg.side_gpu_frames) +
                     " frames), beside the game renderer's own GPU span");
  fg.side_gpu_sum = 0;
  fg.side_gpu_frames = 0;
}

void make_views(FrameGen& fg) {
  for (int i = 0; i < 2; ++i) fg.frame_view[i] = fg.frame_t[i].CreateView();
  fg.depth_view = fg.depth_t.CreateView();
  fg.motion_view = fg.motion_t.CreateView();
  fg.output_view = fg.output_t.CreateView();
}

}  // namespace

void create_frame_gen_passes(gpu::Device& device, gpu::PipelineSet& pipelines,
                             wgpu::TextureFormat surface_format, FrameGen& fg) {
  fg.show_format = surface_format;
  fg.pack_layout = make_layout(device, "framegen.pack", {Slot::depth, Slot::texture_raw},
                               wgpu::ShaderStage::Fragment);
  {
    const wgpu::ShaderModule module =
        gpu::create_shader(device, wgsl::metalfx_pack, "framegen.pack");
    wgpu::ColorTargetState targets[2] = {};
    targets[0].format = wgpu::TextureFormat::RGBA8Unorm;
    targets[1].format = wgpu::TextureFormat::RG16Float;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 2;
    fragment.targets = targets;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "framegen.pack";
    desc.layout = make_pipeline_layout(device, "framegen.pack", {fg.pack_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.fragment = &fragment;
    fg.p_pack = pipelines.add_render(device, desc);
  }
  fg.show_layout =
      make_layout(device, "framegen.show", {Slot::texture_raw}, wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::frame_gen_show, "framegen.show");
  wgpu::ColorTargetState target{};
  target.format = surface_format;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "framegen.show";
  desc.layout = make_pipeline_layout(device, "framegen.show", {fg.show_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  fg.p_show = pipelines.add_render(device, desc);
}

void bind_frame_gen_targets(gpu::Device& device, FrameGen& fg, const FrameTargets& targets) {
  fg.pack_group = make_group(device, "framegen.pack", fg.pack_layout,
                             {targets.depth_view, targets.motion_view});
}

bool create_frame_gen(gpu::Device& device, gpu::PipelineSet& pipelines,
                      wgpu::TextureFormat surface_format, FrameGen& fg, std::string* why) {
  fg.side = Side::open(device, why);
  if (!fg.side) return false;
  if (fg.side->caps().frame_gen != "metalfx") {
    *why = fg.side->caps().frame_gen_why.empty() ? gpu::kFrameGenTooOld
                                                 : fg.side->caps().frame_gen_why;
    fg.side.reset();
    return false;
  }
  if (!fg.side->can_share(device)) {
    *why = "The game's renderer cannot share textures with MetalFX on this GPU.";
    fg.side.reset();
    return false;
  }
  create_frame_gen_passes(device, pipelines, surface_format, fg);
  return true;
}

bool create_frame_gen_targets(gpu::Device& device, FrameGen& fg, const FrameTargets& targets,
                              std::string* why) {
  if (!fg.side) {
    *why = "Frame generation was not set up.";
    return false;
  }
  // Images of the last size stay with the side device (it frees them with itself).
  if (fg.depth != 0 && fg.depth_t) give_back_all(device, fg, why);
  fg.width = targets.width;
  fg.height = targets.height;
  Side::InterpolatorDesc desc;
  desc.width = fg.width;
  desc.height = fg.height;
  desc.colour = desc.output = Side::Format::rgba8;
  fg.interpolator = fg.side->make_interpolator(desc, why);
  if (fg.interpolator == 0) return false;
  for (int i = 0; i < 2; ++i) fg.frame[i] = fg.side->make_image(fg.width, fg.height, why);
  fg.depth = fg.side->make_image(fg.width, fg.height, why);
  fg.motion = fg.side->make_image(fg.width, fg.height, why, Side::Format::rg16f);
  fg.output = fg.side->make_image(fg.width, fg.height, why);
  if (fg.frame[0] == 0 || fg.frame[1] == 0 || fg.depth == 0 || fg.motion == 0 || fg.output == 0)
    return false;
  if (!share_all(device, fg, why)) return false;
  make_views(fg);
  bind_frame_gen_targets(device, fg, targets);
  reset_frame_gen(fg);
  return true;
}

void reset_frame_gen(FrameGen& fg) {
  fg.previous = false;
  fg.made = false;
}

const wgpu::TextureView& frame_gen_target(const FrameGen& fg) { return fg.frame_view[fg.current]; }

void encode_frame_gen_inputs(FrameGen& fg, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                             wgpu::CommandEncoder& encoder) {
  wgpu::RenderPassColorAttachment colour[2] = {};
  colour[0].view = fg.depth_view;
  colour[1].view = fg.motion_view;
  for (auto& c : colour) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.depthSlice = wgpu::kDepthSliceUndefined;
  }
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "framegen.pack");
  pass.SetPipeline(pipelines.render(fg.p_pack));
  pass.SetBindGroup(0, fg.pack_group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

bool run_frame_gen(gpu::Device& device, FrameGen& fg, const FrameGenView& view, std::string* why) {
  fg.made = false;
  take_side_gpu_time(fg);
  if (!fg.previous) {  // nothing to make a frame from yet; the drawn one is shown alone
    fg.previous = true;
    return false;
  }
  {
    GE_ZONE("framegen.give_back");
    if (!give_back_all(device, fg, why)) return false;
  }
  Side::InterpolateFrame f;
  f.previous = fg.frame[1 - fg.current];
  f.colour = fg.frame[fg.current];
  f.depth = fg.depth;
  f.motion = fg.motion;
  f.output = fg.output;
  // The motion target holds this pixel's uv minus last frame's; MetalFX wants pixels toward last
  // frame (as for its scaler, render/metalfx.cpp). The finished frame carries no jitter.
  f.motion_scale_x = -static_cast<float>(fg.width);
  f.motion_scale_y = -static_cast<float>(fg.height);
  f.delta_time = view.delta_time;
  f.near_plane = view.near_plane;
  f.far_plane = view.far_plane;
  f.fov_y_degrees = view.fov_y_degrees;
  f.aspect = view.aspect;
  bool made = false;
  {
    GE_ZONE("framegen.interpolate");
    made = fg.side->interpolate(fg.interpolator, f, why);
  }
  std::string share_why;
  GE_ZONE("framegen.share");
  const bool shared = share_all(device, fg, &share_why);
  if (shared) make_views(fg);
  if (!shared && made) *why = share_why;
  fg.made = made && shared;
  return fg.made;
}

const wgpu::TextureView& frame_gen_made(const FrameGen& fg) { return fg.output_view; }
const wgpu::TextureView& frame_gen_drawn(const FrameGen& fg) { return fg.frame_view[fg.current]; }

void encode_frame_gen_show(gpu::Device& device, FrameGen& fg, const gpu::PipelineSet& pipelines,
                           wgpu::CommandEncoder& encoder, const wgpu::TextureView& source,
                           const wgpu::TextureView& target) {
  const wgpu::BindGroup group = make_group(device, "framegen.show", fg.show_layout, {source});
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.depthSlice = wgpu::kDepthSliceUndefined;
  wgpu::RenderPassDescriptor desc{};
  desc.label = "framegen.show";
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
  pass.SetPipeline(pipelines.render(fg.p_show));
  pass.SetBindGroup(0, group);
  pass.Draw(3);
  pass.End();
}

void advance_frame_gen(FrameGen& fg) { fg.current = 1 - fg.current; }

}  // namespace ge::render
