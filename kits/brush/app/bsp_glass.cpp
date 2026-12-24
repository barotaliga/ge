// A map's windows drawn as real glass (bsp_glass.hpp).
//
// ge:summary Defines the BSP renderer's half of real glass: panes taken, rooms' faces drawn
// ge:keywords bsp glass window pane take_panes runs_left prepare_bsp_glass encode_bsp_glass
// ge:skill brush render
// ge:test tests/brush_windows_test.cpp
#include "brush/app/bsp_glass.hpp"
#include "brush/survey.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ge::brush::app {

namespace r = ::ge::render;

namespace {

constexpr double kStill = 0.002;  // m: a model this near its planned place is home

PaneState state_of(const GpuMover& m, const std::array<double, 3>& home) {
  if (m.range[2] != 0) return PaneState::gone;
  for (size_t k = 0; k < 3; ++k)
    if (std::fabs(double(m.offset[k]) - home[k]) > kStill) return PaneState::away;
  // Turned by any angle worth seeing (a quaternion of a turn t has |w| = cos(t / 2)).
  return std::fabs(m.rotation[3]) < 0.99999f ? PaneState::away : PaneState::home;
}

double off_box(const r::Glass::Bounds& b, const double at[3]) {
  double d2 = 0;
  for (int k = 0; k < 3; ++k) {
    const double d = at[k] - std::clamp(at[k], b.lo[k], b.hi[k]);
    d2 += d * d;
  }
  return d2;
}

// Whether the light at `at` shines on the front of a sheet, no wall between: looked for where the
// pane mirrors it to `eye`, or at the nearest its glass comes to that.
bool lamp_on(const Map& map, const glass::Sheet& s, const r::Glass::Bounds& b, const double at[3],
             const double eye[3]) {
  constexpr double kOff = 0.05;  // m before the pane
  const double n[3] = {s.normal.x, s.normal.y, s.normal.z};
  const double m[3] = {s.middle.x, s.middle.y, s.middle.z};
  double lit = 0, seen = 0;
  for (int k = 0; k < 3; ++k) lit += (at[k] - m[k]) * n[k], seen += (eye[k] - m[k]) * n[k];
  if (lit <= 0) return false;
  double p[3];
  for (int k = 0; k < 3; ++k) {
    const double from = eye[k] - n[k] * seen, to = at[k] - n[k] * lit;
    const double share = seen > 0 ? seen / (seen + lit) : 0.5;
    p[k] = std::clamp(from + (to - from) * share, double(b.lo[k]), double(b.hi[k])) + n[k] * kOff;
  }
  const double pane[3] = {p[0] / kUnitM, p[2] / kUnitM, p[1] / kUnitM};
  const double lamp[3] = {at[0] / kUnitM, at[2] / kUnitM, at[1] / kUnitM};
  return line_clear(map, pane, lamp);
}

}  // namespace

void create_bsp_glass(gpu::Device& device, gpu::PipelineSet& pipelines, BspGlass& g,
                      const wgpu::BindGroupLayout& layout, const r::Sky& sky,
                      const r::GlassSettings& settings) {
  r::create_glass(device, pipelines, g.glass, settings);
  for (int f = 0; f < 6; ++f) {
    BspView& v = g.faces[f];
    if (f > 0) {  // one pair of targets nobody reads, for all six
      v.motion = g.faces[0].motion, v.motion_view = g.faces[0].motion_view;
      v.mask = g.faces[0].mask, v.mask_view = g.faces[0].mask_view;
    } else {
      v.motion = nullptr;
    }
    create_bsp_face(device, v, layout, sky, g.glass.settings.size, g.glass.face_uniforms[f],
                    g.glass.face_colour_view, g.glass.face_depth_view);
  }
  g.share = {};
  g.share.models = true;
  g.made = true;
}

void set_bsp_glass(gpu::Device& device, BspGlass& g, WindowPlan windows) {
  g.windows = std::move(windows);
  r::set_glass(device, g.glass, g.windows.plan, g.windows.pictures);
  g.state.clear();
  g.sight_leaf = ~0u;
  g.share.of = nullptr;
}

std::vector<std::array<uint32_t, 2>> runs_left(const BspDraw& d, const WindowPlan& windows,
                                               std::span<const PaneState> state) {
  std::vector<std::array<uint32_t, 2>> out;
  const auto see_through = [&](uint32_t at) {
    for (Kind k : {kGlass, kGlassThin})
      if (at >= d.range[k][0] && at < d.range[k][0] + d.range[k][1]) return true;
    return false;
  };
  // A surface's model: the world's come first, then each model's own run.
  std::vector<uint32_t> model(d.face_draws.size(), 0);
  const std::vector<Model>& models = d.scene->map.models;
  for (uint32_t m = 1; m < models.size(); ++m)
    for (uint32_t i = 0; i < models[m].surface_count; ++i)
      if (const uint32_t s = models[m].first_surface + i; s < model.size()) model[s] = m;
  for (size_t s = 0; s < d.face_draws.size(); ++s) {
    const uint32_t first = d.face_draws[s][0], count = d.face_draws[s][1];
    if (count == 0 || !see_through(first)) continue;
    const bool taken = s < windows.taken.size() && windows.taken[s] != 0;
    const bool home = model[s] >= state.size() || state[model[s]] == PaneState::home;
    if (taken && home) continue;
    if (!out.empty() && out.back()[0] + out.back()[1] == first)
      out.back()[1] += count;
    else
      out.push_back({first, count});
  }
  return out;
}

