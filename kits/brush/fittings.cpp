// Lamps where a map's lights hang in the air (fittings.hpp).
//
// ge:summary Defines fit_lamps: the ceiling or wall place for a light no lamp gives
// ge:keywords lamp fitting fit_lamps ceiling-lamp wall-lamp flat-place
// ge:skill brush
// ge:test tests/brush_fittings_test.cpp
#include "brush/fittings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <string_view>
#include <vector>

#include "bake/trace.hpp"
#include "brush/lights.hpp"

namespace ge::brush {

namespace {

using V3 = std::array<double, 3>;

constexpr double kOutlineM = 0.36;  // the lamps' outline round their middle, and a little
constexpr double kNarrowM = 0.22;   // a wall lamp's half width
constexpr double kFlatM = 0.02;     // how far a place may stray from its plane
constexpr double kStandM = 0.12;    // how far out the outline is held clear
constexpr double kFarM = 60;        // past any room
constexpr double kRoomM = 9.0;      // a passage or a small room: its lamp hangs at its middle
constexpr double kShiftM = 1.6;     // the farthest a ceiling lamp is drawn to the middle
constexpr double kRingM = 0.25;     // the rings of spots tried round the first
constexpr int kRings = 4;
constexpr double kUnderCeilingM = 0.5;      // a wall lamp's middle under the ceiling, at least
constexpr double kUnderCeilingFireM = 1.0;  // and a torch's: its flame stands 0.65 m
constexpr double kFixtureM = 1.2;    // a light this near a model set into the map is that model's
constexpr double kOwnLampM = 2.75;   // and this near a lamp a 47 map shows, that lamp's
constexpr double kPaleShare = 0.3;   // the least of a lamp's red and green to its brightest
constexpr double kFireGreen = 0.15;  // and of a fire's green to its red
constexpr double kWallCost = 0.6;    // m a wall is farther than it is: a ceiling is a lamp's place

V3 at(const V3& p, const V3& d, double k) {
  return {p[0] + d[0] * k, p[1] + d[1] * k, p[2] + d[2] * k};
}
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double apart(const V3& a, const V3& b) {
  const V3 d = at(a, b, -1);
  return std::sqrt(dot(d, d));
}
V3 v3(const double p[3]) { return {p[0], p[1], p[2]}; }

// Whether a 46 map's face shows its picture once and whole, two metres or more of it: a stained
// window, a carved relief, a banner. No one bolts a lamp to it.
bool shows_a_picture(const Map& map, const Surface& s) {
  constexpr double kSize = 2 / kUnitM, kWholeLeast = 0.9, kWholeMost = 1.1;
  double lo[5], hi[5];
  std::fill(lo, lo + 5, 1e30), std::fill(hi, hi + 5, -1e30);
  for (uint32_t i = 0; i < s.count; ++i) {
    const Vertex& v = map.vertices[map.indices[s.first + i]];
    const double at[5] = {v.pos[0], v.pos[1], v.pos[2], v.st[0], v.st[1]};
    for (int k = 0; k < 5; ++k) lo[k] = std::min(lo[k], at[k]), hi[k] = std::max(hi[k], at[k]);
  }
  const auto whole = [&](double shown) { return shown > kWholeLeast && shown < kWholeMost; };
  const double wide = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
  return whole(hi[3] - lo[3]) && whole(hi[4] - lo[4]) && wide >= kSize;
}

// Whether a 46 map's material of this name is a fire: a flame the modern look burns as gas
// (`flame_fire_name`), or one that keeps its picture: a candle's, a fireplace's, a torch's embers.
bool shows_fire(std::string_view name) {
  return flame_fire_name(name) || name.starts_with("textures/sfx/c_flame_") ||
         name.find("/fireplace") != name.npos || name.find("/torch_ember") != name.npos;
}

// Whether a version 47 map's face of this name stands in or before a wall and is none: a crate, a
// cabinet, a banner, a window.
bool no_wall_47(std::string_view name) {
  return name.find("/props/") != name.npos || name.find("window") != name.npos;
}

struct Box {
  V3 lo = {1e30, 1e30, 1e30}, hi = {-1e30, -1e30, -1e30};
  double apart(const V3& p) const {
    double sum = 0;
    for (size_t k = 0; k < 3; ++k) {
      const double off = std::max({lo[k] - p[k], p[k] - hi[k], 0.0});
      sum += off * off;
    }
    return std::sqrt(sum);
  }
};

// The lamps a version 47 map shows, a box a face: its lamps' models and its faces painted as lamps.
std::vector<Box> own_lamps_47(const Map& map) {
  std::vector<Box> out;
  if (map.version != 47) return out;
  for (const Surface& s : map.surfaces) {
    if (s.count == 0 || s.texture >= map.textures.size()) continue;
    if (!lamp_model_47(map, s) && !map.textures[s.texture].name.starts_with("textures/lights/"))
      continue;
    Box& b = out.emplace_back();
    for (uint32_t i = 0; i < s.count; ++i) {
      double p[3];
      to_engine(map.vertices[map.indices[s.first + i]].pos, p);
      for (size_t k = 0; k < 3; ++k)
        b.lo[k] = std::min(b.lo[k], p[k]), b.hi[k] = std::max(b.hi[k], p[k]);
    }
  }
  return out;
}

// Where a 46 map's own flames burn (`shows_fire`): engine m, one a face.
std::vector<V3> own_flames(const Map& map) {
  std::vector<V3> out;
  if (map.family != Family::v46) return out;
  for (const Surface& s : map.surfaces) {
    if (s.count == 0 || s.texture >= map.textures.size()) continue;
    if (!shows_fire(map.textures[s.texture].name)) continue;
    V3 mid = {0, 0, 0};
    for (uint32_t i = 0; i < s.count; ++i) {
      double p[3];
      to_engine(map.vertices[map.indices[s.first + i]].pos, p);
      mid = at(mid, v3(p), 1.0 / s.count);
    }
    out.push_back(mid);
  }
  return out;
}

// The map's faces to look along: which of them a lamp may be bolted to, and each one's normal.
struct Faces {
  bake::Bvh bvh;
  std::vector<uint8_t> takes;  // by triangle
  std::vector<V3> normal;      // by triangle, out of the face

