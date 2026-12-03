// LAB `gpu-bsp`: THE BSP RENDERER (genres/brush/app/bsp_draw.hpp) LOOKED AT: a classic map drawn
// three ways from the same eye: CLASSIC (its textures, lightmaps, warped liquids and its own sky),
// V2 WITH LIGHTMAPS (our sky and clouds through the sky faces, our water, lava and slime in the
// liquids), and V2 WITH REAL-TIME LIGHTS (the light entities as point lights with their flicker
// and cube shadows, the lava's glow, the sun and the sky's light through the sky faces). Each map
// also from above, its liquids, lights and the start marked, to choose views by.
//
// With `--pak=<file>` and `--maps=<a>,<b>` the maps are read out of a pack (the palette its
// gfx/palette.lmp); without, the brush plugin's sample fixture is drawn, so CI needs no game data.
// `--view=<map>:x,y,z,heading,pitch` (engine metres, degrees) adds a view; several by `;`.
//
// ge:summary Lab: a classic map drawn classic, v2 with lightmaps and v2 with real-time lights
// ge:keywords lab bsp brush renderer classic v2 sky liquids lava slime water point-light shadow
// ge:keywords before-after overview gpu-bsp
// ge:skill brush render labs
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/bsp_liquids.hpp"
#include "brush/app/bsp_sky.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/labs/gpu_bsp_views.hpp"
#include "brush/rebake.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/flame.hpp"
#include "render/frame.hpp"
#include "render/liquid.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/sky_style.hpp"
#include "render/water.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace ba = ge::brush::app;
namespace ls = ge::lab::liquid_scene;
using ge::brush::labs::parse_view;
using ge::brush::labs::split;
using ge::brush::labs::View;
using gl::Det;
constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180;

struct MapState {
  ba::Scene scene;
  ba::BspDraw bsp;
  gr::Water water;
  gr::Liquids liquids;
  ba::LiquidWorld world;
  ba::LiquidRows rows;
  gr::Flames flames;  // the fires' gas (bsp_flames.hpp), in v2
  std::vector<gr::Flame> fires;
  ba::SkyPick sky;  // the map's sky: picked by its sky texture, or --sky's type over that
  gr::FarLand far;  // the land round it (render/far_land.hpp), by --farland
};

struct Frame {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  ::ge::render::FrameGroup frame;  // group 0, and its parts for the passes that read few
  wgpu::BindGroup post_group;
  gr::Sky sky;
  gr::CloudPass clouds;
  gr::Bloom bloom;
  gr::Post post;
  gr::FrameRecorder rec;
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
};

// The sky of the views: the map's picked sky (its type, its hour, its moon, its wind and its
// layers at time `t`; bsp_sky.hpp's dress_sky), with --sun and --clouds over it when they are
// given (at night --clouds is the deck's cover, the scud's three quarters of it).
void dress(gr::FrameView& v, const ba::SkyPick& sky, const std::vector<double>& sun, double cover,
           double top_y, double t) {
  ba::SkyPick p = sky;
  if (sun.size() > 0) p.sun_elevation = sun[0];
  if (sun.size() > 1) p.sun_azimuth = sun[1];
  if (cover >= 0) {
    p.cover = cover;
    ba::set_cover(p, cover);
  }
  ba::dress_sky(v, p, top_y, t);
  v.altitude_m = 100;  // a level near the sea: the dust's colour reads its altitude
  v.fov_y = 1.25;
  v.near_m = 0.05;
  v.clouds.quarter = false;
  v.clouds.spread = false;
}

