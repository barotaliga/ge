// THE TRAILS IN THE WORLD'S FRAME (world_draw_internal.hpp): what the frame's effects laid
// (FxFrame::trails, trail_lines, gusts; world_fx_trails.cpp) handed to the engine's strands
// (render/strands.hpp), lit by the room where it lies and wet where it is under water. A trail
// whose thing is laid no more is let go: its smoke lives on by itself.
//
// ge:summary The frame's trails handed to the engine's strands: light, water, begun and let go
// ge:keywords trails strands prepare_world_strands gust smoke-light wet bubbles
// ge:skill render shooter
// ge:test games/shooters_edge/labs/gpu_se_weapon_fx_lab.cpp
#include "brush/survey.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/strands.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace gr = ge::render;

namespace {

constexpr double kRewindS = 1;  // a clock run back this far is another moment
constexpr float kGustReachM = 2.5f, kGustPushM = 1.2f;  // a blast's wind on the smoke round it

gr::StrandPoint point_at(const WorldDraw& f, const double at[3], uint32_t tint, double t) {
  gr::StrandPoint p;
  for (int k = 0; k < 3; ++k) p.at[k] = at[k];
  p.t_s = t;
  p.tint = tint;
  gas_light_at(f, at, p.light);
  return p;
}

bool under_water(const WorldDraw& f, const double at[3]) {
  if (!f.has_map) return false;
  const float p[3] = {float(at[0] / ge::brush::kUnitM), float(at[2] / ge::brush::kUnitM),
                      float(at[1] / ge::brush::kUnitM)};
  const ge::brush::Cell c = ge::brush::cell_at(f.scene.map, p);
  return c == ge::brush::Cell::water || c == ge::brush::Cell::slime;
}

// The strands' pass, made with the modern look's or by the first trail after a classic load.
void make_strands(ge::gpu::Device& d, WorldDraw& f) {
  GE_ZONE("load.strands");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  gr::create_strands(d, f.pipelines, f.strands, f.layout);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  f.strands_later = false;
  gr::bind_strand_targets(d, f.strands, f.targets);
}

}  // namespace

void prepare_world_strands(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const gr::FrameView& view) {
  if (f.strands_later) {
    if (fx.trails.empty() && fx.trail_lines.empty()) return;
    make_strands(d, f);
  }
  const double t = view.time_s;
  if (t < f.trails_at - kRewindS) {
    gr::clear_strands(f.strands);
    f.trails.clear();
  }
  f.trails_at = t;
  for (auto& [key, laid] : f.trails) laid.now = false;
  for (const TrailPoint& p : fx.trails) {
    WorldDraw::Trail& laid = f.trails[p.key];
    if (laid.id != 0 && laid.look != p.look) {  // another thing of that number
      gr::end_strand(f.strands, laid.id);
      laid.id = 0;
    }
    gr::StrandPoint at = point_at(f, p.at, p.tint, t);
    at.wet = under_water(f, p.at);
    if (laid.id == 0 || !gr::lay_strand(f.strands, laid.id, at)) {
      laid.id = gr::begin_strand(f.strands, *p.look, uint32_t(p.key) * 2654435761u + laid.begun++);
      gr::lay_strand(f.strands, laid.id, at);
    }
    laid.look = p.look;
    laid.now = true;
  }
  std::erase_if(f.trails, [&](const auto& kv) {
    if (!kv.second.now) gr::end_strand(f.strands, kv.second.id);
    return !kv.second.now;
  });
  for (const TrailLine& line : fx.trail_lines) {
    double from[3] = {line.from[0], line.from[1], line.from[2]};
    if (float at[3]; line.gun_of > 0 && f.materials != nullptr &&
                     materials_beam_muzzle(*f.materials, line.gun_of, at)) {
      const ge::camera::Vec3 tip = engine_point({at[0], at[1], at[2]});
      from[0] = tip.x, from[1] = tip.y, from[2] = tip.z;
    }
    gr::StrandPoint a = point_at(f, from, line.tint, t), b = point_at(f, line.to, line.tint, t);
    a.wet = b.wet = line.wet;
    gr::lay_line(f.strands, *line.look, line.seed, a, b);
  }
  for (const std::array<double, 3>& g : fx.gusts)
    gr::gust(f.strands, g.data(), t, kGustReachM, kGustPushM);
  gr::prepare_strands(d, f.strands, view);
}

}  // namespace shooters_edge::client::detail::world_draw
