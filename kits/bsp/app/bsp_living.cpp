// The living light's half of the brush world (bsp_living.hpp): its pipelines, the faces' sheets,
// the lamps' levels, the moving brush models lit as figures, and the solid faces' draw.
//
// ge:summary Defines the brush world's living light: pipelines, places, levels, movers, the draw
// ge:keywords bsp brush relight living-light set_bsp_living prepare_bsp_living mover-light
// ge:keywords lamp-level style places
// ge:skill bsp render
// ge:test tests/bsp_living_test.cpp
#include "bsp/app/bsp_living.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

#include "bsp/app/bsp_draw_internal.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/lights.hpp"
#include "bsp/survey.hpp"
#include "prof/zones.hpp"
#include "shader/features.hpp"
#include "shader/reach.hpp"

namespace ge::bsp::app {

using namespace detail::bsp_draw;

namespace {

constexpr std::string_view kEntries[] = {"vs_living", "fs_living"};
// bsp_living.wgsl's kMoverFace.
constexpr int32_t kMoverFace = -2;
constexpr int32_t kCurveFace = -3;  // and its kCurveFace
constexpr int32_t kPaintedFace = -4;
constexpr int32_t kMapLitFace = -5;
// A light of the moment sees a brush model when it sees this near to its middle, m: the middle of a
// door may lie in its frame.
constexpr double kMoverSide = 0.6;
// What shows of a figure's carried light follows what was worked out at this rate, 1/s.
constexpr double kCarryPace = 12;
// The brush models lit a frame, the nearest: the rest of the light's bodies are the figures'.
constexpr size_t kMoversLit = 20;
// How far off a brush model's side its room's light is asked, and how far it moves before it is
// asked again (m).
constexpr double kSideOff = 0.3, kMoverStep = 0.5;
// The sky's light is read this often (s), and in every frame while the clock stands (a paused
// game's settings): it moves far slower than a fast screen's frames.
constexpr double kSkyEveryS = 1.0 / 65;
constexpr float kSkyMoved = 0.04f;  // of its light: a change of the sky a standing door shows
// A brush model this near where it rests is lit as at rest, and past the second not at all so, m.
constexpr double kAtRest = 0.05, kOffRest = 0.5;

struct Place {
  float cell[2];
  int32_t box[4];
};
static_assert(sizeof(Place) == 24);

// The bindings of group 2 the entries read, a bit each.
uint32_t map_reads(std::string_view text, std::span<const std::string_view> features) {
  const shader::Cut cut = shader::cut(text, features);
  const shader::Module module = shader::parse_module(cut.text);
  uint32_t reads = 0;
  for (const std::string_view entry : kEntries)
    for (const shader::Binding& b : shader::reach(cut.text, module, entry).bindings)
      if (b.group == 2) reads |= 1u << b.binding;
  return reads;
}

double triangle_area(const std::vector<float>& at, const uint32_t c[3]) {
  double a[3], b[3];
  for (size_t k = 0; k < 3; ++k) {
    a[k] = double(at[size_t{c[1]} * 3 + k]) - at[size_t{c[0]} * 3 + k];
    b[k] = double(at[size_t{c[2]} * 3 + k]) - at[size_t{c[0]} * 3 + k];
  }
  const double n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                       a[0] * b[1] - a[1] * b[0]};
  return n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
}

// Whether the triangles of a flat face lie on more than one sheet: its corners were rounded to
// whole units, so they are not all on one plane.
bool bent_face(const LivingLight& light, uint32_t surface) {
  const MapScene& w = light.world;
  uint32_t sheet = relight::kNone;
  for (size_t t = w.first[surface] / 3; t < w.surface.size() && w.surface[t] == surface; ++t) {
    const uint32_t its = light.field.tri_sheet[t];
    if (its == relight::kNone) continue;
    if (sheet != relight::kNone && its != sheet) return true;
    sheet = its;
  }
  return false;
}

// The sheet a flat face is lit by: its largest triangle's (a bent face's triangles are lit each by
// its own: `corner_places`).
r::RelightSheet face_sheet(const LivingLight& light, uint32_t surface) {
  const MapScene& w = light.world;
  r::RelightSheet best{};
  best.box[3] = -1;
  double most = 0;
  for (size_t t = w.first[surface] / 3; t < w.surface.size() && w.surface[t] == surface; ++t) {
    if (light.field.tri_sheet[t] == relight::kNone) continue;
    const double area = triangle_area(w.scene.positions, &w.scene.indices[t * 3]);
    if (area <= most) continue;
    most = area;
    best = r::relight_sheet(light.field, uint32_t(t));
  }
  return best;
}

// Which of the vertices are the brush models', a byte each.
std::vector<uint8_t> of_models(const Scene& scene) {
  std::vector<uint8_t> out(scene.vertices.size(), 0);
  for (size_t m = 1; m < scene.model_vertices.size(); ++m)
    std::fill(out.begin() + std::ptrdiff_t(scene.model_vertices[m][0]),
              out.begin() + std::ptrdiff_t(scene.model_vertices[m][1]), uint8_t{1});
  return out;
}

std::vector<Place> face_places(const Scene& scene, const LivingLight& light) {
  std::vector<Place> out(scene.vertices.size(), Place{{0, 0}, {0, 0, 0, -1}});
  const size_t faces = std::min(scene.face_runs.size(), light.world.flat.size());
  for (size_t f = 0; f < faces; ++f) {
    if (light.world.flat[f] == 0) continue;
    const r::RelightSheet sheet = face_sheet(light, uint32_t(f));
    if (sheet.box[3] < 0) continue;
    const uint32_t first = scene.face_runs[f][0], count = scene.face_runs[f][1];
    const size_t model = model_of(scene.map, uint32_t(f));
    const ModelRest rest = model < light.world.rest.size() ? light.world.rest[model] : ModelRest{};
    for (uint32_t i = first; i < first + count; ++i) {
      const uint32_t v = scene.indices[i];
      float p[3];
      for (size_t k = 0; k < 3; ++k) p[k] = scene.vertices[v].pos[k] + rest.off[k];
      out[v].cell[0] = p[0] * sheet.u[0] + p[1] * sheet.u[1] + p[2] * sheet.u[2];
      out[v].cell[1] = p[0] * sheet.v[0] + p[1] * sheet.v[1] + p[2] * sheet.v[2];
      std::copy_n(sheet.box, 4, out[v].box);
    }
  }
  const std::vector<uint8_t> moves = of_models(scene);
  for (size_t v = 0; v < out.size(); ++v)
    if (moves[v] != 0 && out[v].box[3] < 0) out[v].box[3] = kMoverFace;
  return out;
}

// The faces whose material takes no light (a coil, a sign: lit full in every look) marked in
// `places` to be drawn as painted, whatever lies round them.
void mark_painted(const Scene& scene, std::vector<Place>& places) {
  if (scene.map.family != Family::v46) return;
  for (size_t v = 0; v < places.size(); ++v)
    if ((scene.vertices[v].kind & 0xffu) == kSolid && scene.vertices[v].lm[0] == -1)
      places[v].box[3] = kPaintedFace;
}

// The lamps' own models, which the light left out (`MapSceneOptions::pass_lamps`): lit as their map
// lit them.
void mark_lamp_models(const Scene& scene, std::vector<Place>& places) {
  const size_t faces = std::min(scene.face_runs.size(), scene.map.surfaces.size());
  for (size_t f = 0; f < faces; ++f) {
    if (!lamp_model_47(scene.map, scene.map.surfaces[f])) continue;
    const uint32_t first = scene.face_runs[f][0], count = scene.face_runs[f][1];
    for (uint32_t i = first; i < first + count; ++i) {
      int32_t& kind = places[scene.indices[i]].box[3];
      if (kind != kPaintedFace) kind = kMapLitFace;
    }
  }
}

// The indices of the solid faces the walls' shader leaves out: the brush models', the painted and
// those lit as their map lit them.
std::vector<uint32_t> other_faces(const Scene& scene, std::span<const Place> places) {
  std::vector<uint32_t> out;
  const std::vector<uint8_t> moves = of_models(scene);
  for (size_t i = 0; i + 2 < scene.indices.size(); i += 3) {
    const uint32_t v = scene.indices[i];
    if ((scene.vertices[v].kind & 0xffu) != kSolid) continue;
    if (moves[v] != 0 || places[v].box[3] == kPaintedFace || places[v].box[3] == kMapLitFace)
      out.insert(out.end(), &scene.indices[i], &scene.indices[i] + 3);
  }
  return out;
}

// The curved faces, the loose meshes and the bent flat faces of the world as triangles with
// vertices of their own, each lit by its own sheet: their places here, their vertices in
// `corners`. The shared ones are marked in `places`, so the world's draw leaves them out, and their
// surfaces in `loose`, so a view that draws a share of the map knows it needs these too.
std::vector<Place> corner_places(const Scene& scene, const LivingLight& light,
                                 std::vector<Place>& places, std::vector<DrawVertex>& corners,
                                 std::vector<uint8_t>& loose) {
  std::vector<Place> out;
  const MapScene& w = light.world;
  const size_t faces = std::min(scene.face_runs.size(), w.flat.size());
  for (size_t f = 0; f < faces; ++f) {
    const SurfaceKind kind = scene.map.surfaces[f].kind;
    if (w.flat[f] != 0 ? !bent_face(light, uint32_t(f))
                       : kind != SurfaceKind::patch && kind != SurfaceKind::mesh)
      continue;
    const uint32_t first = scene.face_runs[f][0], count = scene.face_runs[f][1];
    if (count == 0 || (scene.vertices[scene.indices[first]].kind & 0xffu) != kSolid) continue;
    if (model_of(scene.map, uint32_t(f)) != 0) continue;  // vertices of their own don't move
    if (places[scene.indices[first]].box[3] == kPaintedFace) continue;
    size_t tri = w.first[f] / 3;
    size_t held = 0;
    while (tri + held < w.surface.size() && w.surface[tri + held] == f) ++held;
    if (held == 0 || held != count / 3) continue;  // left out, or drawn otherwise than it is lit
    loose[f] = 1;
    for (uint32_t i = first; i + 2 < first + count; i += 3, ++tri) {
      Place at{{0, 0}, {0, 0, 0, -1}};
      r::RelightSheet sheet{};
      const bool lit = light.field.tri_sheet[tri] != relight::kNone;
      if (lit) {
        sheet = r::relight_sheet(light.field, uint32_t(tri));
        std::copy_n(sheet.box, 4, at.box);
      }
      for (uint32_t c = 0; c < 3; ++c) {
        const uint32_t v = scene.indices[i + c];
        const float* p = scene.vertices[v].pos;
        for (int k = 0; k < 2 && lit; ++k) {
          const float* axis = k == 0 ? sheet.u : sheet.v;
          at.cell[k] = p[0] * axis[0] + p[1] * axis[1] + p[2] * axis[2];
        }
        out.push_back(at);
        corners.push_back(scene.vertices[v]);
        if (v < scene.marks.size()) corners.back().kind |= scene.marks[v];
        places[v].box[3] = kCurveFace;
      }
    }
  }
  return out;
}

std::vector<std::array<double, 6>> model_boxes(const Scene& scene) {
  std::vector<std::array<double, 6>> out(scene.model_vertices.size());
  for (size_t m = 0; m < out.size(); ++m) {
    double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
    for (uint32_t v = scene.model_vertices[m][0]; v < scene.model_vertices[m][1]; ++v)
      for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], double(scene.vertices[v].pos[k]));
        hi[k] = std::max(hi[k], double(scene.vertices[v].pos[k]));
      }
    for (int k = 0; k < 3; ++k) {
      out[m][size_t(k)] = lo[k] <= hi[k] ? 0.5 * (lo[k] + hi[k]) : 0;
      out[m][size_t(k) + 3] = lo[k] <= hi[k] ? 0.5 * (hi[k] - lo[k]) : -1;
    }
  }
  return out;
}