gl::Picture draw(ge::gpu::Device& d, Frame& f, MapState& m, const gr::FrameView& v,
                 const ba::Options& o, double far_warm) {
  f.rec.begin_frame(d);
  gr::fill_uniforms(f.staged, v, f.w, f.h);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::prepare_sky(f.sky, v);
  ba::Options lit = o;  // the sky's light and tint the map's
  lit.sky_light = m.sky.sky_light;
  lit.sky_seen = m.sky.sky_seen;
  for (int k = 0; k < 3; ++k) lit.sky_tint[k] = m.sky.tint[k];
  ba::prepare_bsp(d, m.bsp, v, lit);
  const bool v2 = o.mode == ba::Mode::v2;
  gr::prepare_far_land(d, m.far, v, far_warm, v2 && !o.pack_sky);
  for (auto& b : m.water.bodies) b.hidden = !v2;
  for (auto& b : m.liquids.bodies) b.hidden = !v2;
  ba::light_rooms(m.water, m.liquids, m.world, m.rows, o.minlight, o.brightness);
  gr::prepare_water(d, m.water, v);
  gr::prepare_liquid(d, m.liquids, v);
  m.fires.clear();
  if (v2) ba::bsp_fires(m.scene, v.time_s, o.brightness, m.fires);
  gr::prepare_flames(d, m.flames, m.fires, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(f.sky, f.pipelines, f.rec, e);
  ba::encode_bsp(m.bsp, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_far_land(m.far, f.pipelines, f.rec, e, f.targets, f.frame, false);
  gr::encode_sky(f.sky, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, v, f.staged);
  ba::encode_bsp_veil(m.bsp, f.pipelines, f.rec, e, f.targets);
  gr::encode_flames(m.flames, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_water(m.water, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_liquid(m.liquids, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_bloom(f.bloom, f.pipelines, f.rec, e, 0);
  gr::encode_post(f.post, f.pipelines, f.rec, e, f.frame, f.post_group, f.out.view);
  f.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, f.out);
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

// A filled triangle on the raster (the overview's).
void fill_tri(gl::Picture& p, const double a[2], const double b[2], const double c[2],
              gl::Rgba col) {
  const int x0 = std::max(0, int(std::floor(std::min({a[0], b[0], c[0]}))));
  const int x1 = std::min(p.width - 1, int(std::ceil(std::max({a[0], b[0], c[0]}))));
  const int y0 = std::max(0, int(std::floor(std::min({a[1], b[1], c[1]}))));
  const int y1 = std::min(p.height - 1, int(std::ceil(std::max({a[1], b[1], c[1]}))));
  const double area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
  if (std::fabs(area) < 1e-9) return;
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      const double px = x + 0.5, py = y + 0.5;
      const double w0 = ((b[0] - px) * (c[1] - py) - (b[1] - py) * (c[0] - px)) / area;
      const double w1 = ((c[0] - px) * (a[1] - py) - (c[1] - py) * (a[0] - px)) / area;
      const double w2 = 1 - w0 - w1;
      if (w0 >= 0 && w1 >= 0 && w2 >= 0) gl::set_pixel(p, x, y, col);
    }
  }
}

// The map from above: the floors shaded by height (the highest drawn last), the liquids in their
// colours, the sky faces blue, each light a dot, the start a ring; a grid every 10 m, labelled.
gl::Picture overview(const ba::Scene& s, int size) {
  const double span = std::max(s.maxs[0] - s.mins[0], s.maxs[2] - s.mins[2]) + 4;
  const double k = (size - 40) / span;
  const auto to = [&](double x, double z, double out[2]) {
    out[0] = 20 + (x - s.mins[0] + 2) * k;
    out[1] = size - 20 - (z - s.mins[2] + 2) * k;
  };
  gl::Picture p = gl::create_picture(size, size, {18, 20, 26});
  std::vector<size_t> tris;
  for (size_t i = 0; i + 2 < s.indices.size(); i += 3) tris.push_back(i);
  const auto height = [&](size_t i) {
    return s.vertices[s.indices[i]].pos[1] + s.vertices[s.indices[i + 1]].pos[1] +
           s.vertices[s.indices[i + 2]].pos[1];
  };
  // Floors by height, the liquids over them.
  const auto wet = [&](size_t i) {
    const uint32_t kind = s.vertices[s.indices[i]].kind;
    return kind == ba::kWater || kind == ba::kSlime || kind == ba::kLava;
  };
  std::sort(tris.begin(), tris.end(),
            [&](size_t a, size_t b) { return wet(a) != wet(b) ? wet(b) : height(a) < height(b); });
  const double ylo = s.mins[1], yhi = std::max(s.maxs[1], s.mins[1] + 1);
  for (size_t i : tris) {
    const ba::DrawVertex& a = s.vertices[s.indices[i]];
    const ba::DrawVertex& b = s.vertices[s.indices[i + 1]];
    const ba::DrawVertex& c = s.vertices[s.indices[i + 2]];
    const float ny = std::fabs(a.nrm[1]);
    if (a.kind == ba::kHidden || a.kind == ba::kSky || ny < 0.5f) continue;
    double pa[2], pb[2], pc[2];
    to(a.pos[0], a.pos[2], pa);
    to(b.pos[0], b.pos[2], pb);
    to(c.pos[0], c.pos[2], pc);
    gl::Rgba col{0, 0, 0};
    const double t = std::clamp((a.pos[1] - ylo) / (yhi - ylo), 0.0, 1.0);
    if (a.kind == ba::kWater)
      col = {60, 120, 210};
    else if (a.kind == ba::kSlime)
      col = {90, 200, 60};
    else if (a.kind == ba::kLava)
      col = {240, 90, 20};
    else if (a.kind == ba::kSky)
      col = {150, 200, 255};
    else if (a.kind == ba::kWarp || a.kind == ba::kWarpGlass || a.kind == ba::kWarpGlassThin)
      col = {200, 80, 220};
    else if (a.kind == ba::kTele)
      col = {235, 235, 245};
    else
      col = {uint8_t(60 + 150 * t), uint8_t(60 + 150 * t), uint8_t(64 + 150 * t)};
    fill_tri(p, pa, pb, pc, col);
  }
  for (int gx = int(std::ceil(s.mins[0] / 10)); gx * 10.0 <= s.maxs[0]; ++gx) {
    const double x = gx * 10.0;
    double q[2];
    to(x, s.mins[2], q);
    gl::draw_text(p, q[0], size - 12, ls::fixed(x, 0), {150, 150, 160});
  }
  for (int gz = int(std::ceil(s.mins[2] / 10)); gz * 10.0 <= s.maxs[2]; ++gz) {
    const double z = gz * 10.0;
    double q[2];
    to(s.mins[0], z, q);
    gl::draw_text(p, 2, q[1] - 3, ls::fixed(z, 0), {150, 150, 160});
  }
  // The sky's ceilings, outlined.
  for (size_t i = 0; i + 2 < s.indices.size(); i += 3) {
    const ba::DrawVertex* v[3] = {&s.vertices[s.indices[i]], &s.vertices[s.indices[i + 1]],
                                  &s.vertices[s.indices[i + 2]]};
    if (v[0]->kind != ba::kSky || v[0]->nrm[1] > -0.5f) continue;
    for (int e = 0; e < 3; ++e) {
      double a[2], b[2];
      to(v[e]->pos[0], v[e]->pos[2], a);
      to(v[(e + 1) % 3]->pos[0], v[(e + 1) % 3]->pos[2], b);
      gl::draw_line(p, a[0], a[1], b[0], b[1], {120, 190, 255});
    }
  }
  for (const ba::PointLight& l : s.lights) {
    double q[2];
    to(l.pos[0], l.pos[2], q);
    gl::fill_disc(p, q[0], q[1], 2, l.flame ? gl::Rgba{255, 170, 60} : gl::Rgba{255, 240, 180});
  }
  double q[2];
  to(s.start[0], s.start[2], q);
  gl::draw_ring(p, q[0], q[1], 6, {255, 60, 60});
  gl::draw_line(p, q[0], q[1], q[0] + 14 * ge::core::libm::sin(s.start_heading),
                q[1] - 14 * ge::core::libm::cos(s.start_heading), {255, 60, 60});
  return p;
}

// Whether the eye at `e` (engine metres) is in the map's open air (not in a wall, nor outside).
bool open_at(const ge::brush::Map& m, const double e[3]) {
  const float f[3] = {float(e[0] / ge::brush::kUnitM), float(e[2] / ge::brush::kUnitM),
                      float(e[1] / ge::brush::kUnitM)};
  const ge::brush::Leaf& l = m.leaves[ge::brush::leaf_at(m, f)];
  return !l.solid && l.contents != -6 && l.contents != -2;
}

// How far the eye can see along a heading at its own height before a wall, m (up to 40).
double open_run(const ge::brush::Map& m, const double e[3], double heading) {
  int i = 0;
  for (; i * 0.4 < 40; ++i) {
    const double d = i * 0.4;
    const double p[3] = {e[0] + d * ge::core::libm::sin(heading), e[1],
                         e[2] + d * ge::core::libm::cos(heading)};
    if (!open_at(m, p)) break;
  }
  return i * 0.4;
}

double widest(const ge::brush::Map& m, const double e[3]) {
  double best = 0, run = -1;
  for (int i = 0; i < 16; ++i) {
    const double hd = i * kPi / 8;
    const double r = open_run(m, e, hd);
    if (r > run) run = r, best = hd;
  }
  return best;
}

// Back the eye off along the way it looks, up to `most` m, staying in the open.
void back_off(const ge::brush::Map& m, double e[3], double heading, double most) {
  for (int step = 1; step * 0.4 <= most; ++step) {
    const double p[3] = {e[0] - 0.4 * ge::core::libm::sin(heading), e[1],
                         e[2] - 0.4 * ge::core::libm::cos(heading)};
    if (!open_at(m, p)) return;
    for (int k = 0; k < 3; ++k) e[k] = p[k];
  }
}

// The views a map gets by itself: from the start; over the largest pool of each liquid, from
// above its largest surface along the longest open way; before its largest teleporter; and up at
// its largest sky.
std::vector<View> auto_views(const ba::Scene& s, size_t map, const std::string& name) {
  std::vector<View> out;
  View start;
  start.id = name + "-start";
  start.title = name + ": the start";
  start.caption = "From where the player starts, looking the way they face.";
  start.map = map;
  for (int k = 0; k < 3; ++k) start.eye[k] = s.start[k];
  start.heading = s.start_heading;
  out.push_back(start);
  bool seen[ba::kKinds] = {};
  for (const ba::LiquidPatch& p : s.liquids) {
    if (seen[p.kind]) continue;
    View v;
    // An eye over the pool with nothing between it and the surface: its largest surface's middle,
    // else a point of a grid over its box; the lowest such eye from 1.4 m up.
    bool ok = false;
    std::vector<std::pair<double, double>> at = {{p.centre[0], p.centre[1]}};
    for (int i = 0; i < 5; ++i)
      for (int j = 0; j < 5; ++j)
        at.push_back({p.box[0] + (i + 0.5) / 5 * (p.box[2] - p.box[0]),
                      p.box[1] + (j + 0.5) / 5 * (p.box[3] - p.box[1])});
    for (const auto& [x, z] : at) {
      for (double up = 1.4; up < 5 && !ok; up += 0.4) {
        bool clear = true;
        for (double y = p.level + 0.1; y <= p.level + up + 0.3 && clear; y += 0.2) {
          const double q[3] = {x, y, z};
          clear = open_at(s.map, q);
        }
        if (clear) {
          v.eye[0] = x;
          v.eye[1] = p.level + up;
          v.eye[2] = z;
          ok = true;
        }
      }
      if (ok) break;
    }
    if (!ok) continue;
    seen[p.kind] = true;
    const char* what = p.kind == ba::kLava ? "lava" : p.kind == ba::kSlime ? "slime" : "water";
    v.id = name + "-" + what;
    v.title = name + ": the " + what;
    v.caption = std::string("Over the largest pool of ") + what + ", along its longest open way.";
    v.map = map;
    v.heading = widest(s.map, v.eye);
    back_off(s.map, v.eye, v.heading, 4);
    v.pitch = -0.32;
    out.push_back(v);
  }
  // A teleporter's panel, from in front of it: of the larger panels (both sides of each), the one
  // with the most open room in front of it and nothing between.
  double room = 0;
  View tele;
  for (const ba::Portal& p : s.portals) {
    if (p.area < 0.5 * s.portals[0].area) break;
    View v;
    for (int k = 0; k < 3; ++k) v.eye[k] = p.centre[k] + 0.3 * p.normal[k];
    if (p.height > 1.6) v.eye[1] = p.centre[1] - 0.5 * p.height + 1.6;
    v.heading = ge::core::libm::atan2(-p.normal[0], -p.normal[2]);
    if (!open_at(s.map, v.eye)) continue;
    back_off(s.map, v.eye, v.heading, std::clamp(1.4 * std::max(p.width, p.height), 2.5, 7.0));
    bool clear = true;
    for (double f = 0; f <= 1.0 && clear; f += 0.05) {
      const double q[3] = {v.eye[0] + f * (p.centre[0] + 0.1 * p.normal[0] - v.eye[0]),
                           v.eye[1] + f * (p.centre[1] - v.eye[1]),
                           v.eye[2] + f * (p.centre[2] + 0.1 * p.normal[2] - v.eye[2])};
      clear = open_at(s.map, q);
    }
    const double d =
        (v.eye[0] - p.centre[0]) * p.normal[0] + (v.eye[2] - p.centre[2]) * p.normal[2];
    if (!clear || d <= room) continue;
    room = d;
    tele = v;
  }
  if (room > 0) {
    tele.id = name + "-teleport";
    tele.title = name + ": the teleporter";
    tele.caption = "In front of a teleporter's panel, the one with the most room before it.";
    tele.map = map;
    tele.pitch = 0;
    out.push_back(tele);
  }
  // The largest sky ceiling.
  double best = 0, c[3] = {0, 0, 0};
  for (size_t i = 0; i + 2 < s.indices.size(); i += 3) {
    const ba::DrawVertex& a = s.vertices[s.indices[i]];
    const ba::DrawVertex& b = s.vertices[s.indices[i + 1]];
    const ba::DrawVertex& cc = s.vertices[s.indices[i + 2]];
    if (a.kind != ba::kSky || a.nrm[1] > -0.5f) continue;
    const double ux = b.pos[0] - a.pos[0], uz = b.pos[2] - a.pos[2];
    const double vx = cc.pos[0] - a.pos[0], vz = cc.pos[2] - a.pos[2];
    const double area = 0.5 * std::fabs(ux * vz - uz * vx);
    if (area > best) {
      best = area;
      for (int k = 0; k < 3; ++k) c[k] = (a.pos[k] + b.pos[k] + cc.pos[k]) / 3;
    }
  }
  // From high up: just under the largest sky ceiling, looking a little down along the widest way,
  // over the walls into the far land (render/far_land.hpp) where the sky faces show it.
  if (best > 0) {
    View v;
    v.eye[0] = c[0];
    v.eye[1] = c[1] - 0.6;
    v.eye[2] = c[2];
    if (open_at(s.map, v.eye)) {
      v.heading = widest(s.map, v.eye);
      v.pitch = -0.1;
      v.id = name + "-high";
      v.title = name + ": from high up";
      v.caption =
          "Just under the largest sky ceiling, looking out over the walls: the far land "
          "through the sky faces.";
      v.map = map;
      out.push_back(v);
    }
  }
  if (best > 0) {
    View v;
    v.eye[0] = c[0];
    v.eye[2] = c[2];
    bool ok = false;
    for (double down = 4; down < 30 && !ok; down += 0.5) {
      v.eye[1] = c[1] - down;
      const double below[3] = {v.eye[0], v.eye[1] - 1.5, v.eye[2]};
      ok = open_at(s.map, v.eye) && open_at(s.map, below);
    }
    if (ok) {
      v.heading = widest(s.map, v.eye);
      back_off(s.map, v.eye, v.heading, 8);
      const double run = ge::core::hypot(c[0] - v.eye[0], c[2] - v.eye[2]);
      v.pitch = ge::core::libm::atan2(c[1] - v.eye[1], std::max(run, 1.0)) * 0.8;
      v.id = name + "-sky";
      v.title = name + ": the sky";
      v.caption = "Up at the largest of the map's sky ceilings.";
      v.map = map;
      out.push_back(v);
    }
  }
  return out;
}

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  const std::vector<double> sun =
      lab.arg("sun").empty() ? std::vector<double>{} : lab.arg_nums("sun");
  const double cover = lab.arg("clouds").empty() ? -1 : lab.arg_num("clouds");
  const double t = lab.arg_num("time");
  const std::vector<double> at_times =
      lab.arg("at").empty() ? std::vector<double>{} : lab.arg_nums("at");

  // ── The maps ──
  ba::Pack pack;
  std::vector<uint8_t> palette;
  std::vector<std::string> paths, names;
  if (!lab.arg("pak").empty()) {
    std::string err;
    if (!ba::read_pack(lab.arg("pak"), &pack, &err)) {
      lab.fail(err,
               "Pass --pak=<a pack file> holding maps/*.bsp and gfx/palette.lmp. Skill: brush.");
      return;
    }
    const auto pal = ba::pack_file(pack, "gfx/palette.lmp");
    palette.assign(pal.begin(), pal.end());
    for (const std::string& m : split(lab.arg("maps"), ',')) {
      paths.push_back("maps/" + m + ".bsp");
      names.push_back(m);
    }
  } else {
    std::vector<uint8_t> bytes;
    std::string err;
    ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes, &err);
    pack.bytes = bytes;
    pack.files.push_back({"maps/fixture.bsp", 0, uint32_t(bytes.size())});
    paths.push_back("maps/fixture.bsp");
    names.push_back("fixture");
  }
  if (palette.size() < 768) {
    palette.resize(768);
    for (int i = 0; i < 256; ++i)
      for (int k = 0; k < 3; ++k) palette[size_t(i) * 3 + size_t(k)] = uint8_t(i);
  }
  std::vector<std::unique_ptr<MapState>> maps;
  for (size_t i = 0; i < paths.size(); ++i) {
    auto m = std::make_unique<MapState>();
    std::string err;
    if (!ba::load_scene(pack, paths[i], palette, &m->scene, &err)) {
      lab.fail(paths[i] + ": " + err, "Check the map's name in the pack (--maps). Skill: brush.");
      return;
    }
    const ba::Scene& s = m->scene;
    gl::LabTable table{names[i] + ": what the map holds", {"what", "count"}, {}};
    const char* kinds[] = {"solid", "sky",        "water",        "slime",
                           "lava",  "hidden",     "warped",       "teleport",
                           "glass", "thin-glass", "warped-glass", "thin-warped-glass"};
    static_assert(std::size(kinds) == ba::kKinds, "a name for every draw kind");
    for (int k = 0; k < ba::kKinds; ++k) {
      // A map with no windows (every map but the 38 family's) says nothing of them.
      if (k >= int(ba::kGlass) && s.counts[k] == 0) continue;
      table.rows.push_back({std::string(kinds[k]) + " triangles", std::to_string(s.counts[k])});
      lab.metric(names[i] + ".tris." + kinds[k], s.counts[k], "count");
    }
    table.rows.push_back({"liquid bodies", std::to_string(s.liquids.size())});
    table.rows.push_back({"lights", std::to_string(s.lights.size())});
    lab.metric(names[i] + ".bodies", double(s.liquids.size()), "count");
    lab.metric(names[i] + ".lights", double(s.lights.size()), "count");
    lab.table(table);
    gl::LabTable bodies{
        names[i] + ": the liquids' bodies", {"kind", "level m", "box m", "area m^2"}, {}};
    for (const ba::LiquidPatch& p : s.liquids) {
      bodies.rows.push_back({p.kind == ba::kLava    ? "lava"
                             : p.kind == ba::kSlime ? "slime"
                                                    : "water",
                             ls::fixed(p.level, 2),
                             ls::fixed(p.box[0], 1) + "," + ls::fixed(p.box[1], 1) + " .. " +
                                 ls::fixed(p.box[2], 1) + "," + ls::fixed(p.box[3], 1),
                             ls::fixed(p.area, 1)});
    }
    lab.table(bodies);
    lab.shot(
        {names[i] + "-above",
         names[i] + " from above",
         "The floors shaded by height, water blue, slime green, lava orange, the sky's "
         "ceilings outlined in blue, lights dots (flames orange), the start a red ring. Metres on "
         "the edges.",
         "Where the liquids and the open sky are, to pick views by.",
         {{"map", names[i]}}},
        overview(s, 900), Det::deterministic);
    maps.push_back(std::move(m));
  }

  std::vector<View> views;
  for (size_t i = 0; i < maps.size(); ++i) {
    for (View& v : auto_views(maps[i]->scene, i, names[i])) views.push_back(v);
  }
  for (const std::string& spec : split(lab.arg("view"), ';')) {
    View v;
    if (parse_view(spec, names, &v))
      views.push_back(v);
    else
      lab.fail("--view=" + spec +
                   " is not <map>:x,y,z,heading,pitch or <map>:x,y,z,sun|moon[,lens] with the map "
                   "in --maps",
               "next: write it as e.g. --view=start:20,-1,30,180,-15 and name its map in --maps.");
  }
  std::vector<std::string> ids;
  ids.reserve(views.size());
  for (const View& v : views) ids.push_back(v.id);

  auto device = ge::gpu::create_device({.label = "gpu-bsp", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    lab.note("No GPU adapter on this machine: no pictures.");
    for (const std::string& id : ids) {
      ls::placeholders(lab, {id.c_str()});
    }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  Frame f;
  f.w = w;
  f.h = h;
  f.targets = gr::create_targets(d, "gpu-bsp", w, h);
  f.uniforms =
      gr::make_buffer(d, "gpu-bsp.uniforms", sizeof(gr::FrameUniforms), wgpu::BufferUsage::Uniform);
  f.layout = gr::frame_layout(d);
  gr::create_sky(d, f.pipelines, f.sky, f.uniforms, f.layout);
  gr::create_clouds(d, f.pipelines, f.clouds, f.layout);
  gr::BloomSettings bs;
  bs.strength = 0.05;
  gr::create_bloom_pipelines(d, f.pipelines, f.bloom, bs);
  gr::PostSettings ps;
  ps.bloom = 0.05;
  gr::create_post(d, f.pipelines, f.post, f.layout, wgpu::TextureFormat::RGBA8Unorm, ps);
  ba::LiquidRows rows;
  ba::LiquidRows::Grime& g = rows.slime_grime;
  const auto knob = [&](const char* name, double* v) {
    if (!lab.arg(name).empty()) *v = lab.arg_num(name);
  };
  knob("murk", &g.murk);
  knob("scum", &g.scum);
  knob("grime", &g.grime);
  knob("debris", &g.debris);
  knob("film", &g.film);
  knob("bubbles", &g.bubbles);
  knob("glow", &g.glow);
  knob("lava-plate", &rows.lava_plate);
  knob("lava-crack", &rows.lava_crack);
  knob("lava-cover", &rows.lava_cover);
  knob("lava-ropes", &rows.lava_ropes);
  knob("lava-patch", &rows.lava_patch);
  knob("lava-rough", &rows.lava_rough);
  // Each map's sky picked by its sky texture; --sky: one type for every map, or <map>:<type>
  // pairs, over the pick (its hour and light kept).
  for (size_t i = 0; i < maps.size(); ++i)
    maps[i]->sky = ba::pick_sky(maps[i]->scene.sky_colours, names[i]);
  for (const std::string& item : split(lab.arg("sky"), ',')) {
    const size_t colon = item.find(':');
    const std::string type = colon == std::string::npos ? item : item.substr(colon + 1);
    for (size_t i = 0; i < maps.size(); ++i) {
      if (colon != std::string::npos && names[i] != item.substr(0, colon)) continue;
      if (!ba::with_type(maps[i]->sky, type))
        lab.fail("--sky names no sky type: " + type,
                 "next: pick one of earth, dust, alien, hell, void, nebula, violet, ice, ash, "
                 "toxic (engine/render/sky_style.hpp).");
    }
  }
  // The classic night over each map's pick: auto where its sky texture is dark (the game's own
  // hour, bsp_sky.hpp's dark_sky), 1 every map, 0 none (the picked hour by day).
  if (lab.arg("night") != "0") {
    for (size_t i = 0; i < maps.size(); ++i)
      if (lab.arg("night") != "auto" || ba::dark_sky(maps[i]->sky))
        ba::night_over(maps[i]->sky, names[i]);
  }
  if (!lab.arg("adapt").empty()) {
    for (auto& m : maps) m->sky.adapt_cd = lab.arg_num("adapt");
  }
  if (!lab.arg("seen").empty()) {
    for (auto& m : maps) m->sky.sky_seen = lab.arg_num("seen");
  }
  if (!lab.arg("skylight").empty()) {
    for (auto& m : maps) m->sky.sky_light = lab.arg_num("skylight");
  }
  if (!lab.arg("cell").empty()) {
    for (auto& m : maps)
      for (ba::SkyLayer& l : m->sky.layers) l.cell = lab.arg_num("cell");
  }
  if (!lab.arg("tint").empty()) {
    const std::vector<double> tint = lab.arg_nums("tint");
    for (auto& m : maps)
      for (size_t k = 0; k < 3; ++k) m->sky.tint[k] = tint.size() > k ? tint[k] : 1;
  }
  for (size_t i = 0; i < maps.size(); ++i) lab.note(names[i] + "'s sky: " + maps[i]->sky.why);
  // The rebake (rebake.hpp): each map's light worked out again from its lights, a sun through its
  // sky faces and the open sky, before the renderer uploads it.
  const double far_warm = lab.arg_num("farland-warm");
  const bool rebaked = lab.arg_num("rebake") > 0;
  for (size_t i = 0; rebaked && i < maps.size(); ++i) {
    ba::Scene& s = maps[i]->scene;
    ge::brush::RebakeInput in;
    in.albedo = ba::texture_means(s);
    in.lights = ba::bake_lights(s, lab.arg_num("strength") > 0 ? lab.arg_num("strength") : 1);
    const std::vector<double> sd = lab.arg_nums("rebake-sun");  // azimuth, elevation, strength
    const double az = (sd.size() > 0 ? sd[0] : 135) * kDeg,
                 el = (sd.size() > 1 ? sd[1] : 50) * kDeg;
    ge::bake::Light sunl;
    sunl.kind = ge::bake::LightKind::sun;
    sunl.radius = 0.02;
    const double ce = ge::core::libm::cos(el);
    sunl.dir[0] = -ce * ge::core::libm::sin(az);
    sunl.dir[1] = -ge::core::libm::sin(el);
    sunl.dir[2] = -ce * ge::core::libm::cos(az);
    const double ss = sd.size() > 2 ? sd[2] : 1.0;
    sunl.colour[0] = ss;
    sunl.colour[1] = ss * 0.95;
    sunl.colour[2] = ss * 0.85;
    in.lights.push_back(sunl);
    const double sky = lab.arg_num("rebake-sky");
    in.sky[0] = float(sky * 0.8);
    in.sky[1] = float(sky * 0.9);
    in.sky[2] = float(sky);
    ge::brush::RebakeOptions ro;
    ro.luxel_m = lab.arg_num("rebake");
    ro.bake.samples = int(lab.arg_num("rebake-samples"));
    ro.bake.bounces = int(lab.arg_num("rebake-bounces"));
    ro.bake.light_samples = 4;
    ge::brush::Rebaked out;
    std::string err;
    const auto t0 = std::chrono::steady_clock::now();
    if (!ge::brush::rebake_map(s.map, in, ro, &out, &err)) {
      lab.fail(names[i] + ": " + err, "Pass a coarser --rebake luxel. Skill: brush.");
      return;
    }
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    lab.metric(names[i] + ".rebake.luxels", double(out.stats.luxels), "count");
    lab.metric(names[i] + ".rebake.filled", double(out.stats.filled), "count");
    lab.metric(names[i] + ".rebake.rays", double(out.stats.rays), "count");
    lab.metric(names[i] + ".rebake.atlas", double(out.width) * out.height, "luxels");
    lab.metric(names[i] + ".rebake.ms", ms, "ms", Det::measured);
    lab.metric(names[i] + ".rebake.bytes", double(ge::brush::write_rebaked(out).size()), "bytes");
    ba::attach_rebake(s, std::move(out));
  }
  // The load's pipelines timed from here to `finish`: each is compiled as it is added, on the
  // device's own threads, so this is the wall time a map's load waits on its shaders.
  // --looks: the sets of the world's pipelines the load makes. The lab's three ways are drawn
  // through the modern look's and the GL look's, so those two by default; `all` is a load that
  // makes the software look's too, and one set alone a game's load in that look.
  uint32_t looks = 0;
  for (const std::string& word : split(lab.arg("looks"), '+')) {
    if (word == "all")
      looks |= ba::kLooksAll;
    else if (word == "modern")
      looks |= ba::kLooksModern;
    else if (word == "gl")
      looks |= ba::kLooksGl;
    else if (word == "soft")
      looks |= ba::kLooksSoft;
    else
      lab.fail("--looks names no set of the world's pipelines: " + word,
               "next: all, or modern, gl and soft joined by + (brush/app/bsp_draw.hpp).");
  }
  const auto pipelines_t0 = std::chrono::steady_clock::now();
  for (auto& m : maps) {
    m->rows = rows;
    ba::create_bsp(d, f.pipelines, m->bsp, m->scene, f.layout, looks);
    gr::create_water(d, f.pipelines, m->water, f.layout);
    gr::create_liquid(d, f.pipelines, m->liquids, f.layout);
    gr::create_flames(d, f.pipelines, m->flames, f.layout);
    m->world = ba::liquid_world(m->scene, rows);
    ba::add_bsp_liquids(d, m->water, m->liquids, m->world, rows);
  }
  // Each map's far land: --farland's kind (auto: dealt to suit its sky), built and uploaded.
  for (size_t i = 0; i < maps.size(); ++i) {
    MapState& m = *maps[i];
    gr::create_far_land(d, f.pipelines, m.far, f.layout);
    bool known = true;
    const gr::FarLandKind* k = ba::far_land_for(m.sky, names[i], lab.arg("farland"), &known);
    if (!known)
      lab.fail("--farland names no far land: " + lab.arg("farland"),
               "next: auto, off or a kind of engine/render/far_land_kinds.cpp (alps, xeno ...).");
    if (k == nullptr) continue;
    const gr::FarSite site = ba::far_site_of(m.scene, names[i]);
    gr::set_far_land(d, m.far, *k, site, gr::build_far_land(*k, site));
    lab.note(names[i] + "'s far land: " + k->name + " (" + k->what + ")");
  }
  if (!f.pipelines.finish(d)) {
    lab.fail("the BSP renderer's pipelines did not build",
             "Read the gpu: lines above (genres/brush/app/*.wgsl). Skill: render.");
    return;
  }
  lab.metric(
      "load.pipelines.ms",
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - pipelines_t0)
          .count(),
      "ms", Det::measured);
  lab.metric("load.pipelines", double(d.pipelines_created), "pipelines", Det::measured);
  ge::gpu::end_load(d);
  if ((looks & (ba::kLooksModern | ba::kLooksGl)) != (ba::kLooksModern | ba::kLooksGl)) {
    lab.note(
        "--looks leaves out a set the views are drawn through: the load is timed, no view "
        "is drawn");
    return;
  }
  f.frame = gr::frame_group(d, f.layout, f.uniforms, f.sky);
  gr::bind_cloud_targets(d, f.clouds, f.targets);
  const wgpu::TextureView inputs[2] = {f.targets.hdr_view, f.targets.hdr_view};
  gr::create_bloom_targets(d, f.bloom, w, h, inputs);
  f.post_group = gr::post_group(d, f.post, f.targets.hdr_view, f.bloom.view);
  f.rec.init(d, "gpu-bsp.timer", 24);
  f.out = ge::gpu::create_target(d, "gpu-bsp.final", w, h);
  for (auto& m : maps) {
    ba::create_bsp_targets(d, m->bsp, f.targets);
    gr::create_water_targets(d, m->water, f.targets);
    gr::create_liquid_targets(d, m->liquids, f.targets);
    gr::bind_flame_targets(d, m->flames, f.targets);
  }

  // ── The views, three ways each, side by side ──
  struct Way {
    const char* label;
    ba::Options o;
  };
  std::vector<Way> ways(3);
  ways[0].label = "CLASSIC";
  ways[0].o.mode = ba::Mode::classic;
  ways[1].label = "V2: LIGHTMAPS, OUR SKY AND LIQUIDS";
  ways[1].o.mode = ba::Mode::v2;
  ways[1].o.lighting = ba::Lighting::lightmaps;
  ways[2].label = "V2: REAL-TIME LIGHTS";
  ways[2].o.mode = ba::Mode::v2;
  ways[2].o.strength = lab.arg_num("strength") > 0 ? lab.arg_num("strength") : 1;
  if (!lab.arg("shadowed").empty()) ways[2].o.shadowed = int(lab.arg_num("shadowed"));
  if (!lab.arg("most").empty()) ways[2].o.most = int(lab.arg_num("most"));
  if (lab.arg_num("brightness") > 0) {
    for (Way& way : ways) way.o.brightness = lab.arg_num("brightness");
  }
  if (!lab.arg("minlight").empty()) {
    for (Way& way : ways) way.o.minlight = lab.arg_num("minlight");
  }
  if (!lab.arg("bounce").empty()) {
    for (Way& way : ways) way.o.bounce = lab.arg_num("bounce");
  }
  for (Way& way : ways) {
    way.o.crisp = lab.arg_bool("crisp");
    way.o.portal_lights = lab.arg("portal-lights") != "0";
  }
  // The sky types each view whose id holds --skies-on is drawn under too.
  std::vector<std::string> skies;
  {
    const std::string& list = lab.arg("skies");
    size_t at = 0;
    while (!list.empty() && at <= list.size()) {
      size_t end = list.find(',', at);
      if (end == std::string::npos) end = list.size();
      skies.push_back(list.substr(at, end - at));
      at = end + 1;
    }
  }
  // The ladder: v2 lit in real time with neither the floor nor the bounce, then at each floor.
  std::vector<Way> ladder;
  std::vector<std::string> labels;  // the ladder's labels, alive while the ladder is drawn
  if (!lab.arg("ladder").empty()) {
    Way off = ways[2];
    off.o.minlight = 0;
    off.o.bounce = 0;
    labels.push_back("NO FLOOR, NO BOUNCE");
    ladder.push_back(off);
    const std::string& list = lab.arg("ladder");
    size_t at = 0;
    while (at <= list.size()) {
      size_t end = list.find(',', at);
      if (end == std::string::npos) end = list.size();
      // A rung: "<minlight>" or "<minlight>@<brightness>".
      Way w2 = ways[2];
      const std::string item = list.substr(at, end - at);
      const size_t sep = item.find('@');
      w2.o.minlight = std::strtod(item.substr(0, sep).c_str(), nullptr);
      if (sep != std::string::npos) w2.o.brightness = std::strtod(item.c_str() + sep + 1, nullptr);
      labels.push_back("MINLIGHT " + ls::fixed(w2.o.minlight, 2) + ", BRIGHTNESS " +
                       ls::fixed(w2.o.brightness, 1));
      ladder.push_back(w2);
      at = end + 1;
    }
    for (size_t i = 0; i < ladder.size(); ++i) ladder[i].label = labels[i].c_str();
  }
  for (const View& v : views) {
    if (!lab.arg("only").empty() && v.id.find(lab.arg("only")) == std::string::npos) continue;
    gr::FrameView fv;
    fv.eye[0] = v.eye[0];
    fv.eye[1] = v.eye[1];
    fv.eye[2] = v.eye[2];
    fv.heading = v.heading;
    fv.pitch = v.pitch;
    MapState& m = *maps[v.map];
    dress(fv, m.sky, sun, cover, m.scene.maxs[1], t);
    if (v.aimed) {
      gr::aim_at(fv, v.body);
      if (v.lens > 0) fv.fov_y = v.lens;
    }
    std::vector<gl::Picture> pics;
    pics.reserve(ways.size());
    for (const Way& way : ways) pics.push_back(draw(d, f, m, fv, way.o, far_warm));
    gl::Picture sheet = gl::create_picture(int(w) * 3 + 40, int(h) + 30, {250, 250, 248});
    for (size_t i = 0; i < pics.size(); ++i) {
      const int ox = 10 + int(i) * (int(w) + 10);
      gl::draw_text(sheet, ox, 6, ways[i].label, {24, 26, 32});
      ls::paste(sheet, pics[i], ox, 20);
    }
    lab.shot({v.id,
              v.title,
              v.caption + " Left: the classic look. Middle: v2 under our sky with our liquids, "
                          "lit by the lightmaps. Right: v2 lit in real time.",
              "The sky faces show our sky and clouds; the liquids are ours; the real-time lights "
              "throw shadows and the lava lights the walls.",
              {{"eye", ls::fixed(v.eye[0], 1) + "," + ls::fixed(v.eye[1], 1) + "," +
                           ls::fixed(v.eye[2], 1)},
               {"heading", ls::fixed(fv.heading / kDeg, 0)},
               {"pitch", ls::fixed(fv.pitch / kDeg, 0)}}},
             sheet, Det::measured);
    // The sequence: the same eye at each of --at's times, v2 lit in real time alone.
    for (const double at : at_times) {
      gr::FrameView tv = fv;
      dress(tv, m.sky, sun, cover, m.scene.maxs[1], at);
      if (v.aimed) {
        gr::aim_at(tv, v.body);
        if (v.lens > 0) tv.fov_y = v.lens;
      }
      if (lab.arg_bool("to-moon") && m.sky.night) {
        // Turned to the moon through a longer lens, the scud crossing it.
        tv.heading = m.sky.moon_azimuth * kDeg;
        tv.pitch = m.sky.moon_elevation * kDeg;
        tv.fov_y = 0.6;
      }
      lab.shot({v.id + "+" + ls::fixed(at, 2),
                v.title + " at " + ls::fixed(at, 2) + " s",
                v.caption + " V2 lit in real time, a frame of a sequence.",
                "The layers drift on the wind between frames, the scud fastest.",
                {{"t", ls::fixed(at, 2)}}},
               draw(d, f, m, tv, ways[2].o, far_warm), Det::measured);
    }
    if (rebaked) {
      // The rebake beside the file's lightmaps: flat, then with the textures' relief lit by the
      // light's direction.
      Way r3[3] = {ways[1], ways[1], ways[1]};
      r3[0].label = "V2: THE FILE'S LIGHTMAPS";
      r3[1].label = "V2: REBAKED, FLAT";
      r3[1].o.lighting = ba::Lighting::rebaked;
      r3[1].o.bump = 0;
      r3[2].label = "V2: REBAKED, RELIEF BY DIRECTION";
      r3[2].o.lighting = ba::Lighting::rebaked;
      r3[2].o.bump = lab.arg_num("bump");
      gl::Picture rs = gl::create_picture(int(w) * 3 + 40, int(h) + 30, {250, 250, 248});
      for (int i = 0; i < 3; ++i) {
        const int ox = 10 + i * (int(w) + 10);
        gl::draw_text(rs, ox, 6, r3[i].label, {24, 26, 32});
        ls::paste(rs, draw(d, f, m, fv, r3[i].o, far_warm), ox, 20);
      }
      lab.shot({v.id + "-rebaked",
                v.title + ", REBAKED",
                v.caption + " Left: v2 lit by the file's own lightmaps. Middle: the map's light "
                            "rebaked at finer luxels with coloured bounce. Right: the same rebake "
                            "with each texture's relief lit from the light's direction.",
                "Finer shadow edges and light bounced into corners in the middle; bricks and "
                "panels catching the lamps from their side on the right.",
                {{"rebake", lab.arg("rebake")}, {"bump", lab.arg("bump")}}},
               rs, Det::measured);
    }
    if (!skies.empty() && v.id.find(lab.arg("skies-on")) != std::string::npos) {
      std::vector<gl::Picture> panes;
      panes.reserve(skies.size());
      for (const std::string& name : skies) {
        gr::FrameView sv = fv;
        ba::SkyPick pick = m.sky;
        ba::with_type(pick, name);
        dress(sv, pick, sun, cover, m.scene.maxs[1], t);
        panes.push_back(draw(d, f, m, sv, ways[2].o, far_warm));
      }
      const int n = int(panes.size());
      gl::Picture row = gl::create_picture(int(w) * n + 10 * (n + 1), int(h) + 30, {250, 250, 248});
      for (int i = 0; i < n; ++i) {
        const int ox = 10 + i * (int(w) + 10);
        std::string label = skies[size_t(i)];
        for (char& ch : label) ch = char(std::toupper(static_cast<unsigned char>(ch)));
        gl::draw_text(row, ox, 6, label, {24, 26, 32});
        ls::paste(row, panes[size_t(i)], ox, 20);
      }
      lab.shot({v.id + "-skies",
                v.title + ": the sky types",
                v.caption + " V2 lit in real time under each of the engine's sky types.",
                "Each sky shows through the sky faces and its sun and air light the room.",
                {}},
               row, Det::measured);
    }
    if (!ladder.empty()) {
      std::vector<gl::Picture> rungs;
      rungs.reserve(ladder.size());
      for (const Way& way : ladder) rungs.push_back(draw(d, f, m, fv, way.o, far_warm));
      const int n = int(rungs.size());
      gl::Picture row = gl::create_picture(int(w) * n + 10 * (n + 1), int(h) + 30, {250, 250, 248});
      for (int i = 0; i < n; ++i) {
        const int ox = 10 + i * (int(w) + 10);
        gl::draw_text(row, ox, 6, ladder[size_t(i)].label, {24, 26, 32});
        ls::paste(row, rungs[size_t(i)], ox, 20);
      }
      lab.shot({v.id + "-ladder",
                v.title + ": the floor of light",
                v.caption + " V2 lit in real time: first with neither the floor nor the bounce, "
                            "then at each floor of light, the baked light bouncing at its share.",
                "The dark corners come up while the lit walls and the lamps' pools keep their "
                "light.",
                {}},
               row, Det::measured);
    }
    // The lights a real-time frame drew and shadowed.
    lab.metric(v.id + ".lights", double(m.bsp.frame_lights.size()), "count", Det::measured);
    lab.metric(v.id + ".shadowed", double(m.bsp.shadowed), "count", Det::measured);
    // The faces the last frame's cull drew (bsp_cull.hpp).
    const ba::CullStats cs = ba::read_bsp_cull(d, m.bsp.cull);
    lab.metric(v.id + ".faces", double(cs.chunks), "count", Det::measured);
    lab.metric(v.id + ".faces.drawn", double(cs.early + cs.late), "count", Det::measured);
  }
  ls::checked(lab, int(d.errors.load()), int(d.pipelines_after_load));
}

const gl::LabSpec kSpec{
    "gpu-bsp",
    gl::LabKind::picture,
    "plugin:brush",
    "genres/brush/app/bsp_draw.hpp",
    "brush",
    "Does a classic map drawn by the v2 BSP renderer show our sky through its sky faces, our "
    "water, lava and slime in its liquids, and real-time lights with shadows, beside its classic "
    "look?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"pak", "", "a pack file holding maps/*.bsp and gfx/palette.lmp (none: the sample fixture)"},
     {"maps", "start", "the maps in the pack, comma separated, without maps/ and .bsp"},
     {"view", "",
      "more views: <map>:x,y,z,heading,pitch (m, degrees), or <map>:x,y,z,sun[,lens] and "
      "<map>:x,y,z,moon[,lens] aimed at the body; separated by ;"},
     {"sun", "", "the sun's elevation and azimuth, degrees (none: each map's picked sky's)"},
     {"clouds", "", "the heaps' cover, 0..1, 0 a clear sky (none: each map's picked sky's)"},
     {"night", "auto",
      "the classic night: auto over the maps whose sky texture is dark (the game's own hour), 1 "
      "over every map, 0 over none (the picked sky's hour by day)"},
     {"farland", "auto",
      "the land round each map seen over its walls: auto (dealt to suit its sky), off or a kind"},
     {"farland-warm", "0", "the far land's air warmer than its kind's, C"},
     {"seen", "",
      "the night sky as seen through the sky faces against the rooms (none: the night's)"},
     {"to-moon", "0", "the --at sequence turned to the moon through a longer lens (1: on)"},
     {"adapt", "",
      "the rooms' light the eye stays adapted to at night, cd/m^2 (none: the night's)"},
     {"at", "",
      "times to shoot each view at too, s, comma separated: v2 lit in real time, a sequence"},
     {"time", "20", "the views' time, s (the flicker, the liquids, the clouds)"},
     {"strength", "1", "the point lights' strength against the classic's"},
     {"shadowed", "48", "the lights that cast shadows (those in view first, nearest first)"},
     {"most", "160", "the lights a frame draws at most"},
     {"only", "", "draw only the views whose id holds this"},
     {"brightness", "2.0", "a lightmap's 1 against a white face under the open day"},
     {"minlight", "0.3", "v2's soft floor of light, the lightmaps' units (r_minlight)"},
     {"bounce", "0.35", "the baked light's share added to the real-time lights (r_bounce)"},
     {"murk", "1", "the slime's murk: 0 clearish, 1 murky, 2 opaque"},
     {"scum", "0.35", "the share of the slime a scum covers"},
     {"grime", "0.8", "the slime's grime, 0..1: silt and rot mottled over it"},
     {"debris", "1.5", "bits afloat on the slime a square metre"},
     {"film", "300", "the slime's oily sheen, nm (0 none)"},
     {"bubbles", "1.5", "the slime's bubbles a square metre a second"},
     {"glow", "0.4", "the slime's own green light, a share of the murky slime's"},
     {"lava-plate", "0.25", "the lava's crust plates' size, m"},
     {"lava-crack", "0.02", "a young plate's crack, m (the glow's fall-off from its line)"},
     {"lava-cover", "0.3", "the share of the lava crusted over"},
     {"lava-patch", "0.6", "the lava's open melt patches' size, m"},
     {"lava-ropes", "0", "the ropy folds on the lava's crust, 0 none"},
     {"lava-rough", "0.7", "the lava crust's roughness (0.35 a glassy rind)"},
     {"sky", "",
      "the maps' sky types over their picked skies: one for all, or <map>:<type> pairs, comma "
      "separated (none: each picked by its sky texture)"},
     {"skylight", "",
      "the sky against the rooms for every map (r_skylight; none: each picked sky's)"},
     {"cell", "", "every layer's cells' span, a share of its kind's own (none: each map's dealt)"},
     {"tint", "", "the sky's tint for every map, r,g,b (none: each picked sky's)"},
     {"skies", "", "sky types to draw the sky views under too, comma separated (e.g. hell,toxic)"},
     {"skies-on", "sky", "the views --skies draws: those whose id holds this"},
     {"crisp", "0", "v2's textures crisp, each texel a square (r_texfilter 0)"},
     {"portal-lights", "1", "the teleporters light their rooms (0: not)"},
     {"rebake", "0", "rebake each map's light at this luxel, m (0: no rebake; 0.25 a fine one)"},
     {"rebake-samples", "64", "the rebake's gather rays a luxel a pass"},
     {"rebake-bounces", "2", "the rebake's bounce passes"},
     {"rebake-sun", "135,50,1", "the rebake's sun: azimuth, elevation (degrees), strength"},
     {"rebake-sky", "0.35", "the rebake's open sky through the sky faces, the lightmaps' units"},
     {"bump", "0.012", "the relief from the textures' luminance, m (r_bump)"},
     {"looks", "modern+gl",
      "the sets of the world's pipelines the load makes: all, or modern, gl, soft joined by + "
      "(without modern and gl the load is timed and no view drawn)"},
     {"ladder", "",
      "rungs to draw each view at too, comma separated: <minlight> or <minlight>@<brightness>"}},
    "--width=160",
    run};
GE_LAB(kSpec);

}  // namespace
