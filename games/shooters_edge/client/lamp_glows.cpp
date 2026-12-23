// Lamp glows: the lamps found once a map, the lines and bodies in their way, the frame's sprites.
//
// ge:summary Defines eye_lamps, lamp_line_clear, glow_body and lamp_glow_sprites
// ge:keywords lamp-glow glow r_lamp_glows eye_lamps lamp_line_clear glow_body lamp_glow_sprites
// ge:skill shooter render
// ge:test tests/shooters_edge_lamp_glows_test.cpp
#include "shooters_edge/client/lamp_glows.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "brush/app/bsp_flames.hpp"
#include "brush/light_sources.hpp"
#include "brush/lights.hpp"
#include "brush/srgb.hpp"
#include "brush/survey.hpp"
#include "core/quat.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace gr = ge::render;

namespace {

// How a lamp glows, tuned by eye on dark halls of real maps.
constexpr gr::GlowLaw kLaw{.steady = 0.08f, .shrink_m = 0.35f, .reach_m = 45};
constexpr float kBrightness = 0.7f;  // of the scene's white
constexpr float kWash = 0.06f;       // a colour washed this far toward the white of a hot middle

constexpr double kGrainUnits = 3;        // a lamp face's samples stand this far apart
constexpr double kJoinUnits = 6;         // lit samples in cells of this that touch are one lamp's
constexpr double kPieceUnits = 80;       // a tube longer than this is a row of glows
constexpr double kPanelOffUnits = 2;     // a panel's glow this far out from its face
constexpr double kPanelLeastArea = 24;   // a smaller lit spot is a button's or a dial's
constexpr double kPanelBeamRad = 1.45;   // seen edge on, a panel glows not
constexpr double kPanelWholeUnits = 24;  // a panel this wide has the usual size
constexpr float kPanelLeast = 0.5f, kPanelMost = 1.5f;
constexpr double kFittedUnits = 64;  // how far in front of a panel its light may stand
constexpr float kGlobeSize = 0.8f;
constexpr float kFireLevel = 0.45f;                 // of a lamp's brightness
constexpr double kFlameColour[3] = {1, 0.4, 0.08};  // linear
constexpr double kFlameHeart = 0.35;  // how far up a flame its glow sits, of its height
constexpr double kEndOffUnits = 16;   // a torch's light may stand inside the wall it hangs on
constexpr double kJumpM = 3;          // the eye this far from where it was: another place
constexpr uint32_t kCutLines = 1024;  // at a cut every lamp's line at once: nothing fades in late
constexpr int32_t kSolid = 1;         // a brush's contents: a wall. A window (2) hides no light.
constexpr double kBodyLeastM = 0.6, kBodyMostM = 2.4;  // a body's height; its half width at most
constexpr double kBodyWidth = 0.7;  // of its box: arms and guns stick out of a body
constexpr double kEyeRoomM = 0.3;   // a body this near round the eye is the eye's own

void to_units(const double p[3], double out[3]) {
  out[0] = p[0] / br::kUnitM;
  out[1] = p[2] / br::kUnitM;
  out[2] = p[1] / br::kUnitM;
}

void brightest_one(const double c[3], float out[3]) {
  const double top = std::max({c[0], c[1], c[2], 1e-6});
  for (int k = 0; k < 3; ++k) out[k] = kWash + (1 - kWash) * static_cast<float>(c[k] / top);
}

// THE LIT SPOTS of the map's lamp faces: each face sampled every kGrainUnits, its samples on a
// glowing texel (the atlas's alpha 255) gathered into spots, one a lamp: samples of one texture
// facing one way that lie side by side, on one face or across several.
struct Spot {
  std::array<double, 3> sum = {0, 0, 0};  // of its samples' places, map units
  std::array<double, 3> way = {0, 0, 0};  // and normals
  std::array<double, 3> lo = {1e30, 1e30, 1e30}, hi = {-1e30, -1e30, -1e30};
  std::array<double, 3> colour = {0, 0, 0};
  double samples = 0;
  size_t texture = 0;
};
struct Sample {
  std::array<double, 3> at, way, colour;
};
using Cell = std::array<int32_t, 5>;  // texture, facing, and the place in kJoinUnits

double part(const std::array<double, 3>& a, const std::array<double, 3>& b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// Which of the six ways along the axes `n` looks most, and how it leans, as one number.
int32_t facing(const std::array<double, 3>& n) {
  int32_t key = 0;
  for (const double x : n) key = key * 5 + static_cast<int32_t>(std::lround(x * 2)) + 2;
  return key;
}

// The lit samples of one triangle, by cell; `whole`: every texel of its picture counts as lit.
void sample_triangle(const ba::Scene& scene, const uint32_t* corner, int32_t texture, bool whole,
                     std::map<Cell, std::vector<Sample>>& cells) {
  const ba::DrawVertex* v[3];
  std::array<double, 3> p[3], n = {0, 0, 0};
  for (size_t c = 0; c < 3; ++c) {
    v[c] = &scene.vertices[corner[c]];
    p[c] = {v[c]->pos[0] / br::kUnitM, v[c]->pos[2] / br::kUnitM, v[c]->pos[1] / br::kUnitM};
    n[0] += v[c]->nrm[0], n[1] += v[c]->nrm[2], n[2] += v[c]->nrm[1];
  }
  const double length = std::sqrt(part(n, n));
  if (!(length > 0)) return;
  for (double& x : n) x /= length;
  std::array<double, 3> e1{}, e2{};
  for (size_t k = 0; k < 3; ++k) e1[k] = p[1][k] - p[0][k], e2[k] = p[2][k] - p[0][k];
  const std::array<double, 3> across = {
      e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
  const double area = std::sqrt(part(across, across)) / 2;
  // Each side in steps of its own length: a long thin face has its samples no further apart.
  const auto steps = [](const std::array<double, 3>& e) {
    return std::clamp(static_cast<int>(std::ceil(std::sqrt(part(e, e)) / kGrainUnits)), 1, 512);
  };
  const int us = steps(e1), ws = steps(e2);
  const auto inside = [&](int i, int j) { return (i + 0.5) / us + (j + 0.5) / ws <= 1; };
  int count = 0;
  for (int i = 0; i < us; ++i)
    for (int j = 0; j < ws && inside(i, j); ++j) ++count;
  if (count == 0) return;
  const double share = area / count;
  const ba::Atlas& atlas = scene.textures;
  const float* r = v[0]->rect;
  if (!(r[2] >= 1) || !(r[3] >= 1)) return;
  const auto take = [&](double u, double w) {
    double st[2];
    for (int k = 0; k < 2; ++k) {
      st[k] = v[0]->st[k] + u * (v[1]->st[k] - v[0]->st[k]) + w * (v[2]->st[k] - v[0]->st[k]);
      st[k] -= std::floor(st[k] / r[2 + k]) * r[2 + k];
    }
    const auto x = static_cast<size_t>(r[0]) + std::min(size_t(st[0]), size_t(r[2]) - 1);
    const auto y = static_cast<size_t>(r[1]) + std::min(size_t(st[1]), size_t(r[3]) - 1);
    if (x >= atlas.width || y >= atlas.height) return;
    const uint8_t* t = &atlas.levels[0][(y * atlas.width + x) * 4];
    if (!whole && t[3] != 255) return;
    Sample s;
    Cell cell = {texture, facing(n), 0, 0, 0};
    for (size_t k = 0; k < 3; ++k) {
      s.at[k] = p[0][k] + u * e1[k] + w * e2[k];
      s.way[k] = n[k] * share;
      s.colour[k] = br::srgb_decode(t[k]);
      cell[k + 2] = static_cast<int32_t>(std::floor(s.at[k] / kJoinUnits));
    }
    cells[cell].push_back(s);
  };
  for (int i = 0; i < us; ++i)
    for (int j = 0; j < ws && inside(i, j); ++j) take((i + 0.5) / us, (j + 0.5) / ws);
}

// The spots the cells hold: cells that touch are one.
std::vector<Spot> gather(std::map<Cell, std::vector<Sample>>& cells) {
  std::vector<Spot> out;
  std::vector<Sample> all;
  std::vector<Cell> open;
  while (!cells.empty()) {
    const auto texture = static_cast<size_t>(cells.begin()->first[0]);
    all.clear();
    open.assign(1, cells.begin()->first);
    while (!open.empty()) {
      const Cell at = open.back();
      open.pop_back();
      const auto it = cells.find(at);
      if (it == cells.end()) continue;
      all.insert(all.end(), it->second.begin(), it->second.end());
      cells.erase(it);
      for (int k = 0; k < 27; ++k)
        open.push_back({at[0], at[1], at[2] + k % 3 - 1, at[3] + k / 3 % 3 - 1, at[4] + k / 9 - 1});
    }
    // A long tube is a row of glows, not one at its middle.
    Spot whole;
    for (const Sample& s : all)
      for (size_t k = 0; k < 3; ++k) {
        whole.lo[k] = std::min(whole.lo[k], s.at[k]);
        whole.hi[k] = std::max(whole.hi[k], s.at[k]);
      }
    size_t axis = 0;
    for (size_t k = 1; k < 3; ++k)
      if (whole.hi[k] - whole.lo[k] > whole.hi[axis] - whole.lo[axis]) axis = k;
    const double reach = whole.hi[axis] - whole.lo[axis];
    const auto pieces = static_cast<size_t>(std::max(std::lround(reach / kPieceUnits), 1L));
    std::vector<Spot> row(pieces);
    for (const Sample& s : all) {
      const double along = (s.at[axis] - whole.lo[axis]) / std::max(reach, 1e-6);
      Spot& q = row[std::min(static_cast<size_t>(along * double(pieces)), pieces - 1)];
      for (size_t k = 0; k < 3; ++k) {
        q.sum[k] += s.at[k];
        q.way[k] += s.way[k];
        q.colour[k] += s.colour[k];
      }
      q.samples += 1;
    }
    for (const Spot& q : row)
      if (q.samples > 0) {
        out.push_back(q);
        out.back().texture = texture;
      }
  }
  return out;
}

// Whether a light entity stands in front of the spot at `at` facing `n`, map units.
bool has_light(const std::array<double, 3>& at, const std::array<double, 3>& n,
               std::span<const br::LightEntity> lights) {
  return std::any_of(lights.begin(), lights.end(), [&](const br::LightEntity& l) {
    double p[3];
    to_units(l.pos, p);
    const std::array<double, 3> to = {p[0] - at[0], p[1] - at[1], p[2] - at[2]};
    return part(to, n) > 0 && part(to, to) <= kFittedUnits * kFittedUnits;
  });
}

void add_panels(const ba::Scene& scene, bool fitted, std::vector<EyeLamp>& out) {
  const br::Map& map = scene.map;
  if (scene.textures.levels.empty()) return;
  const std::vector<br::TextureGlow> glows = ba::atlas_glows(scene);
  std::vector<uint8_t> lit(map.textures.size(), 0);
  for (size_t t = 0; t < lit.size(); ++t) {
    const br::Texture& tex = map.textures[t];
    if (tex.sky || tex.portal || tex.fire || tex.liquid != br::Liquid::none) continue;
    lit[t] = tex.lamp > 0 || (t < glows.size() && br::glow_of(tex, glows[t]) == br::Glow::lamp);
  }
  // The world's own faces alone: a door's lamp would hang where the door was built.
  size_t count = std::min(map.surfaces.size(), scene.face_runs.size());
  if (!map.models.empty())
    count = std::min(count, size_t{map.models[0].first_surface} + map.models[0].surface_count);
  std::map<Cell, std::vector<Sample>> cells;
  for (size_t f = map.models.empty() ? 0 : map.models[0].first_surface; f < count; ++f) {
    const uint32_t texture = map.surfaces[f].texture;
    if (texture >= lit.size() || lit[texture] == 0) continue;
    // A lamp the map names whose picture marks no texel as glowing shines all over.
    const bool whole = texture >= glows.size() || glows[texture].share <= 0;
    const uint32_t first = scene.face_runs[f][0], corners = scene.face_runs[f][1];
    for (uint32_t i = 0; i + 2 < corners; i += 3)
      sample_triangle(scene, &scene.indices[first + i], static_cast<int32_t>(texture), whole,
                      cells);
  }
  std::vector<br::LightEntity> lights;
  if (fitted) lights = br::light_entities(map);
  const std::vector<std::array<float, 3>> means = ba::texture_means(scene);
  for (const Spot& q : gather(cells)) {
    const double area = std::sqrt(part(q.way, q.way));
    if (area < kPanelLeastArea) continue;
    std::array<double, 3> at{}, n{};
    for (size_t k = 0; k < 3; ++k) at[k] = q.sum[k] / q.samples, n[k] = q.way[k] / area;
    if (fitted && !has_light(at, n, lights)) continue;
    // Just out of its face, and in the open: a face the map buried in a wall glows not.
    float open[3];
    for (size_t k = 0; k < 3; ++k) open[k] = static_cast<float>(at[k] + n[k] * kPanelOffUnits);
    if (br::cell_at(map, open) == br::Cell::solid) continue;
    EyeLamp lamp;
    lamp.kind = EyeLamp::Kind::panel;
    br::to_engine(open, lamp.at);
    lamp.way[0] = n[0], lamp.way[1] = n[2], lamp.way[2] = n[1];
    // Drawn out toward its hue, as a lit lamp's is: the middle of a lamp is painted near white to
    // look lit, so where the map names its lamps the whole picture tells the hue, frame and all.
    double c[3];
    for (size_t k = 0; k < 3; ++k) {
      const double own =
          map.textures[q.texture].lamp > 0 ? double(means[q.texture][k]) : q.colour[k] / q.samples;
      c[k] = own * own * own;
    }
    brightest_one(c, lamp.colour);
    lamp.size =
        std::clamp(static_cast<float>(std::sqrt(area) / kPanelWholeUnits), kPanelLeast, kPanelMost);
    out.push_back(lamp);
  }
}

struct Way {
  const br::Map& map;
  br::BrushTracer* tracer;
  std::span<const ba::Mover> movers;
};

// The segment `from`..`to` (map units) through the map's brush model `model`, in its own frame.
bool model_clear(const br::Map& map, br::BrushTracer* tracer, uint32_t model, const double from[3],
                 const double to[3]) {
  if (tracer == nullptr) return br::line_clear(map, from, to, model);
  const float a[3] = {static_cast<float>(from[0]), static_cast<float>(from[1]),
                      static_cast<float>(from[2])};
  const float b[3] = {static_cast<float>(to[0]), static_cast<float>(to[1]),
                      static_cast<float>(to[2])};
  constexpr float kPoint[3] = {0, 0, 0};
  const br::Trace t = tracer->trace(a, b, kPoint, kPoint, kSolid, model);
  return t.fraction >= 1 && !t.start_solid;
}

}  // namespace

bool lamp_line_clear(const br::Map& map, br::BrushTracer* tracer, std::span<const ba::Mover> movers,
                     const double from[3], const double to[3]) {
  double a[3], b[3];
  to_units(from, a);
  to_units(to, b);
  if (!model_clear(map, tracer, 0, a, b)) return false;
  return std::none_of(movers.begin(), movers.end(), [&](const ba::Mover& m) {
    if (m.hidden || m.model == 0 || m.model >= map.models.size()) return false;
    // The line in the model's frame: its box first, which nearly every line misses.
    const ge::core::Quat back = {-double(m.rotation[0]), -double(m.rotation[1]),
                                 -double(m.rotation[2]), double(m.rotation[3])};
    const ge::core::Vec3 p = ge::core::rotate(
        back, {from[0] - m.offset[0], from[1] - m.offset[1], from[2] - m.offset[2]});
    const ge::core::Vec3 q =
        ge::core::rotate(back, {to[0] - m.offset[0], to[1] - m.offset[1], to[2] - m.offset[2]});
    const double start[3] = {p.x, p.y, p.z}, end[3] = {q.x, q.y, q.z};
    const br::Model& model = map.models[m.model];
    double lo[3], hi[3];
    br::to_engine(model.mins, lo);
    br::to_engine(model.maxs, hi);
    gr::GlowBody box;
    for (int k = 0; k < 3; ++k) {
      box.middle[k] = (lo[k] + hi[k]) / 2;
      box.half[k] = (hi[k] - lo[k]) / 2;
    }
    if (!gr::glow_body_hides(box, start, end)) return false;
    double s[3], e[3];
    to_units(start, s);
    to_units(end, e);
    return !model_clear(map, tracer, m.model, s, e);
  });
}

bool glow_body(const float lo[3], const float hi[3], gr::GlowBody& out) {
  for (int k = 0; k < 3; ++k) {
    out.middle[k] = (double(lo[k]) + hi[k]) / 2;
    out.half[k] = (double(hi[k]) - lo[k]) / 2;
  }
  const double wide = (out.half[0] + out.half[2]) / 2 * kBodyWidth;
  if (out.half[1] * 2 < kBodyLeastM || wide > kBodyMostM / 2) return false;
  out.half[0] = out.half[2] = wide;
  return true;
}

std::vector<EyeLamp> eye_lamps(const ba::Scene& scene, const profiles::GlowLamps& which) {
  std::vector<EyeLamp> out;
  for (size_t i = 0; i < scene.lights.size(); ++i) {
    const ba::PointLight& l = scene.lights[i];
    const bool fire = l.fire != ba::Fire::none;
    if (!(fire ? which.fires : l.globe && which.globes)) continue;
    EyeLamp lamp;
    lamp.kind = fire ? EyeLamp::Kind::fire : EyeLamp::Kind::globe;
    lamp.light = static_cast<uint32_t>(i);
    std::copy_n(l.pos, 3, lamp.at);
    // A fire's glow is deeper than its light and fainter than a lamp's: over a flame it must leave
    // the flame's own colours to be seen.
    double c[3];
    for (int k = 0; k < 3; ++k) c[k] = l.colour[k] * (fire ? l.colour[k] : 1);
    // A 46 map's flame burns at its own faces, and the light beside it is the room's, of any
    // colour: the glow is the flame's.
    if (l.fire_placed) std::copy_n(l.fire_at, 3, lamp.at), std::copy_n(kFlameColour, 3, c);
    brightest_one(c, lamp.colour);
    lamp.size = fire ? 1.0f : kGlobeSize;
    out.push_back(lamp);
  }
  if (which.panels) add_panels(scene, which.fitted, out);
  if (which.flares) {
    for (const br::LampFlare& f : br::lamp_flares(scene.map.flares)) {
      EyeLamp lamp;
      lamp.kind = EyeLamp::Kind::flare;
      lamp.flare = f;
      br::to_engine(f.flare.origin, lamp.at);
      double c[3];  // the compiler pales a lamp's colour: drawn out toward its hue again
      for (int k = 0; k < 3; ++k) c[k] = double(f.flare.colour[k]) * f.flare.colour[k];
      brightest_one(c, lamp.colour);
      const float* n = f.flare.normal;
      const double long_ =
          std::sqrt(double(n[0]) * n[0] + double(n[1]) * n[1] + double(n[2]) * n[2]);
      if (long_ > 0)
        lamp.way[0] = n[0] / long_, lamp.way[1] = n[2] / long_, lamp.way[2] = n[1] / long_;
      out.push_back(lamp);
    }
  }
  return out;
}

void begin_lamp_glows(LampGlows& g, const ba::Scene& scene, const profiles::GlowLamps& which) {
  g.lamps = eye_lamps(scene, which);
  g.tracer.reset();
  const br::Family family = scene.map.family;
  if (!g.lamps.empty() && (family == br::Family::v38 || family == br::Family::v46))
    g.tracer.emplace(scene.map);
  gr::reset_glows(g.glows);
  g.now.reserve(g.lamps.size());
  g.begun = true;
}

void lamp_glow_sprites(LampGlows& g, const ba::Scene& scene, const LampLook& look, uint32_t frame,
                       uint32_t texels, std::vector<gr::SpriteDraw>& out) {
  if (g.lamps.empty()) return;
  const gr::FrameView& view = look.view;
  double eye[3], jump = 0;
  to_units(view.eye, eye);
  for (int k = 0; k < 3; ++k) jump += (view.eye[k] - g.eye[k]) * (view.eye[k] - g.eye[k]);
  const bool cut = g.glows.frame == 0 || jump > kJumpM * kJumpM;
  std::copy_n(view.eye, 3, g.eye);

  g.now.clear();
  const ba::FireLook fires{.bonfires = look.bonfires, .pace = look.fire_pace};
  for (size_t i = 0; i < g.lamps.size(); ++i) {
    const EyeLamp& lamp = g.lamps[i];
    gr::Glow n;
    n.key = i;
    double at[3];
    std::copy_n(lamp.at, 3, at);
    float level = 1;
    if (lamp.kind == EyeLamp::Kind::fire) {
      const ba::PointLight& l = scene.lights[lamp.light];
      at[1] += l.fire_placed ? kFlameHeart * ba::fire_light_size(l, look.bonfires)
                             : ba::fire_light_lift(l, look.bonfires);
      level = kFireLevel *
              static_cast<float>(ba::fire_flicker(l, view.time_s, fires) / ba::kFireFlickerMean);
    } else if (lamp.kind == EyeLamp::Kind::flare) {
      const float from[3] = {static_cast<float>(eye[0]), static_cast<float>(eye[1]),
                             static_cast<float>(eye[2])};
      float clear[3];
      br::lamp_flare_at(lamp.flare, from, clear);
      br::to_engine(clear, at);
    }
    for (int k = 0; k < 3; ++k) {
      n.position[k] = static_cast<float>(at[k]);
      n.colour[k] = lamp.colour[k] * level;
      n.beam[k] = static_cast<float>(lamp.way[k]);
    }
    n.size = lamp.size;
    if (lamp.way[0] != 0 || lamp.way[1] != 0 || lamp.way[2] != 0)
      n.beam_rad = static_cast<float>(kPanelBeamRad);
    g.now.push_back(n);
  }

  g.bodies.clear();
  for (const gr::GlowBody& b : look.bodies) {
    bool round_eye = true;
    for (int k = 0; k < 3; ++k)
      round_eye = round_eye && std::fabs(view.eye[k] - b.middle[k]) <= b.half[k] + kEyeRoomM;
    if (!round_eye) g.bodies.push_back(b);
  }

  Way way{scene.map, g.tracer ? &*g.tracer : nullptr, look.movers};
  gr::GlowSight sight;
  sight.ctx = &way;
  sight.bodies = g.bodies;
  sight.clear = [](const void* ctx, const double from[3], const double lamp[3]) {
    const Way& w = *static_cast<const Way*>(ctx);
    // The line stops short of the lamp: a fire's light may stand in the wall behind it.
    double end[3], span = 0;
    for (int k = 0; k < 3; ++k) span += (lamp[k] - from[k]) * (lamp[k] - from[k]);
    span = std::sqrt(span);
    const double off = std::min(kEndOffUnits * br::kUnitM, span / 2) / std::max(span, 1e-9);
    for (int k = 0; k < 3; ++k) end[k] = lamp[k] + (from[k] - lamp[k]) * off;
    return lamp_line_clear(w.map, w.tracer, w.movers, from, end);
  };
  gr::GlowLaw law = kLaw;
  if (cut) law.lines = kCutLines;
  const gr::GlowEye at{.view = view, .aspect = look.aspect, .time_s = view.time_s, .cut = cut};
  gr::update_glows(g.glows, at, law, sight, g.now);
  gr::glow_sprites(g.glows, at, {.frame = frame, .texels = texels, .brightness = kBrightness}, out);
}

}  // namespace shooters_edge::client
