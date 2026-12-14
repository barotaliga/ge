// The side pass's depth in Dawn's frame (side_depth.hpp): a full-screen triangle that writes each
// R32F texel as the fragment's depth.
//
// ge:summary The side depth copy: a full-screen triangle writing R32F texels as fragment depth
// ge:keywords render side-path depth frag-depth depth-copy
// ge:skill render gpu
#include "render/side_depth.hpp"

#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

namespace {

constexpr const char* kWgsl = R"(
@group(0) @binding(0) var side: texture_2d<f32>;
@vertex fn side_depth_vs(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}
@fragment fn side_depth_fs(@builtin(position) at: vec4f) -> @builtin(frag_depth) f32 {
  return textureLoad(side, vec2i(at.xy), 0).r;
}
)";

}  // namespace

void create_side_depth_copy(gpu::Device& device, SideDepthCopy& out) {
  out.layout = make_layout(device, "side_depth", {Slot::texture_raw}, wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module = gpu::create_shader(device, kWgsl, "side_depth");
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "side_depth_fs";
  wgpu::DepthStencilState depth{};
  depth.format = wgpu::TextureFormat::Depth32Float;
  depth.depthWriteEnabled = wgpu::OptionalBool::True;
  depth.depthCompare = wgpu::CompareFunction::Always;
  wgpu::RenderPipelineDescriptor pd{};
  pd.label = "side_depth";
  pd.layout = make_pipeline_layout(device, "side_depth", {out.layout});
  pd.vertex.module = module;
  pd.vertex.entryPoint = "side_depth_vs";
  pd.depthStencil = &depth;
  pd.fragment = &fragment;
  out.pipeline = device.device.CreateRenderPipeline(&pd);
}

void copy_side_depth(gpu::Device& device, const SideDepthCopy& copy, wgpu::CommandEncoder& encoder,
                     const wgpu::TextureView& side_depth, const wgpu::TextureView& depth) {
  const wgpu::BindGroup group = make_group(device, "side_depth", copy.layout, {side_depth});
  wgpu::RenderPassDepthStencilAttachment target{};
  target.view = depth;
  target.depthLoadOp = wgpu::LoadOp::Clear;  // every texel is written
  target.depthStoreOp = wgpu::StoreOp::Store;
  target.depthClearValue = 1.0f;
  wgpu::RenderPassDescriptor rp{};
  rp.depthStencilAttachment = &target;
  wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
  pass.SetPipeline(copy.pipeline);
  pass.SetBindGroup(0, group);
  pass.Draw(3);
  pass.End();
}

}  // namespace ge::render