float style_now(const BspDraw& d, const Options& o, size_t style, double time_s) {
  const std::string& pattern = d.light_styles[style];
  return float(o.lerp_styles ? style_level_lerped(pattern, time_s)
               : o.flicker   ? style_level_glided(pattern, time_s)
                             : style_level(pattern, time_s));
}

// Where brush model `m` stands now, and half its own height.
std::array<double, 3> middle_now(const BspDraw& d, size_t m) {
  const std::array<double, 6>& box = d.living->boxes[m];
  const GpuMover& g = d.mover_rows[m];
  std::array<double, 3> at = {box[0], box[1], box[2]};
  turn_by(g.rotation, at.data());
  for (size_t k = 0; k < 3; ++k) at[k] += double(g.offset[k]);
  return at;
}

// The box brush model `m` fills now: none when it is turned at an angle.
std::optional<r::RelightDoor> box_now(const BspDraw& d, size_t m) {
  if (std::fabs(d.mover_rows[m].rotation[3]) < 0.99999f) return std::nullopt;
  const std::array<double, 3> at = middle_now(d, m);
  r::RelightDoor door;
  for (size_t k = 0; k < 3; ++k) {
    door.low[k] = float(at[k] - d.living->boxes[m][k + 3]);
    door.high[k] = float(at[k] + d.living->boxes[m][k + 3]);
  }
  return door;
}

