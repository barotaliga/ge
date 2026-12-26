// THE MODELS AND THE FIRES IN THE WATER'S MIRROR: a pool's planar mirror is the map drawn again
// (brush/app/bsp_views.hpp); the lamps on its walls, the players on its bank and the torches' fires
// are laid into it here (brush/app/water_figures.hpp), each where the room has it.
//
// ge:summary The lamps, players, items and flames drawn into the water's planar mirror
// ge:keywords water-mirror water-reflection mirrored-models mirrored-flames encode_mirrored
// ge:keywords mirrors_figures prepare_mirrored lamps torches players pool
// ge:skill water render
// ge:test tests/brush_water_figures_test.cpp
#include <algorithm>

#include "shooters_edge/client/world_extras_internal.hpp"

namespace shooters_edge::client {
namespace ba = ge::brush::app;
namespace gr = ge::render;

namespace {
constexpr const char* kPass = "water.figures";
}

void create_mirrored(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines, WorldExtras& x,
                     const wgpu::BindGroupLayout& frame, const gr::Sky& sky) {
  ba::create_water_figures(d, pipelines, x.figures, frame, sky);
  // The flames' own pass over a list of their own: seen from the eye's image.
  for (gr::Flames& f : x.mirror_flames) {
    f = x.flames;
    f.list = gr::make_buffer(d, "water.flames", uint64_t{gr::kMaxFlames} * sizeof(gr::GpuFlame),
                             wgpu::BufferUsage::Storage);
  }
}

bool mirrors_figures(const WorldExtras& x) {
  return std::ranges::any_of(x.figures.at,
                             [](const ba::WaterFigures::Pool& p) { return p.mirror.on; });
}

void prepare_mirrored(ge::gpu::Device& d, WorldExtras& x, const gr::FrameView& view,
                      const gr::FrameUniforms& uniforms) {
  ba::prepare_water_figures(d, x.figures, x.views, view, uniforms, true);
  for (size_t k = 0; k < x.views.size(); ++k) {
    gr::Flames& f = x.mirror_flames[k];
    f.count = 0;
    if (!x.figures.at[k].mirror.on) continue;
    const double level = x.views[k].level;
    std::vector<gr::Flame> over;
    for (const gr::Flame& fire : x.fires)
      if (fire.base[1] > level) over.push_back(fire);
    if (over.empty()) continue;
    gr::FrameView image = view;
    image.eye[1] = 2 * level - view.eye[1];
    gr::prepare_flames(d, f, over, image);
    const wgpu::TextureView& depth = x.views[k].mirror.depth_view;
    if (x.mirror_flames_over[k] == depth.Get()) continue;
    x.mirror_flames_over[k] = depth.Get();
    gr::bind_flame_targets(d, f, ba::fire_targets(x.figures, x.views[k]));
  }
}

void encode_mirrored(const WorldExtras& x, const WorldModels& models,
                     const ge::gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                     wgpu::CommandEncoder& e) {
  int parts = 0;
  for (size_t k = 0; k < x.views.size(); ++k)
    if (x.figures.at[k].mirror.on) parts += 2 + (x.mirror_flames[k].count > 0 ? 2 : 0);
  if (parts == 0) return rec.idle(e, kPass);
  int part = 0;
  for (size_t k = 0; k < x.views.size(); ++k) {
    if (!x.figures.at[k].mirror.on) continue;
    draw_mirrored_models(models, pipelines, rec, e, x.figures.picture, x.figures.at[k].frame, kPass,
                         part++, parts, false);
    ba::lay_water_figures(x.figures, k, x.views[k], pipelines, rec, e, kPass, part++, parts);
    if (x.mirror_flames[k].count == 0) continue;
    const gr::FrameTargets into = ba::fire_targets(x.figures, x.views[k]);
    wgpu::RenderPassColorAttachment colours[2]{};
    colours[0].view = into.hdr_view;
    colours[1].view = into.motion_view;
    for (auto& c : colours) c.loadOp = wgpu::LoadOp::Clear;
    colours[0].storeOp = wgpu::StoreOp::Store;
    colours[1].storeOp = wgpu::StoreOp::Discard;
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = into.depth_view;
    depth.depthReadOnly = true;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 2;
    desc.colorAttachments = colours;
    desc.depthStencilAttachment = &depth;
    gr::OverPass over{rec, e, into, kPass, rec.render_part(e, desc, kPass, part++, parts)};
    gr::draw_flames(x.mirror_flames[k], pipelines, over, x.views[k].mirror.frame);
    over.end();
    ba::lay_water_fires(x.figures, k, x.views[k], pipelines, rec, e, kPass, part++, parts);
  }
}

}  // namespace shooters_edge::client