void take_panes(BspDraw& d, BspGlass& g, bool on) {
  g.on = on && g.made && !g.windows.empty();
  d.panes_taken = g.on;
  if (!g.on) {
    g.state.clear();
    g.left_out.clear();
    return;
  }
  bool changed = g.state.size() != g.windows.home.size();
  if (changed) g.state.assign(g.windows.home.size(), PaneState::home);
  for (size_t m = 1; m < g.state.size() && m < d.mover_rows.size(); ++m) {
    const PaneState now = state_of(d.mover_rows[m], g.windows.home[m]);
    changed = changed || now != g.state[m];
    g.state[m] = now;
  }
  if (!changed) return;
  d.panes_left = runs_left(d, g.windows, g.state);
  g.left_out = g.windows.taken;
  const std::vector<Model>& models = d.scene->map.models;
  for (size_t m = 1; m < g.state.size() && m < models.size(); ++m)
    if (g.state[m] != PaneState::home)
      std::fill_n(g.left_out.begin() + models[m].first_surface, models[m].surface_count,
                  uint8_t{0});
}

void prepare_bsp_glass(gpu::Device& device, const BspDraw& d, BspGlass& g, const r::FrameView& view,
                       const r::FrameUniforms& main, std::span<const r::GlassLamp> lamps,
                       std::span<const std::array<double, 3>> bodies, bool own_body) {
  if (!g.on) return;
  const Map& map = d.scene->map;
  const size_t sheets = g.windows.plan.sheets.size();
  const float at[3] = {float(view.eye[0] / kUnitM), float(view.eye[2] / kUnitM),
                       float(view.eye[1] / kUnitM)};
  const uint32_t leaf = map.leaves.empty() ? 0 : leaf_at(map, at);
  if (leaf != g.sight_leaf || g.in_sight.size() != sheets) {
    g.sight_leaf = leaf;
    g.in_sight.resize(sheets);
    for (uint32_t i = 0; i < sheets; ++i)
      g.in_sight[i] = window_may_show(map, g.windows, i, leaf) ? 1 : 0;
  }
  g.hidden.resize(sheets);
  bool figures = false;
  for (size_t i = 0; i < sheets; ++i) {
    const uint32_t m = g.windows.sheet_model[i];
    g.hidden[i] = g.in_sight[i] == 0 || (m < g.state.size() && g.state[m] != PaneState::home);
    if (g.hidden[i] != 0 || figures || i >= g.glass.bounds.size()) continue;
    const auto near = [&](const double p[3]) {
      return off_box(g.glass.bounds[i], p) < kMirrorNear * kMirrorNear;
    };
    figures = (own_body && near(view.eye)) ||
              std::ranges::any_of(bodies, [&](const auto& b) { return near(b.data()); });
  }
  g.lamps.clear();
  for (const r::GlassLamp& l : lamps)
    for (size_t i = 0; i < std::min(sheets, g.glass.bounds.size()); ++i) {
      if (g.hidden[i] != 0 ||
          !lamp_on(map, g.windows.plan.sheets[i], g.glass.bounds[i], l.at, view.eye))
        continue;
      g.lamps.push_back(l);
      break;
    }
  const r::GlassWork& work =
      r::prepare_glass(device, g.glass, view, main, g.lamps, g.hidden, figures);
  if (work.count > 0 && g.open_of.Get() != d.uniform.Get()) {
    g.open.fix = bsp_face_sky(device, d, g.faces[0]);  // one mask for all six
    g.open_of = d.uniform;
  }
  const float eye[3] = {float(work.eye[0]), float(work.eye[1]), float(work.eye[2])};
  for (int f = work.first; f < work.first + work.count; ++f) {
    float vp[16], inv[16];
    r::cube_face_matrices(f, r::kRoomProbeNear, vp, inv);
    prepare_bsp_face(device, g.faces[f], main, vp, inv, eye);
  }
}

void encode_bsp_glass(const BspDraw& d, BspGlass& g, const gpu::PipelineSet& pipelines,
                      r::FrameRecorder& rec, wgpu::CommandEncoder& encoder, const r::Sky* sky) {
  const r::GlassWork& work = g.glass.work;
  if (!g.on) return;
  g.open.sky = sky;
  for (int f = work.first; f < work.first + work.count; ++f) {
    r::FrameUniforms u = g.faces[f].staged;
    r::cube_face_uniforms(u, work.eye, f, g.glass.settings.size);  // for its planes alone
    share_of_view(d, g.share, work.eye, u.planes);
    encode_bsp_face(d, g.faces[f], pipelines, rec, encoder, "glass.face", f - work.first,
                    work.count, &g.share, &g.open);
    r::encode_glass_keep(g.glass, pipelines, rec, encoder, f);
  }
  r::encode_glass_soften(g.glass, pipelines, rec, encoder);
}

}  // namespace ge::brush::app