// The boxes the brush models that stop light fill now: every door of the map's, in sight or not,
// then the others the frame shows.
void place_doors(BspDraw& d) {
  BspLiving& l = *d.living;
  l.doors.clear();
  for (size_t i = 0; i < l.leaves.size(); ++i) {
    const size_t m = l.leaves[i];
    if (m < d.mover_rows.size() && d.mover_rows[m].range[2] == 0) l.leaf_at[i] = box_now(d, m);
    if (const std::optional<r::RelightDoor>& at = l.leaf_at[i]) l.doors.push_back(*at);
  }
  for (size_t m = 1, i = 0; m < d.mover_rows.size() && m < l.door.size(); ++m) {
    while (i < l.leaves.size() && l.leaves[i] < m) ++i;
    const bool leaf = i < l.leaves.size() && l.leaves[i] == m;
    if (leaf || l.door[m] == 0 || d.mover_rows[m].range[2] != 0) continue;
    if (const std::optional<r::RelightDoor> box = box_now(d, m)) l.doors.push_back(*box);
  }
}

// The room's light on each side of brush model `m`, whose middle stands at `at`, and the lamps that
// see it: asked of a point just off the side, for its middle lies in the wall it slides into. A
// side against the solid takes none.
void light_sides(BspLiving& l, const Map& map, size_t m, const std::array<double, 3>& at) {
  MoverRoom& room = l.rooms[m];
  double gone2 = 0;
  for (size_t k = 0; k < 3; ++k) gone2 += (at[k] - room.at[k]) * (at[k] - room.at[k]);
  if (room.made && gone2 < kMoverStep * kMoverStep) return;
  room = {};
  room.made = true;
  std::copy_n(at.data(), 3, room.at);
  for (size_t side = 0; side < 6; ++side) {
    const size_t axis = side / 2;
    double off[3] = {at[0], at[1], at[2]};
    off[axis] += (side % 2 == 0 ? 1 : -1) * (l.boxes[m][axis + 3] + kSideOff);
    const float p[3] = {float(off[0] / kUnitM), float(off[2] / kUnitM), float(off[1] / kUnitM)};
    if (cell_at(map, p) == Cell::solid) continue;
    const double half = axis == 1 ? kSideOff : 0.9 * l.boxes[m][4];
    const relight::BodyLight body =
        relight::light_body(l.light->field, l.light->world.scene, l.light->tree, off, half,
                            l.levels, {}, {.sky = l.sky ? &*l.sky : nullptr});
    std::copy_n(body.cube[side], 3, room.sides[side]);
    for (size_t i = 0; i < size_t(relight::kBodyLamps); ++i) {
      room.lamps[side][i].lamp = body.lamp[i];
      std::copy_n(body.seen[i], 3, room.lamps[side][i].seen);
    }
  }
}

