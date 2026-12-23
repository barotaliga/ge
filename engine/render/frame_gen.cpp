// Frame generation in the window (frame_gen.hpp): the maker picked, MetalFX's shared images
// handed to Dawn, the pack (MetalFX's own pack shader), the frame made and the show pass.
//
// ge:summary Frame generation in the window: shared images, the pack, the interpolation, the show
// ge:keywords render frame-generation frame_gen metalfx interpolator native-side-path show
// ge:skill render
// ge:test tests/render_frame_gen_test.cpp
#include "render/frame_gen.hpp"

#include <cmath>
#include <string>
#include <string_view>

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

// Every this many made frames, a line with their mean GPU time.
constexpr uint32_t kSideGpuLogFrames = 600;

// The maker's GPU time for one frame (NaN: none measured), kept and logged now and then.
void note_gpu_time(FrameGen& fg, double ms) {
  if (std::isnan(ms)) return;
  fg.side_gpu_ms = ms;
  fg.side_gpu_sum += ms;
  if (++fg.side_gpu_frames < kSideGpuLogFrames) return;
  core::output::info("framegen: making a frame takes " +
                     core::num::to_fixed(fg.side_gpu_sum / fg.side_gpu_frames, 2) +
                     " ms of GPU (mean of " + std::to_string(fg.side_gpu_frames) +
                     " frames), beside the game renderer's own GPU span");
  fg.side_gpu_sum = 0;
  fg.side_gpu_frames = 0;
}

void take_side_gpu_time(FrameGen& fg) {
  double ms = 0;
  uint32_t buffers = 0;
  fg.side->take_gpu_time(&ms, &buffers);
  if (buffers != 0) note_gpu_time(fg, ms);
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

namespace {

// MetalFX's maker opened in `fg.side`; false with `why` where the Mac has none.
bool open_metalfx(gpu::Device& device, FrameGen& fg, std::string* why) {
  fg.side = Side::open(device, why);
  if (!fg.side) return false;
  if (fg.side->caps().frame_gen != "metalfx") {
    *why = fg.side->caps().frame_gen_why.empty() ? gpu::kFrameGenTooOld
                                                 : fg.side->caps().frame_gen_why;
  } else if (!fg.side->can_share(device)) {
    *why = "The game's renderer cannot share textures with MetalFX on this GPU.";
  } else {
    return true;
  }
  fg.side.reset();
  return false;
}

void create_own_targets(gpu::Device& device, FrameGen& fg) {
  const auto drawn = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
                     wgpu::TextureUsage::CopySrc | wgpu::TextureUsage::CopyDst;
  const auto image = [&](std::string_view label, wgpu::TextureFormat format,
                         wgpu::TextureUsage usage) {
    return make_texture(device, label, fg.width, fg.height, 1, format, usage);
  };
  FrameInterpImages images;
  for (int i = 0; i < 2; ++i) {
    fg.frame_t[i] =
        image(i ? "framegen.frame.1" : "framegen.frame.0", wgpu::TextureFormat::RGBA8Unorm, drawn);
    fg.own_depth[i] =
        image(i ? "framegen.depth.1" : "framegen.depth.0", wgpu::TextureFormat::RGBA8Unorm, drawn);
    images.frame[i] = fg.frame_view[i] = fg.frame_t[i].CreateView();
    images.depth[i] = fg.own_depth_view[i] = fg.own_depth[i].CreateView();
  }
  fg.motion_t = image("framegen.motion", wgpu::TextureFormat::RG16Float, drawn);
  fg.output_t = image("framegen.made", wgpu::TextureFormat::RGBA8Unorm,
                      wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding |
                          wgpu::TextureUsage::CopySrc);
  images.motion = fg.motion_view = fg.motion_t.CreateView();
  images.made = fg.output_view = fg.output_t.CreateView();
  fg.depth_view = fg.own_depth_view[fg.current];
  create_frame_interp_targets(device, fg.interp, images, fg.width, fg.height);
}

}  // namespace

bool create_frame_gen(gpu::Device& device, gpu::PipelineSet& pipelines,
                      wgpu::TextureFormat surface_format, FrameGen& fg, std::string* why,
                      const FrameGenOptions& options) {
  fg.own = false;
  if (device.report.software && !options.software) {
    *why = "Frame generation needs a GPU: this machine draws on its processor.";
    return false;
  }
  if (options.own || device.report.backend != "metal" || !open_metalfx(device, fg, why)) {
    fg.own = true;
    create_frame_interp(device, pipelines, fg.interp);
  }
  create_frame_gen_passes(device, pipelines, surface_format, fg);
  why->clear();
  return true;
}

std::string_view frame_gen_maker(const FrameGen& fg) {
  if (fg.own) return "own";
  return fg.side ? "metalfx" : "none";
}

bool create_frame_gen_targets(gpu::Device& device, FrameGen& fg, const FrameTargets& targets,
                              std::string* why) {
  if (!fg.side && !fg.own) {
    *why = "Frame generation was not set up.";
    return false;
  }
  // Images of the last size stay with the side device (it frees them with itself).
  if (fg.side && fg.depth != 0 && fg.depth_t) give_back_all(device, fg, why);
  fg.width = targets.width;
  fg.height = targets.height;
  if (fg.own) {
    create_own_targets(device, fg);
    bind_frame_gen_targets(device, fg, targets);
    reset_frame_gen(fg);
    return true;
  }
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
  fg.pipelines = &pipelines;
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
  if (!fg.own) take_side_gpu_time(fg);
  if (!fg.previous) {  // nothing to make a frame from yet; the drawn one is shown alone
    fg.previous = true;
    return false;
  }
  if (fg.own) {
    GE_ZONE("framegen.interpolate");
    wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
    encode_frame_interp(fg.interp, *fg.pipelines, encoder, fg.current);
    const wgpu::CommandBuffer commands = encoder.Finish();
    device.queue.Submit(1, &commands);
    note_gpu_time(fg, take_frame_interp_ms(device, fg.interp));
    fg.made = true;
    return true;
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

void advance_frame_gen(FrameGen& fg) {
  fg.current = 1 - fg.current;
  if (fg.own) fg.depth_view = fg.own_depth_view[fg.current];
}

}  // namespace ge::render