  Faces(const Map& map, std::span<const TextureGlow> glows) {
    bake::Scene scene;
    for (const Vertex& v : map.vertices) {
      double p[3];
      to_engine(v.pos, p);
      for (const double x : p) scene.positions.push_back(static_cast<float>(x));
    }
    const uint32_t first = map.models.empty() ? 0 : map.models[0].first_surface;
    const uint32_t end =
        map.models.empty() ? uint32_t(map.surfaces.size()) : first + map.models[0].surface_count;
    for (uint32_t s = 0; s < map.surfaces.size(); ++s) {
      const Surface& sf = map.surfaces[s];
      const bool named = sf.texture < map.textures.size();
      const Liquid liquid = named ? map.textures[sf.texture].liquid : Liquid::none;
      if (liquid == Liquid::water) continue;  // light passes it
      const bool prop = named && map.version == 47 && no_wall_47(map.textures[sf.texture].name);
      // And a flame, a beam, a grate; but not a banner, or a lamp would stick out through it.
      if (named && map.textures[sf.texture].clear && !prop) continue;
      const bool plain =
          named && !prop && s >= first && s < end && sf.kind == SurfaceKind::planar &&
          liquid == Liquid::none && !map.textures[sf.texture].sky &&
          !map.textures[sf.texture].name.starts_with('{') &&
          !(map.family == Family::v46 && shows_a_picture(map, sf)) &&
          !(sf.alpha >= 0 && sf.alpha < 1) &&
          glow_of(map.textures[sf.texture],
                  sf.texture < glows.size() ? glows[sf.texture] : TextureGlow{}) == Glow::none;
      for (uint32_t i = 0; i + 3 <= sf.count; i += 3) {
        V3 corner[3], given = {0, 0, 0};
        for (uint32_t k = 0; k < 3; ++k) {
          const uint32_t v = map.indices[sf.first + i + k];
          scene.indices.push_back(v);
          double p[3], n[3];
          to_engine(map.vertices[v].pos, p);
          to_engine(map.vertices[v].nrm, n);
          corner[k] = v3(p);
          given = at(given, v3(n), 1);
        }
        V3 n = cross(at(corner[1], corner[0], -1), at(corner[2], corner[0], -1));
        const double len = std::sqrt(dot(n, n));
        const double sign = dot(n, given) < 0 ? -1 : 1;
        for (double& x : n) x = len > 0 ? x * sign / len : 0;
        normal.push_back(n);
        takes.push_back(plain && len > 0 ? 1 : 0);
      }
    }
    scene.tri_material.assign(scene.triangles(), 0);
    scene.tri_chart.assign(scene.triangles(), bake::kNoChart);
    scene.materials.push_back({});
    bvh = bake::build_bvh(scene);
  }