// The map's lamps that light the sides of a brush model turned to `eye`, the most turned side's
// first, into the places of `body` the moment's lights left free.
void seat_lamps(const MoverRoom& room, const double eye[3], size_t held, relight::BodyLight& body) {
  std::array<size_t, 6> order = {0, 1, 2, 3, 4, 5};
  const auto turned = [&](size_t side) {
    return (eye[side / 2] - room.at[side / 2]) * (side % 2 == 0 ? 1 : -1);
  };
  std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return turned(a) > turned(b); });
  for (const size_t side : order) {
    for (const relight::BodySeen& s : room.lamps[side]) {
      if (held >= size_t(relight::kBodyLamps) || turned(side) <= 0) return;
      if (s.lamp == relight::kNoLamp ||
          std::find(body.lamp, body.lamp + held, s.lamp) != body.lamp + held)
        continue;
      body.lamp[held] = s.lamp;
      std::copy_n(s.seen, 3, body.seen[held++]);
    }
  }
}

// Brush model `m`'s light in one number, which a float holds whole (bsp_living.wgsl's
// vs_living): its body's `number` (0 none), then in 127ths how much it is where it rests, lit there
// by the sheets its faces lie on, and how much of its own lightmap holds. A lift's was made at its
// top: none of it holds at its foot, more of it the higher it is.
float mover_word(const BspDraw& d, size_t m, size_t number) {
  const std::vector<ModelRest>& rests = d.living->light->world.rest;
  const ModelRest rest = m < rests.size() ? rests[m] : ModelRest{};
  const GpuMover& g = d.mover_rows[m];
  double off2 = 0, way2 = 0;
  for (size_t k = 0; k < 3; ++k) {
    const double off = double(g.offset[k]) - double(rest.off[k]);
    off2 += off * off;
    way2 += double(rest.off[k]) * double(rest.off[k]);
  }
  double still = 0;
  if (rest.known && std::fabs(g.rotation[3]) > 0.99999f) {
    const double t = std::clamp((std::sqrt(off2) - kAtRest) / (kOffRest - kAtRest), 0.0, 1.0);
    still = 1 - t * t * (3 - 2 * t);
  }
  const double baked = way2 > 0 ? std::min(std::sqrt(off2 / way2), 1.0) : 1;
  return float(number << 14 | size_t(std::lround(still * 127)) << 7 |
               size_t(std::lround(baked * 127)));
}

