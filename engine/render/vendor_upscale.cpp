// A vendor's upscaler in the frame (vendor_upscale.hpp): the side device (VendorSide), the
// shared images handed to Dawn, the pack pass, and each frame's exchange around the upscaler.
//
// ge:summary A vendor's upscaler (DLSS, XeSS) in the frame: shared images, the pack, the exchange
// ge:keywords render dlss vendor-upscaler upscale native-side-path vulkan pack-depth
// ge:skill render
// ge:test tests/render_vendor_upscale_test.cpp
#include "render/vendor_upscale.hpp"

#include <string>

#include "render/vendor_upscale_pack.wgsl.hpp"

namespace ge::render {

namespace {

using Side = VendorSide;
using Use = gpu::SideImageUse;

// Every image handed to Dawn (after their creation, and after each scale).
bool share_all(gpu::Device& device, VendorUpscale& up, std::string* why) {
  up.colour_t = up.side->share(up.colour, device, why);
  up.depth_t = up.side->share(up.depth, device, why);
  up.motion_t = up.side->share(up.motion, device, why);
  up.output_t = up.side->share(up.output, device, why);
  return up.colour_t && up.depth_t && up.motion_t && up.output_t;
}

bool give_back_all(gpu::Device& device, VendorUpscale& up, std::string* why) {
  bool ok = up.side->give_back(up.colour, device, why);
  ok = up.side->give_back(up.depth, device, why) && ok;
  ok = up.side->give_back(up.motion, device, why) && ok;
  return up.side->give_back(up.output, device, why) && ok;
}

bool listed(const std::string& names, const std::string& name) {
  size_t at = 0;
  while ((at = names.find(name, at)) != std::string::npos) {
    const size_t end = at + name.size();
    if ((at == 0 || names[at - 1] == ' ') && (end == names.size() || names[end] == ' '))
      return true;
    at = end;
  }
  return false;
}

}  // namespace

void create_vendor_upscale_pack(gpu::Device& device, gpu::PipelineSet& pipelines,
                                VendorUpscale& up) {
  up.layout = make_layout(device, "upscale.pack", {Slot::depth, Slot::texture_raw},
                          wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::vendor_upscale_pack, "upscale.pack");
  wgpu::ColorTargetState targets[2] = {};
  targets[0].format = wgpu::TextureFormat::R32Float;
  targets[1].format = wgpu::TextureFormat::RG16Float;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = targets;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "upscale.pack";
  desc.layout = make_pipeline_layout(device, "upscale.pack", {up.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  up.p_pack = pipelines.add_render(device, desc);
}

void bind_vendor_upscale_targets(gpu::Device& device, VendorUpscale& up,
                                 const FrameTargets& targets) {
  up.group =
      make_group(device, "upscale.pack", up.layout, {targets.depth_view, targets.motion_view});
}

bool create_vendor_upscale(gpu::Device& device, gpu::PipelineSet& pipelines, VendorUpscale& up,
                           const std::string& vendor, std::string* why) {
  up.side = Side::open(device, why);
  if (!up.side) return false;
  if (!listed(up.side->caps().vendor_upscalers, vendor)) {
    const std::string& said = up.side->caps().vendor_why;
    *why = "The upscaler " + vendor + " does not run here" +
           (said.empty() ? " (this program was built without it)." : " (" + said + ").");
    up.side.reset();
    return false;
  }
  if (!up.side->can_share(device)) {
    *why = "The game's renderer cannot share images with the upscaler on this GPU.";
    up.side.reset();
    return false;
  }
  up.vendor = vendor;
  create_vendor_upscale_pack(device, pipelines, up);
  return true;
}

bool create_vendor_upscale_targets(gpu::Device& device, VendorUpscale& up,
                                   const FrameTargets& targets, uint32_t output_width,
                                   uint32_t output_height, std::string* why) {
  if (!up.side) {
    *why = "The upscaler was not set up.";
    return false;
  }
  // Images of the last size stay with the side device (it frees them with itself); a resize is
  // rare.
  if (up.colour != 0 && up.colour_t) give_back_all(device, up, why);
  up.in_width = targets.width;
  up.in_height = targets.height;
  up.out_width = output_width;
  up.out_height = output_height;
  up.colour = up.side->make_image(up.in_width, up.in_height, why, Use::hdr);
  up.depth = up.side->make_image(up.in_width, up.in_height, why, Use::depth);
  up.motion = up.side->make_image(up.in_width, up.in_height, why, Use::motion);
  up.output = up.side->make_image(output_width, output_height, why, Use::hdr);
  if (up.colour == 0 || up.depth == 0 || up.motion == 0 || up.output == 0) return false;
  if (!share_all(device, up, why)) return false;
  up.depth_view = up.depth_t.CreateView();
  up.motion_view = up.motion_t.CreateView();
  up.output_view = up.output_t.CreateView();
  bind_vendor_upscale_targets(device, up, targets);
  up.reset = true;
  return true;
}

void reset_vendor_upscale(VendorUpscale& up) { up.reset = true; }

void encode_vendor_upscale_inputs(VendorUpscale& up, const gpu::PipelineSet& pipelines,
                                  FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                                  const FrameTargets& targets) {
  wgpu::TexelCopyTextureInfo src{};
  src.texture = targets.hdr;
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = up.colour_t;
  const wgpu::Extent3D size{up.in_width, up.in_height, 1};
  encoder.CopyTextureToTexture(&src, &dst, &size);
  wgpu::RenderPassColorAttachment colour[2] = {};
  colour[0].view = up.depth_view;
  colour[1].view = up.motion_view;
  for (auto& c : colour) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.depthSlice = wgpu::kDepthSliceUndefined;
  }
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "upscale.pack");
  pass.SetPipeline(pipelines.render(up.p_pack));
  pass.SetBindGroup(0, up.group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

bool run_vendor_upscale(gpu::Device& device, VendorUpscale& up, const double jitter_px[2],
                        std::string* why) {
  if (!give_back_all(device, up, why)) return false;
  gpu::SideUpscale job;
  job.colour = up.colour;
  job.depth = up.depth;
  job.motion = up.motion;
  job.output = up.output;
  job.jitter[0] = static_cast<float>(jitter_px[0]);
  job.jitter[1] = static_cast<float>(jitter_px[1]);
  // The motion target holds this pixel's uv minus last frame's; the upscaler wants render pixels
  // toward last frame.
  job.motion_scale[0] = -static_cast<float>(up.in_width);
  job.motion_scale[1] = -static_cast<float>(up.in_height);
  job.reset = up.reset;
  job.depth_inverted = true;  // the frame's depth is reversed-z (render/frame.hpp)
  const bool scaled = up.side->upscale(up.vendor, job, why);
  std::string share_why;
  const bool shared = share_all(device, up, &share_why);
  if (scaled) up.reset = false;
  if (!shared && scaled) *why = share_why;
  return scaled && shared;
}

const wgpu::TextureView& vendor_upscale_output(const VendorUpscale& up) { return up.output_view; }

}  // namespace ge::render
