// The gpu-bsp lab's map from above and the views a map gets by itself (gpu_bsp_auto.hpp).
//
// ge:summary The gpu-bsp lab's overview picture of a map and the views it picks by itself
// ge:keywords lab bsp overview auto-views open-air widest-way back-off gpu-bsp fill-tri
// ge:keywords moon-view best-moon-view moon-through-sky-faces framed-moon
// ge:skill brush labs
#include "brush/labs/gpu_bsp_auto.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "lab/labs/liquid_scene.hpp"

namespace ge::brush::labs {

namespace {

namespace gl = ge::lab;
namespace ba = ge::brush::app;
namespace ls = ge::lab::liquid_scene;
constexpr double kPi = 3.14159265358979323846;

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

}  // namespace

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

namespace {

// A standing eye over a floor: 46 units over it, as a player's eye is (map units, z up).
constexpr float kEyeOverFloorU = 46;
// How far the moon's rays are marched, map units, and their pace.
constexpr double kMoonReachU = 8192, kMoonPaceU = 8;
// The rings round the moon's way: its disc and a margin (all sky), and the frame round it.
constexpr double kClearRad = 0.05, kFrameRad = 0.35;
constexpr int kClearRays = 8, kFrameRays = 16;
// A moon lower than this sits behind the far land's crags: no view of it is offered (degrees).
constexpr double kMoonLowestDeg = 15;

// The unit way `rad` off the unit `d` at the ring's `turn` (0..1), map units.
void ring_dir(const double d[3], double rad, double turn, double out[3]) {
  // Two ways square to d: across it level, then up along it.
  double a[3] = {-d[1], d[0], 0};
  double al = ge::core::hypot(a[0], a[1]);
  if (al < 1e-9) a[0] = 1, a[1] = 0, al = 1;
  for (double& v : a) v /= al;
  const double b[3] = {d[1] * a[2] - d[2] * a[1], d[2] * a[0] - d[0] * a[2],
                       d[0] * a[1] - d[1] * a[0]};
  const double ca = ge::core::libm::cos(2 * kPi * turn), sa = ge::core::libm::sin(2 * kPi * turn);
  const double cr = ge::core::libm::cos(rad), sr = ge::core::libm::sin(rad);
  double len = 0;
  for (int k = 0; k < 3; ++k) {
    out[k] = cr * d[k] + sr * (ca * a[k] + sa * b[k]);
    len += out[k] * out[k];
  }
  len = std::sqrt(len);
  for (int k = 0; k < 3; ++k) out[k] /= len;
}

// The share of a ring's rays from `eye` that reach the sky.
double sky_share(const ge::brush::Map& m, const double eye[3], const double d[3], double rad,
                 int rays) {
  int sky = 0;
  for (int i = 0; i < rays; ++i) {
    double r[3];
    ring_dir(d, rad, double(i) / rays, r);
    if (ge::brush::march(m, eye, r, kMoonReachU, kMoonPaceU, true) == ge::brush::Cell::sky) ++sky;
  }
  return double(sky) / rays;
}

}  // namespace

bool moon_view(const ba::Scene& s, const ba::SkyPick& sky, size_t map, const std::string& name,
               View* out) {
  if (!sky.night || sky.moon_elevation < kMoonLowestDeg) return false;
  constexpr double kDeg = kPi / 180;
  // The moon's way in map units (x, y level, z up) from its world heading and height.
  const double h = sky.moon_azimuth * kDeg, e = sky.moon_elevation * kDeg;
  const double d[3] = {ge::core::libm::sin(h) * ge::core::libm::cos(e),
                       ge::core::libm::cos(h) * ge::core::libm::cos(e), ge::core::libm::sin(e)};
  const ge::brush::Map& m = s.map;
  const double start[3] = {s.start[0] / ge::brush::kUnitM, s.start[2] / ge::brush::kUnitM,
                           s.start[1] / ge::brush::kUnitM};
  const double span = std::max(s.maxs[0] - s.mins[0], s.maxs[2] - s.mins[2]) / ge::brush::kUnitM;
  bool found = false;
  double best = 0, eye[3] = {0, 0, 0};
  for (const auto& p : ge::brush::open_spots(m, 96, 60000)) {
    if (ge::brush::cell_at(m, p.data()) != ge::brush::Cell::empty) continue;
    // Down to the floor under the spot (at most 96 units: the spot below takes the rest).
    float q[3] = {p[0], p[1], p[2]};
    bool floor = false;
    for (int i = 0; i < 12 && !floor; ++i) {
      q[2] -= 8;
      floor = ge::brush::cell_at(m, q) == ge::brush::Cell::solid;
    }
    if (!floor) continue;
    float at[3] = {q[0], q[1], q[2] + 8 + kEyeOverFloorU};
    if (ge::brush::cell_at(m, at) != ge::brush::Cell::empty) continue;
    const double from[3] = {at[0], at[1], at[2]};
    if (ge::brush::march(m, from, d, kMoonReachU, kMoonPaceU, true) != ge::brush::Cell::sky)
      continue;
    const double clear = sky_share(m, from, d, kClearRad, kClearRays);
    if (clear < 1) continue;
    // Framed: about half of the wider ring in the walls; then near the start.
    const double frame = sky_share(m, from, d, kFrameRad, kFrameRays);
    const double near =
        ge::core::hypot(from[0] - start[0], from[1] - start[1]) / std::max(span, 1.0);
    const double score = 1 - 2 * std::fabs(frame - 0.5) - 0.2 * near;
    if (!found || score > best) {
      found = true;
      best = score;
      for (int k = 0; k < 3; ++k) eye[k] = from[k];
    }
  }
  if (!found) return false;
  View v;
  v.id = name + "-moon";
  v.title = name + ": the moon";
  v.caption =
      "The map's best view of its moon: from the standing eye that sees it through a sky "
      "face with its disc clear and the walls framing it.";
  v.map = map;
  v.eye[0] = eye[0] * ge::brush::kUnitM;
  v.eye[1] = eye[2] * ge::brush::kUnitM;
  v.eye[2] = eye[1] * ge::brush::kUnitM;
  v.heading = h;
  v.pitch = e;
  v.aimed = true;
  v.body = ge::render::SkyBody::moon;
  v.lens = 0.8;
  *out = v;
  return true;
}

}  // namespace ge::brush::labs
