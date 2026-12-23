// The map's debugging views on the world's frame: Quake III Arena's cheats on its classic
// picture's view (Q3FxSwitches: the eye's cluster and area, r_measureOverdraw's line), and the same
// switches over Quake's and Quake II's maps (29, 38): `r_drawworld 0` leaves the world's own faces
// and sky out (doors and lifts still drawn), `r_nocull` the view's edges (the map's visibility
// still decides; r_novis is world_draw.cpp's), and `r_showtris` (Quake II's `gl_showtris`) draws
// the edges of every triangle the frame's set holds in white over the picture, under the 2D.
//
// ge:summary The map's debug views on the frame: r_showtris, r_drawworld, r_nocull, overdraw
// ge:keywords debug-view r_showtris gl_showtris r_drawworld r_nocull r_showcluster
// ge:keywords r_measureoverdraw classic_view_switches bsp_debug_views prepare_bsp_tris
// ge:skill render brush shooter
#include <algorithm>
#include <cstdio>
#include <string>

#include "brush/app/bsp_cull.hpp"
#include "brush/app/bsp_draw.hpp"
#include "brush/app/material_lines.hpp"
#include "brush/map.hpp"
#include "render/frame.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"
#include "shooters_edge/client/world_materials.hpp"

namespace shooters_edge::client::detail::world_draw {

// Quake III Arena's map cheats on the classic picture's view (Q3FxSwitches), and the eye's
// cluster and area noted each time they change while r_showcluster asks.
void classic_view_switches(WorldDraw& f, ba::MaterialView& eye) {
  const ge::classic::Q3FxSwitches& on = f.picture->q3fx;
  eye.near_units = std::clamp(on.near_units, 0.001f, 200.0f);
  eye.no_vis = on.no_vis;
  eye.no_cull = on.no_cull;
  eye.no_world = !on.draw_world;
  eye.no_curves = on.no_curves;
  eye.no_sun = !on.draw_sun;
  eye.show_tris = on.show_tris;
  eye.show_normals = on.show_normals;
  eye.measure_overdraw = on.measure_overdraw;
  eye.show_images = on.show_images;
  if (!on.lock_vis) {
    f.sight_held = false;
  } else {
    if (!f.sight_held) std::copy_n(eye.eye, 3, f.sight_kept);
    f.sight_held = true;
    eye.sight_at = f.sight_kept;
  }
  const ge::brush::Map& map = f.scene.map;
  if (!on.show_cluster || map.leaves.empty()) {
    f.said_cluster = f.said_area = -2;
    return;
  }
  const size_t at = std::min<size_t>(ge::brush::leaf_at(map, eye.eye), map.leaves.size() - 1);
  const ge::brush::Leaf& leaf = map.leaves[at];
  if (leaf.cluster == f.said_cluster && leaf.area == f.said_area) return;
  f.said_cluster = leaf.cluster;
  f.said_area = leaf.area;
  f.note = "cluster:" + std::to_string(leaf.cluster) + "  area:" + std::to_string(leaf.area);
}

// r_measureOverdraw's line, once a second while it is on.
void say_overdraw(WorldDraw& f, double now_s) {
  if (!f.picture->q3fx.measure_overdraw) {
    f.overdraw_said_s = -1;
    return;
  }
  if (f.overdraw_said_s >= 0 && now_s - f.overdraw_said_s < 1 && now_s >= f.overdraw_said_s) return;
  f.overdraw_said_s = now_s;
  char line[64];
  std::snprintf(line, sizeof line, "%.2f overdraw", materials_stats(*f.materials).overdraw);
  f.note = line;
}

void bsp_debug_views(const WorldDraw& f, ba::Options& o) {
  if (f.picture == nullptr) return;
  const ge::classic::Q3FxSwitches& on = f.picture->q3fx;
  o.no_world = !on.draw_world;
  o.no_frustum = on.no_cull;
  // Both are steps of the cull: a world left out needs it on.
  if (o.no_world) o.cull = true;
}

void prepare_bsp_tris(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                      const ba::Options& o) {
  f.tris.count = 0;
  if (f.picture == nullptr || !f.picture->q3fx.show_tris || !f.has_map) return;
  if (!f.tris.made) {  // the first frame it is on: its one pipeline compiled there and then
    ba::create_material_lines(d, f.pipelines, f.tris, f.format, wgpu::TextureFormat::Undefined);
    f.pipelines.finish(d);
  }
  ba::bsp_set_edges(f.bsp.cull, f.scene, view.eye, o.cull && f.bsp.cull.chunks > 0, &f.tris_points);
  // The camera unjittered: the lines are drawn over the finished picture.
  gr::FrameUniforms u{};
  gr::fill_uniforms(u, view, f.w, f.h);
  float rows[4][4];
  for (size_t row = 0; row < 4; ++row)
    for (size_t col = 0; col < 4; ++col) rows[row][col] = u.view_proj[col * 4 + row];
  ba::prepare_material_lines(d, f.tris, f.tris_points, rows, 1.0f);
}

void encode_bsp_tris(WorldDraw& f, wgpu::CommandEncoder& e, const wgpu::TextureView& target) {
  if (f.tris.count < 2) return;
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = f.rec.render(e, desc, "bsp.tris");
  pass.SetViewport(float(f.seen.x), float(f.seen.y), float(f.seen.w), float(f.seen.h), 0, 1);
  ba::encode_material_lines(f.tris, f.pipelines, pass);
  ++f.rec.current().draws;
  pass.End();
}

}  // namespace shooters_edge::client::detail::world_draw