// The brush models near the eye given a body each for the moment's lights (light_movers fills it):
// their row of `movers` names it (its offset's w: mover_word).
void seat_movers(BspDraw& d, const r::FrameView& view) {
  BspLiving& l = *d.living;
  struct Near {
    double far2;
    size_t model;
    std::array<double, 3> at;
  };
  std::vector<Near> near;
  for (size_t m = 1; m < d.mover_rows.size() && m < l.boxes.size(); ++m) {
    const GpuMover& g = d.mover_rows[m];
    if (g.range[2] != 0 || g.range[0] >= g.range[1] || l.boxes[m][3] < 0) continue;
    const std::array<double, 3> at = middle_now(d, m);
    double far2 = 0;
    for (size_t k = 0; k < 3; ++k) far2 += (at[k] - view.eye[k]) * (at[k] - view.eye[k]);
    near.push_back({far2, m, at});
  }
  if (near.size() > kMoversLit) {
    std::nth_element(near.begin(), near.begin() + std::ptrdiff_t(kMoversLit), near.end(),
                     [](const Near& a, const Near& b) { return a.far2 < b.far2; });
    near.resize(kMoversLit);
  }
  std::vector<size_t> body(d.mover_rows.size(), 0);
  l.rooms.resize(l.boxes.size());
  l.seated.clear();
  l.movers.assign(near.size(), {});  // whole before a figure points into it
  for (size_t i = 0; i < near.size(); ++i) {
    body[near[i].model] = l.figures.size() + 1;
    r::RelightFigure f;  // of no radius: it is lit, and casts nothing (its shades are not drawn)
    for (size_t k = 0; k < 3; ++k) f.centre[k] = float(near[i].at[k]);
    f.light = &l.movers[i];
    light_sides(l, d.scene->map, near[i].model, near[i].at);
    for (size_t side = 0; side < 6; ++side)
      std::copy_n(l.rooms[near[i].model].sides[side], 3, l.movers[i].cube[side]);
    l.movers[i].middle = float(near[i].at[1]);
    l.movers[i].half = float(l.boxes[near[i].model][4]);
    l.seated.push_back(uint32_t(near[i].model));
    l.figures.push_back(f);
  }
  for (size_t m = 1; m < d.mover_rows.size(); ++m) {
    const float word = mover_word(d, m, body[m]);
    if (d.mover_rows[m].offset[3] == word) continue;
    d.mover_rows[m].offset[3] = word;
    d.movers_dirty = true;
  }
}

// The lights on the seated brush models: the moment's that see one from in front of it, the first
// of `guests` (the strongest) first, then the map's.
void light_movers(BspLiving& l, std::span<const bake::Light> guests) {
  const size_t lamps = l.light->world.scene.lights.size();
  for (size_t i = 0; i < l.movers.size(); ++i) {
    relight::BodyLight& body = l.movers[i];
    size_t held = 0;
    for (size_t g = 0; g < guests.size() && held < size_t(relight::kBodyLamps); ++g) {
      double way[3], far2 = 0;
      for (size_t k = 0; k < 3; ++k) {
        way[k] = double(l.figures[i].centre[k]) - guests[g].pos[k];
        far2 += way[k] * way[k];
      }
      const double far = std::sqrt(far2);
      if (guests[g].reach > 0 && far > guests[g].reach + kMoverSide) continue;
      bake::Ray ray;
      for (int k = 0; k < 3; ++k) {
        ray.o[k] = float(guests[g].pos[k]);
        ray.d[k] = float(way[k] / std::max(far, 1e-6));
      }
      // Up to its side: its middle may lie in the wall it opens into.
      ray.t_max = float(far - kMoverSide);
      if (ray.t_max > 0 && bake::occluded(l.light->tree, ray)) continue;
      body.lamp[held] = static_cast<uint16_t>(lamps + g);
      for (float& part : body.seen[held]) part = 1;
      ++held;
    }
    seat_lamps(l.rooms[l.seated[i]], l.eye, held, body);
  }
}

}  // namespace

