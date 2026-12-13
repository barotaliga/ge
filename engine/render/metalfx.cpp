// MetalFX in the frame (metalfx.hpp): the side device, the shared images handed to Dawn, the pack
// pass, and each frame's exchange around the scaler.
//
// ge:summary MetalFX's temporal scaler in the frame: shared images, the pack, the exchange
// ge:keywords render metalfx upscale temporal-scaler native-side-path pack-depth
// ge:skill render
// ge:test tests/render_metalfx_test.cpp
#include "render/metalfx.hpp"

#include <string>

#include "render/metalfx_pack.wgsl.hpp"

namespace ge::render {

namespace {

using Side = gpu::MetalSide;

// MetalFX reads the jitter as where the colour's samples sit in their pixels; the engine's is the
// shift of the projection (taa_jitter): the sample sits the other way.
constexpr double kJitterSign = -1.0;

// Every image handed to Dawn (after their creation, and after each scale).
bool share_all(gpu::Device& device, MetalFx& fx, std::string* why) {
  fx.colour_t = fx.side->share(fx.colour, device, why);
  fx.depth_t = fx.side->share(fx.depth, device, why);
  fx.motion_t = fx.side->share(fx.motion, device, why);
  fx.output_t = fx.side->share(fx.output, device, why);
  return fx.colour_t && fx.depth_t && fx.motion_t && fx.output_t;
}

bool give_back_all(gpu::Device& device, MetalFx& fx, std::string* why) {
  bool ok = fx.side->give_back(fx.colour, device, why);
  ok = fx.side->give_back(fx.depth, device, why) && ok;
  ok = fx.side->give_back(fx.motion, device, why) && ok;
  return fx.side->give_back(fx.output, device, why) && ok;
}

}  // namespace

void create_metalfx_pack(gpu::Device& device, gpu::PipelineSet& pipelines, MetalFx& fx) {
  fx.layout = make_layout(device, "metalfx.pack", {Slot::depth, Slot::texture_raw},
                          wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::metalfx_pack, "metalfx.pack");
  wgpu::ColorTargetState targets[2] = {};
  targets[0].format = wgpu::TextureFormat::RGBA8Unorm;
  targets[1].format = wgpu::TextureFormat::RG16Float;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = targets;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "metalfx.pack";
  desc.layout = make_pipeline_layout(device, "metalfx.pack", {fx.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  fx.p_pack = pipelines.add_render(device, desc);
}

void bind_metalfx_targets(gpu::Device& device, MetalFx& fx, const FrameTargets& targets) {
  fx.group =
      make_group(device, "metalfx.pack", fx.layout, {targets.depth_view, targets.motion_view});
}

bool create_metalfx(gpu::Device& device, gpu::PipelineSet& pipelines, MetalFx& fx,
                    std::string* why) {
  fx.side = Side::open(device, why);
  if (!fx.side) return false;
  if (fx.side->caps().upscaler != "metalfx") {
    *why = "This GPU has no MetalFX temporal scaler.";
    fx.side.reset();
    return false;
  }
  if (!fx.side->can_share(device)) {
    *why = "The game's renderer cannot share textures with MetalFX on this GPU.";
    fx.side.reset();
    return false;
  }
  create_metalfx_pack(device, pipelines, fx);
  return true;
}

bool create_metalfx_targets(gpu::Device& device, MetalFx& fx, const FrameTargets& targets,
                            uint32_t output_width, uint32_t output_height, std::string* why) {
  if (!fx.side) {
    *why = "MetalFX was not set up.";
    return false;
  }
  // Images of the last size stay with the side device (it frees them with itself); a resize is
  // rare.
  if (fx.colour != 0 && fx.colour_t) give_back_all(device, fx, why);
  fx.in_width = targets.width;
  fx.in_height = targets.height;
  fx.out_width = output_width;
  fx.out_height = output_height;
  Side::ScalerDesc desc;
  desc.in_width = fx.in_width;
  desc.in_height = fx.in_height;
  desc.out_width = output_width;
  desc.out_height = output_height;
  fx.scaler = fx.side->make_scaler(desc, why);
  if (fx.scaler == 0) return false;
  fx.colour = fx.side->make_image(fx.in_width, fx.in_height, why, Side::Format::rgba16f);
  fx.depth = fx.side->make_image(fx.in_width, fx.in_height, why, Side::Format::rgba8);
  fx.motion = fx.side->make_image(fx.in_width, fx.in_height, why, Side::Format::rg16f);
  fx.output = fx.side->make_image(output_width, output_height, why, Side::Format::rgba16f);
  if (fx.colour == 0 || fx.depth == 0 || fx.motion == 0 || fx.output == 0) return false;
  if (!share_all(device, fx, why)) return false;
  fx.depth_view = fx.depth_t.CreateView();
  fx.motion_view = fx.motion_t.CreateView();
  fx.output_view = fx.output_t.CreateView();
  bind_metalfx_targets(device, fx, targets);
  fx.reset = true;
  return true;
}

void reset_metalfx(MetalFx& fx) { fx.reset = true; }

void encode_metalfx_inputs(gpu::Device&, MetalFx& fx, const gpu::PipelineSet& pipelines,
                           FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                           const FrameTargets& targets) {
  wgpu::TexelCopyTextureInfo src{};
  src.texture = targets.hdr;
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = fx.colour_t;
  const wgpu::Extent3D size{fx.in_width, fx.in_height, 1};
  encoder.CopyTextureToTexture(&src, &dst, &size);
  wgpu::RenderPassColorAttachment colour[2] = {};
  colour[0].view = fx.depth_view;
  colour[1].view = fx.motion_view;
  for (auto& c : colour) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.depthSlice = wgpu::kDepthSliceUndefined;
  }
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "metalfx.pack");
  pass.SetPipeline(pipelines.render(fx.p_pack));
  pass.SetBindGroup(0, fx.group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

bool run_metalfx(gpu::Device& device, MetalFx& fx, const double jitter_px[2], std::string* why) {
  if (!give_back_all(device, fx, why)) return false;
  Side::UpscaleFrame f;
  f.colour = fx.colour;
  f.depth = fx.depth;
  f.motion = fx.motion;
  f.output = fx.output;
  f.jitter_x = static_cast<float>(kJitterSign * jitter_px[0]);
  f.jitter_y = static_cast<float>(kJitterSign * jitter_px[1]);
  // The motion target holds this pixel's uv minus last frame's; MetalFX wants render pixels
  // toward last frame.
  f.motion_scale_x = -static_cast<float>(fx.in_width);
  f.motion_scale_y = -static_cast<float>(fx.in_height);
  f.reset = fx.reset;
  const bool scaled = fx.side->upscale(fx.scaler, f, why);
  std::string share_why;
  const bool shared = share_all(device, fx, &share_why);
  if (scaled) fx.reset = false;
  if (!shared && scaled) *why = share_why;
  return scaled && shared;
}

const wgpu::TextureView& metalfx_output(const MetalFx& fx) { return fx.output_view; }

}  // namespace ge::render
