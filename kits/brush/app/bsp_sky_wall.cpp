// Sky faces hide what stands behind them (bsp_sky_wall.hpp).
//
// ge:summary The sky's faces marked, their depth cleared for the sky and put back after it
// ge:keywords sky-wall open_sky close_sky sky-mask sky-wall-pass depth-restore
// ge:skill brush render
#include "brush/app/bsp_sky_wall.hpp"

#include "brush/app/bsp_draw_internal.hpp"

namespace ge::brush::app {

using namespace detail::bsp_draw;

namespace {

// Whether the engine's sky fills this frame's sky faces: none of the map's own pictures, nor a
// flat colour (bsp.wgsl's sky faces, which mark no pixel then).
bool sky_lent(const BspDraw& d) {
  return d.options.mode == Mode::v2 && d.range[kSky][1] > 0 && !d.options.pack_sky &&
         !d.options.fast_sky && world_look_made(d);
}

// The sky's faces by `pipeline`: those the cull keeps, or (`all`, a view of its own) every one.
void draw_sky_faces(const BspDraw& d, wgpu::RenderPassEncoder& pass,
                    const wgpu::RenderPipeline& pipeline, const r::FrameGroup& frame, bool all,
                    r::FrameRecorder& rec) {
  pass.SetPipeline(pipeline);
  pass.SetBindGroup(0, world_frame(d, frame));
  pass.SetBindGroup(1, d.trace.group);
  pass.SetBindGroup(2, d.group);
  if (d.pages) pass.SetBindGroup(3, d.pages->group());
  pass.SetVertexBuffer(0, d.vertices);
  const bool culled = !all && d.options.cull && d.cull.chunks > 0;
  pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
  if (culled)
    pass.DrawIndexedIndirect(d.cull.args, cull_args_at(kSky));
  else
    pass.DrawIndexed(d.range[kSky][1], 1, d.range[kSky][0], 0, 0);
  ++rec.current().draws;
}

wgpu::RenderPassDepthStencilAttachment kept_depth(const wgpu::TextureView& view) {
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = view;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  return depth;
}

void put_back(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
              wgpu::CommandEncoder& encoder, const wgpu::TextureView& view,
              const r::FrameGroup& frame, bool all) {
  const wgpu::RenderPassDepthStencilAttachment depth = kept_depth(view);
  wgpu::RenderPassDescriptor desc{};
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass =
      rec.render(encoder, desc, all ? "bsp.portal.sky.wall" : "bsp.sky.wall");
  draw_sky_faces(d, pass, pipelines.render(d.p_sky_wall), frame, all, rec);
  pass.End();
}

}  // namespace

bool sky_opens_late(const BspDraw& d) {
  return sky_lent(d) && world_look(d) == WorldLook::modern &&
         d.p_sky_mask != gpu::PipelineSet::kNone;
}

void open_sky(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
              wgpu::CommandEncoder& encoder, const r::FrameTargets& targets,
              const r::FrameGroup& frame) {
  if (!d.sky_shown || !sky_opens_late(d)) {
    rec.compute(encoder, "bsp.sky").End();
    return;
  }
  {
    wgpu::RenderPassColorAttachment mask{};
    mask.view = d.mask_view;
    mask.loadOp = wgpu::LoadOp::Clear;
    mask.storeOp = wgpu::StoreOp::Store;
    mask.clearValue = {0, 0, 0, 0};
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthReadOnly = true;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &mask;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "bsp.sky", 0, 2);
    draw_sky_faces(d, pass, pipelines.render(d.p_sky_mask), frame, false, rec);
    pass.End();
  }
  const wgpu::RenderPassDepthStencilAttachment depth = kept_depth(targets.depth_view);
  wgpu::RenderPassDescriptor desc{};
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "bsp.sky", 1, 2);
  pass.SetPipeline(pipelines.render(d.p_fix));
  pass.SetBindGroup(0, d.fix_group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

void close_sky(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
               wgpu::CommandEncoder& encoder, const r::FrameTargets& targets,
               const r::FrameGroup& frame) {
  if (!d.sky_shown || !sky_lent(d) || d.p_sky_wall == gpu::PipelineSet::kNone) {
    rec.compute(encoder, "bsp.sky.wall").End();
    return;
  }
  put_back(d, pipelines, rec, encoder, targets.depth_view, frame, false);
}

void close_sky_view(const BspDraw& d, const BspView& view, const gpu::PipelineSet& pipelines,
                    r::FrameRecorder& rec, wgpu::CommandEncoder& encoder) {
  if (!view.on || !sky_lent(d) || d.p_sky_wall == gpu::PipelineSet::kNone) return;
  put_back(d, pipelines, rec, encoder, view.depth_view, view.frame, true);
}

}  // namespace ge::brush::app