void add_living_look(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& d) {
  if (!d.living) d.living = std::make_shared<BspLiving>();
  BspLiving& l = *d.living;
  r::create_relight(device, pipelines, l.relight, d.trace.layout);
  const bool vt = static_cast<bool>(d.pages);
  std::string text(wgsl::bsp);
  if (vt) text += "\n" + d.pages->wgsl(1);
  const bool dull = std::none_of(d.scene->marks.begin(), d.scene->marks.end(), [](uint32_t mark) {
    return (mark & (kKindFinish | kKindBlends)) != 0;
  });
  std::vector<std::string_view> features = {"solid"};
  if (vt) features.push_back("vt");
  if (dull) features.push_back("dull");
  std::vector<std::string_view> walls = features;
  walls.push_back("walls");
  l.reads = map_reads(text, features) | map_reads(text, walls);
  l.layout = make_bsp_layout(device, "bsp.living", l.reads);
  make_bsp_group(device, d);

  const std::array<wgpu::VertexAttribute, kVertexFields> fields = vertex_fields();
  wgpu::VertexAttribute place[2]{};
  place[0].shaderLocation = 12;
  place[0].format = wgpu::VertexFormat::Float32x2;
  place[1].shaderLocation = 13;
  place[1].offset = offsetof(Place, box);
  place[1].format = wgpu::VertexFormat::Sint32x4;
  wgpu::VertexBufferLayout buffers[2]{};
  buffers[0].arrayStride = sizeof(DrawVertex);
  buffers[0].attributeCount = fields.size();
  buffers[0].attributes = fields.data();
  buffers[1].arrayStride = sizeof(Place);
  buffers[1].attributeCount = 2;
  buffers[1].attributes = place;
  wgpu::ColorTargetState colours[3]{};
  colours[0].format = r::kHdrFormat;
  colours[1].format = r::kMotionFormat;
  colours[2].format = wgpu::TextureFormat::R8Unorm;
  wgpu::DepthStencilState depth{};
  depth.format = r::kDepthFormat;
  depth.depthWriteEnabled = wgpu::OptionalBool::False;
  depth.depthCompare = wgpu::CompareFunction::Equal;
  const wgpu::PipelineLayout layout =
      r::make_pipeline_layout(device, "bsp.living",
                              {r::frame_layout(device, r::kFrameWalls),
                               vt ? d.pages->layout() : nullptr, l.layout, l.relight.layout});
  for (int which = 0; which < 4; ++which) {
    const int clear = which & 1;
    const bool wall = which < 2;
    uint32_t& made = (wall ? l.p_solid : l.p_other)[clear];
    std::vector<std::string_view> cut = wall ? walls : features;
    if (clear != 0) cut.push_back("clear");
    const std::string label = std::string("bsp.living") + (wall ? "" : ".other") +
                              (dull ? ".dull" : "") + (clear != 0 ? ".clear" : "") +
                              (vt ? "+vt" : "");
    made = pipelines.find(label.c_str());
    if (made != gpu::PipelineSet::kNone) continue;
    const wgpu::ShaderModule module =
        gpu::create_shader(device, text, gpu::ShaderCut{cut, kEntries}, "bsp.living");
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_living";
    fragment.targetCount = 3;
    fragment.targets = colours;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = label.c_str();
    desc.layout = layout;
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_living";
    desc.vertex.bufferCount = 2;
    desc.vertex.buffers = buffers;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    made = pipelines.add_render(device, desc);
  }
  l.made = true;
}