  static bake::Ray ray(const V3& from, const V3& way, double far) {
    bake::Ray r;
    for (size_t k = 0; k < 3; ++k) {
      r.o[k] = static_cast<float>(from[k]);
      r.d[k] = static_cast<float>(way[k]);
    }
    r.t_min = 1e-3f;
    r.t_max = static_cast<float>(far);
    return r;
  }
  bake::Hit along(const V3& from, const V3& way, double far) const {
    return bake::closest_hit(bvh, ray(from, way, far));
  }
  double way_clear(const V3& from, const V3& way, double far) const {
    const bake::Hit h = along(from, way, far);
    return h.hit() ? double(h.t) : far;
  }
  bool sees(const V3& from, const V3& to) const {
    return !bake::occluded(bvh, ray(from, at(to, from, -1), 0.999));
  }
};

struct Place {
  V3 pos, normal;
  bool ceiling = true;
};

// Whether a lamp lies flat at `p`, `half` wide along `across` and kOutlineM along `up`.
bool lies_flat(const Faces& f, const Place& p, const V3& across, const V3& up, double half) {
  const V3 back = {-p.normal[0], -p.normal[1], -p.normal[2]};
  const V3 middle = at(p.pos, p.normal, kStandM);
  for (int i = -1; i <= 1; ++i)
    for (int j = -1; j <= 1; ++j) {
      const V3 way = at(at({0, 0, 0}, across, i * half), up, j * kOutlineM);
      const V3 q = at(middle, way, 1);
      if ((i != 0 || j != 0) && !f.sees(middle, q)) return false;
      const bake::Hit h = f.along(q, back, kStandM + kFlatM);
      if (!h.hit() || f.takes[h.tri] == 0 || std::fabs(double(h.t) - kStandM) > kFlatM ||
          dot(f.normal[h.tri], p.normal) < 0.999)
        return false;
    }
  return true;
}

// The first fit spot at or round `p` (rings of kRingM), seen from the light at `from`.
bool settle(const Faces& f, const V3& from, Place* p) {
  // A wall lamp stands upright.
  const V3 up = p->ceiling ? V3{1, 0, 0} : V3{0, 1, 0};
  V3 across = cross(up, p->normal);
  const double len = std::sqrt(dot(across, across));
  if (!(len > 0.5)) return false;
  for (double& x : across) x /= len;
  const V3 along = cross(p->normal, across);
  const V3 first = p->pos;
  for (int ring = 0; ring <= kRings; ++ring)
    for (int i = -ring; i <= ring; ++i)
      for (int j = -ring; j <= ring; ++j) {
        if (std::max(std::abs(i), std::abs(j)) != ring) continue;
        p->pos = at(at(first, across, i * kRingM), along, j * kRingM);
        if (f.sees(from, at(p->pos, p->normal, kFitOutM)) &&
            lies_flat(f, *p, across, along, p->ceiling ? kOutlineM : kNarrowM))
          return true;
      }
  return false;
}

// How far `p`, under a ceiling, is moved along `way` to the middle of a room no wider than kRoomM.
double to_middle(const Faces& f, const V3& p, const V3& way) {
  const double ahead = f.way_clear(p, way, kFarM);
  const double behind = f.way_clear(p, {-way[0], -way[1], -way[2]}, kFarM);
  if (ahead + behind > kRoomM) return 0;
  const double move = (ahead - behind) / 2;
  return std::fabs(move) <= kShiftM ? move : 0;
}

bool ceiling_place(const Faces& f, const V3& light, Place* out, double* cost) {
  const bake::Hit h = f.along(light, {0, 1, 0}, kFitUpM);
  if (!h.hit() || f.normal[h.tri][1] > -0.999) return false;
  out->ceiling = true;
  out->normal = {0, -1, 0};
  const V3 over = at(light, {0, 1, 0}, double(h.t));
  const V3 under = at(over, out->normal, kFitOutM);
  const double dx = to_middle(f, under, {1, 0, 0}), dz = to_middle(f, under, {0, 0, 1});
  *cost = double(h.t);
  for (const V3& move : {V3{dx, 0, dz}, V3{dx, 0, 0}, V3{0, 0, dz}, V3{0, 0, 0}}) {
    out->pos = at(over, move, 1);
    if (settle(f, light, out)) return true;
  }
  return false;
}

bool wall_place(const Faces& f, const V3& light, bool torch, Place* out, double* cost) {
  const double aside = torch ? kTorchAsideM : kFitAsideM;
  const double lid = torch ? kUnderCeilingFireM : kUnderCeilingM;
  constexpr double kDiagonal = 0.70710678118654752;
  *cost = kFarM;
  for (int k = 0; k < 8; ++k) {
    constexpr double kWay[8][2] = {{1, 0},
                                   {0, 1},
                                   {-1, 0},
                                   {0, -1},
                                   {kDiagonal, kDiagonal},
                                   {-kDiagonal, kDiagonal},
                                   {-kDiagonal, -kDiagonal},
                                   {kDiagonal, -kDiagonal}};
    const V3 way = {kWay[k][0], 0, kWay[k][1]};
    const bake::Hit h = f.along(light, way, aside);
    if (!h.hit() || double(h.t) + kWallCost >= *cost) continue;
    const V3& n = f.normal[h.tri];
    if (std::fabs(n[1]) > 0.001 || dot(n, way) > -0.9) continue;
    Place p;
    p.ceiling = false;
    p.normal = n;
    p.pos = at(light, way, double(h.t));
    const V3 front = at(p.pos, n, kFitOutM);
    const double over = f.way_clear(front, {0, -1, 0}, kFarM);
    const double under = f.way_clear(front, {0, 1, 0}, kFarM);
    double rise = std::max(kFitHeadM - over, 0.0);
    if (over + under < kFitHeadM + lid) continue;
    if (under - rise < lid) rise = under - lid;
    p.pos[1] += rise;
    if (!settle(f, light, &p)) continue;
    *out = p;
    *cost = double(h.t) + kWallCost;
  }
  return *cost < kFarM;
}

// Whether `at` (engine m) stands within kFixtureM of a model set into the map (46): a chandelier, a
// torch's holder or a lamp the mapper put there for the light, whatever its material says. Or of a
// `corona` (47), the glare set round a flame or a lamp the map's own picture shows.
bool by_a_model(const Map& map, const V3& at) {
  for (const Entity& e : map.entities) {
    float f[3];
    if (e.get("classname") != "corona" ||
        std::sscanf(e.get("origin").c_str(), "%f %f %f", &f[0], &f[1], &f[2]) != 3)
      continue;
    double p[3];
    to_engine(f, p);
    if (apart(v3(p), at) < kFixtureM) return true;
  }
  for (const Surface& s : map.surfaces) {
    if (s.kind != SurfaceKind::mesh) continue;
    for (uint32_t i = 0; i < s.count; ++i) {
      double p[3];
      to_engine(map.vertices[map.indices[s.first + i]].pos, p);
      if (apart(v3(p), at) < kFixtureM) return true;
    }
  }
  return false;
}

// The value a light must have the least of to get a lamp (kFitLeast*). A version 47 map's straight
// lights and its few by the square are told alike by what they give 128 units off, as a 46 map's.
double told(const Map& map, const LightEntity& l) {
  constexpr double kOff = 128, kOf46 = kOff * kOff / 7500;
  if (map.version != 47) return l.value;
  if (l.match_m > 0) return l.value * kOf46;
  return l.value * std::max(1 - kOff * kUnitM / l.reach, 0.0) * kOf46;
}

// Whether a fitting could give a light of this colour: fire is redder than all else, and a lamp's
// glass is never deep red, green or blue.
bool could_give(const double c[3], bool torch) {
  const double top = std::max({c[0], c[1], c[2]});
  return torch ? c[0] >= top && c[1] >= kFireGreen * top : std::min(c[0], c[1]) >= kPaleShare * top;
}

}  // namespace

std::vector<LampFitting> fit_lamps(Map* map, std::span<const TextureGlow> glows, Fitting what) {
  std::vector<LampFitting> out;
  const std::vector<LightEntity> lights = light_entities(*map);
  const std::vector<Box> own = own_lamps_47(*map);
  const auto by_its_own = [&](const V3& p) {
    return by_a_model(*map, p) || std::any_of(own.begin(), own.end(),
                                              [&](const Box& b) { return b.apart(p) < kOwnLampM; });
  };
  const std::vector<SourcedLight> sorted = sort_lights(*map, lights_at(lights), glows);
  const bool torch = what == Fitting::torch;
  // 38 and 46: lit by their faces, the entities between them many and faint.
  const bool faces_light = map->family == Family::v38 || map->family == Family::v46;
  const double join = torch || faces_light ? kTorchJoinM : kFitJoinM;
  const double least = map->family == Family::v38   ? kFitLeast38
                       : map->family == Family::v46 ? kFitLeast46
                                                    : kFitLeast;
  std::vector<size_t> bare;  // the lights nothing near gives
  for (size_t i = 0; i < lights.size(); ++i) {
    const LightEntity& l = lights[i];
    const SourcedLight& s = sorted[i];
    if (l.spot || l.fitted || told(*map, l) < least) continue;
    if (faces_light && !could_give(l.colour, torch)) continue;
    const bool far =
        s.kind == LightSource::lamp && s.handed && apart(v3(l.pos), v3(s.at)) > kFitFarM;
    if ((s.kind == LightSource::fill || far) && !by_its_own(v3(l.pos))) bare.push_back(i);
  }
  if (bare.empty()) return out;
  std::stable_sort(bare.begin(), bare.end(), [&](size_t a, size_t b) {
    return told(*map, lights[a]) > told(*map, lights[b]);
  });
  const Faces faces(*map, glows);
  const std::vector<V3> flames = own_flames(*map);
  const auto by_a_fire = [&](const V3& from) {
    if (std::any_of(flames.begin(), flames.end(),
                    [&](const V3& f) { return apart(from, f) < join && faces.sees(from, f); }))
      return true;
    return std::any_of(lights.begin(), lights.end(), [&](const LightEntity& o) {
      return o.flame && apart(from, v3(o.pos)) < join && faces.sees(from, v3(o.pos));
    });
  };
  for (const size_t i : bare) {
    const LightEntity& l = lights[i];
    const V3 from = v3(l.pos);
    if (torch && by_a_fire(from)) continue;
    LampFitting* in = nullptr;
    double near = join;
    for (LampFitting& f : out) {
      const V3 lamp = at(v3(f.pos), v3(f.normal), kFitOutM);
      const double d = apart(from, lamp);
      if (d >= near || (!torch && f.style != l.style) || !faces.sees(from, lamp)) continue;
      near = d;
      in = &f;
    }
    if (in == nullptr) {
      Place up, side;
      double up_cost = 0, side_cost = 0;
      const bool has_up = !torch && ceiling_place(faces, from, &up, &up_cost);
      const bool has_side = wall_place(faces, from, torch, &side, &side_cost);
      if (!has_up && !has_side) continue;
      const Place& p = !has_side || (has_up && up_cost <= side_cost) ? up : side;
      const auto beside = [&](const LightEntity& o) {
        return o.flame && apart(p.pos, v3(o.pos)) < kTorchApartM;
      };
      if (by_its_own(p.pos)) continue;
      const auto by_flame = [&](const V3& o) { return apart(p.pos, o) < kTorchApartM; };
      if (torch && (std::any_of(lights.begin(), lights.end(), beside) ||
                    std::any_of(flames.begin(), flames.end(), by_flame)))
        continue;
      LampFitting f;
      std::copy_n(p.pos.data(), 3, f.pos);
      std::copy_n(p.normal.data(), 3, f.normal);
      std::copy_n(l.colour, 3, f.colour);
      f.ceiling = p.ceiling;
      f.cold = l.colour[2] > l.colour[0];
      f.style = l.style;
      f.torch = torch;
      out.push_back(f);
      in = &out.back();
    }
    ++in->lights;
    // The file's frame: z up, map units (to_engine turned back).
    const V3 lamp = at(v3(in->pos), v3(in->normal), kFitOutM);
    char origin[96];
    std::snprintf(origin, sizeof origin, "%.3f %.3f %.3f", lamp[0] / kUnitM, lamp[2] / kUnitM,
                  lamp[1] / kUnitM);
    auto& pairs = map->entities[l.entity].pairs;
    for (auto& [key, value] : pairs)
      if (key == "origin") value = origin;
    pairs.emplace_back(kFittedKey, torch ? kFittedTorch : "1");
  }
  return out;
}

}  // namespace ge::brush