void set_bsp_living(gpu::Device& device, BspDraw& d, std::shared_ptr<const LivingLight> light) {
  if (!d.living || !d.living->made || d.scene == nullptr || light == nullptr) return;
  BspLiving& l = *d.living;
  l.light = std::move(light);
  r::set_relight_field(device, l.relight, l.light->field, l.light->world.scene.lights);
  l.fires = lamp_fires(l.light->world.scene.lights, d.scene->lights);
  for (size_t i = 0; i < std::min(l.fires.size(), l.relight.still.size()); ++i)
    if (l.fires[i] >= 0) l.relight.still[i].radius = std::min(l.relight.still[i].radius, kFireWide);
  std::vector<Place> places = face_places(*d.scene, *l.light);
  mark_painted(*d.scene, places);
  mark_lamp_models(*d.scene, places);
  std::vector<DrawVertex> corners;
  l.loose.assign(d.scene->map.surfaces.size(), 0);
  const std::vector<Place> curves = corner_places(*d.scene, *l.light, places, corners, l.loose);
  l.curve_vertices = static_cast<uint32_t>(corners.size());
  l.curves = l.curve_corners = nullptr;
  if (!corners.empty()) {
    l.curves = r::make_buffer(device, "bsp.living.curves", curves.size() * sizeof(Place),
                              wgpu::BufferUsage::Vertex);
    device.queue.WriteBuffer(l.curves, 0, curves.data(), curves.size() * sizeof(Place));
    l.curve_corners =
        r::make_buffer(device, "bsp.living.corners", corners.size() * sizeof(DrawVertex),
                       wgpu::BufferUsage::Vertex);
    device.queue.WriteBuffer(l.curve_corners, 0, corners.data(),
                             corners.size() * sizeof(DrawVertex));
  }
  l.places =
      r::make_buffer(device, "bsp.living.places",
                     std::max<size_t>(places.size(), 1) * sizeof(Place), wgpu::BufferUsage::Vertex);
  if (!places.empty())
    device.queue.WriteBuffer(l.places, 0, places.data(), places.size() * sizeof(Place));
  const std::vector<uint32_t> others = other_faces(*d.scene, places);
  l.other_indices = static_cast<uint32_t>(others.size());
  l.others = nullptr;
  if (!others.empty()) {
    l.others = r::make_buffer(device, "bsp.living.others", others.size() * sizeof(uint32_t),
                              wgpu::BufferUsage::Index);
    device.queue.WriteBuffer(l.others, 0, others.data(), others.size() * sizeof(uint32_t));
  }
  l.boxes = model_boxes(*d.scene);
  l.door.assign(l.boxes.size(), 0);
  for (size_t m = 1; m < l.door.size() && m < d.scene->map.models.size(); ++m)
    l.door[m] = fills_its_box(d.scene->map, m) ? 1 : 0;
  const ShutDoors shut = shut_doors(d.scene->map);
  l.leaves = shut.model;
  l.leaf_at.clear();
  for (const bake::DoorBox& b : shut.boxes) {
    r::RelightDoor door;
    std::copy_n(b.low, 3, door.low);
    std::copy_n(b.high, 3, door.high);
    l.leaf_at.emplace_back(door);
  }
  l.movers.clear();
  l.rooms.clear();
  l.glows.clear();
  l.glow_bodies.clear();
  l.last_s = -1;
}

bool living_now(const BspDraw& d, const Options& o) {
  return o.living && o.mode == Mode::v2 && o.raytrace == 0 && d.living && d.living->made &&
         d.living->light;
}

void living_options(Options& o) {
  o.lightmap_shadows = false;
  o.shadowed = 0;
  o.caster_lights = o.overlay_lights = 0;
  o.moving_casters = 0;
  o.sky_sun = 0;
  o.ground_shade = o.ao;
  o.ao = 0;
}

// The shadows a fire throws come from its gas and stir with it; r_flicker off, it stands still as
// its light does.
static void sway_fires(BspDraw& d, const Options& o, double t_s) {
  BspLiving& l = *d.living;
  l.stand.clear();
  l.sway.clear();
  FireLook look;
  look.bonfires = o.bonfires;
  look.pace = o.fire_pace;
  for (size_t i = 0; i < l.fires.size(); ++i) {
    if (l.fires[i] < 0) continue;
    l.stand.resize(l.fires.size());
    l.sway.resize(l.fires.size());
    const PointLight& fire = d.scene->lights[size_t(l.fires[i])];
    fire_stand(fire, l.light->world.scene.lights[i].pos, o.bonfires, l.stand[i].data());
    if (o.flicker) fire_sway(fire, t_s, look, l.sway[i].data());
    const auto which = size_t(l.fires[i]);
    float lean[3] = {0, 0, 0};
    if (which < d.fire_bends.size()) fire_lean(fire, look, d.fire_bends[which], lean);
    for (size_t k = 0; k < 3; ++k) l.sway[i][k] += l.stand[i][k] + lean[k];
  }
  r::set_relight_sway(l.relight, l.sway);
}

void stage_bsp_living(BspDraw& d, const r::FrameView& view, const Options& o) {
  if (!living_now(d, o)) return;
  GE_ZONE("bsp.living");
  BspLiving& l = *d.living;
  const double dt = l.last_s < 0 ? 1 : std::clamp(view.time_s - l.last_s, 0.0, 1.0);
  l.last_s = view.time_s;
  l.share = static_cast<float>(1 - std::exp(-dt * kCarryPace));
  std::array<float, kLightStyles> styles;
  for (size_t k = 0; k < styles.size(); ++k) styles[k] = style_now(d, o, k, view.time_s);
  lamp_levels(*l.light, styles, &l.levels);
  if (!l.light->world.scene.dome) {
    l.sky.reset();
  } else if (!l.sky ||
             (o.living_sky > 0 && (dt <= 0 || std::fabs(view.time_s - l.sky_s) >= kSkyEveryS))) {
    l.sky_s = view.time_s;
    const r::SkyLampSpec lamp = sky_lamp_spec(o.living_sky);
    const r::SkyLight& now = r::update_sky_lamp(l.sky_lamp, view, lamp);
    l.sky = sky_on_map(now, view, o.sky_tint);
    r::set_relight_sky(l.relight, *l.sky);
    // A door that stands still keeps its light until the sky over it has changed.
    const auto level = static_cast<float>(now.level);
    if (std::fabs(level - l.rooms_sky) > kSkyMoved * std::max(level, l.rooms_sky)) {
      l.rooms.clear();
      l.rooms_sky = level;
    }
  }
  l.relight.settings.bright = float(o.living_bright);
  l.relight.settings.dark = float(o.living_dark);
  l.relight.settings.still_view = o.mirror_level;  // what a mirror of the level alone reads
  l.relight.settings.pairs_a_figure = uint32_t(std::max(o.living_shades, 0));
  r::set_relight_levels(l.relight, l.levels);
  r::set_relight_glows(l.relight, l.glows);
  sway_fires(d, o, view.time_s);
  l.figures.clear();
  std::copy_n(&view.eye[0], 3, l.eye);
  seat_movers(d, view);
  place_doors(d);
}

void prepare_bsp_living(gpu::Device& device, BspDraw& d, std::span<const bake::Light> guests,
                        std::span<const r::RelightFigure> figures, const r::FrameUniforms* seen) {
  GE_ZONE("bsp.living");
  BspLiving& l = *d.living;
  light_movers(l, guests);
  l.figures.insert(l.figures.end(), figures.begin(), figures.end());
  r::prepare_relight(device, l.relight, guests, l.figures, seen, l.doors);
}

void encode_bsp_living(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder) {
  if (!d.living || !d.living->light) return;
  r::encode_relight(d.living->relight, pipelines, d.trace, rec, encoder);
}

void draw_living_faces(const BspDraw& d, const gpu::PipelineSet& pipelines,
                       wgpu::RenderPassEncoder& pass, const r::FrameGroup& frame, bool culled,
                       const BspShare* share, bool still) {
  if (d.range[kSolid][1] == 0) return;
  const BspLiving& l = *d.living;
  pass.SetPipeline(pipelines.render(l.p_solid[d.options.clear_air ? 1 : 0]));
  pass.SetBindGroup(0, frame.walls);
  if (d.pages) pass.SetBindGroup(1, d.pages->group());
  pass.SetBindGroup(2, l.group);
  pass.SetBindGroup(3, still ? l.relight.still_group : l.relight.group);
  pass.SetVertexBuffer(0, d.vertices);
  pass.SetVertexBuffer(1, l.places);
  pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
  if (share != nullptr)
    for (const auto& [first, count] : share->runs[kSolid]) pass.DrawIndexed(count, 1, first, 0, 0);
  else if (culled)
    pass.DrawIndexedIndirect(d.cull.args, cull_args_at(kSolid));
  else
    pass.DrawIndexed(d.range[kSolid][1], 1, d.range[kSolid][0], 0, 0);
  if (l.curve_vertices > 0 && (share == nullptr || share->loose)) {
    pass.SetVertexBuffer(0, l.curve_corners);
    pass.SetVertexBuffer(1, l.curves);
    pass.Draw(l.curve_vertices, 1, 0, 1);
    pass.SetVertexBuffer(0, d.vertices);
  }
  // The depth of the frame's own cull holds only what it drew, so the whole list may go: a door out
  // of sight meets no depth of its own.
  if (l.other_indices > 0) {
    pass.SetPipeline(pipelines.render(l.p_other[d.options.clear_air ? 1 : 0]));
    pass.SetVertexBuffer(1, l.places);
    pass.SetIndexBuffer(l.others, wgpu::IndexFormat::Uint32);
    pass.DrawIndexed(l.other_indices);
    pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
  }
  // The groups every other kind is drawn with.
  pass.SetBindGroup(0, world_frame(d, frame));
  pass.SetBindGroup(1, d.trace.group);
  pass.SetBindGroup(2, d.group);
  if (d.pages) pass.SetBindGroup(3, d.pages->group());
}

}  // namespace ge::bsp::app
