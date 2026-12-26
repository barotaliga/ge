// The light entities read off a map's entity text, and each as a bake's light.
//
// ge:summary Defines light_entities, bake_light_of, map_bake_lights and panel_lights
// ge:keywords bsp brush light-entity bake-light colour reach delay falloff spotlight cone
// ge:skill brush
// ge:test tests/brush_lights_test.cpp
#include "brush/lights.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <span>
#include <string>

#include "brush/fittings.hpp"
#include "core/libm/libm.hpp"

namespace ge::brush {

namespace libm = core::libm;

namespace {

double number(const std::string& s, double fallback) {
  if (s.empty()) return fallback;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  return end == s.c_str() ? fallback : v;
}

constexpr double kDeg = 3.14159265358979323846 / 180;
// The distance, map units at a `wait` of 1, a falling light's value is matched at.
constexpr double kMatchUnits = 128;
constexpr double kMatchLeast = 16, kMatchMost = 512;  // units: a target's, for one of no fall-off
constexpr double kFlame[3] = {1.0, 0.56, 0.24};       // a flame's hue
constexpr double kMostLight = 255;                    // what a lightmap holds
constexpr double kSpotSizeM = 0.1;                    // m: how big an aimed light is
// A bake light's near limit (bake::Light::core) as a share of half its reach: 1 / sqrt(2) puts its
// light at the wall it stands on at three times its light at half its reach, where the classic's
// straight fall-off has two.
constexpr double kCoreOfHalf = 0.70710678118654752;
// The light kinds by `delay`.
enum Falloff : uint8_t {
  kLinear = 0,
  kInverse = 1,
  kInverse2 = 2,
  kNone = 3,
  kFloor = 4,
  kInverse2Eased = 5
};

bool vec3(const std::string& s, double v[3]) {
  return std::sscanf(s.c_str(), "%lf %lf %lf", &v[0], &v[1], &v[2]) == 3;
}

// A direction in the file's frame to the engine's, unit length (false when it has none).
bool engine_dir(const double q[3], double out[3]) {
  double a[3], b[3];
  const float zero[3] = {0, 0, 0}, f[3] = {float(q[0]), float(q[1]), float(q[2])};
  to_engine(zero, a);
  to_engine(f, b);
  double len = 0;
  for (int k = 0; k < 3; ++k) len += (b[k] - a[k]) * (b[k] - a[k]);
  len = std::sqrt(len);
  if (!(len > 0)) return false;
  for (int k = 0; k < 3; ++k) out[k] = (b[k] - a[k]) / len;
  return true;
}

// A version 47 map's light, as its compile reads it (lights.hpp).
struct Light47 {
  double value = 300;
  bool straight = true;  // falls in a straight line, else by the distance's square
  double fade = 1;       // straight: how many times as fast
};

// False for one that lights no wall: a figures' own (`lightJunior`), and one that takes light away.
bool read_47(const Entity& e, Light47* out) {
  constexpr int kSquare = 1, kDarkCone = 4, kDark = 8;
  if (e.get("classname") == "lightJunior") return false;
  const int flags = int(number(e.get("spawnflags"), 0));
  if ((flags & (e.get("target").empty() ? kDark : kDarkCone)) != 0) return false;
  double v = number(e.get("light"), 0);
  if (v == 0) v = number(e.get("_light"), 0);
  out->value = v == 0 ? 300 : v;
  out->straight = (flags & kSquare) == 0;
  std::string fade = e.get("fade");
  std::replace(fade.begin(), fade.end(), ',', '.');  // one map writes 0,25
  if (const double f = number(fade, 1); out->straight && f > 0) out->fade = std::max(f, 0.05);
  return out->value > 0;
}

// The cone of a 46 or 47 map's light aimed from `dist` units off: the cosines of its full part and
// of its edge.
void cone_46(const Entity& e, double dist, double cosine[2]) {
  const double wide = std::max(number(e.get("radius"), 64), 1.0) + 16;
  cosine[0] = libm::cos(libm::atan2(std::max(wide - 32, 0.0), dist));
  cosine[1] = libm::cos(libm::atan2(wide, dist));
}

constexpr double kPointScale = 7500;         // a 46 or 47 map's `light` to its strength
constexpr double kLinearScale = 1.0 / 8000;  // and to its straight light's

}  // namespace

std::vector<LightEntity> light_entities(const Map& map) {
  // Where each `targetname` stands, for the lights aimed at one.
  std::map<std::string, std::array<double, 3>> named;
  for (const Entity& e : map.entities) {
    double o[3];
    const std::string& name = e.get("targetname");
    if (!name.empty() && vec3(e.get("origin"), o)) named[name] = {o[0], o[1], o[2]};
  }
  std::vector<LightEntity> out;
  for (const Entity& e : map.entities) {
    const std::string& cls = e.get("classname");
    if (cls.rfind("light", 0) != 0) continue;
    double o[3];
    if (!vec3(e.get("origin"), o)) continue;
    Light47 as47;
    const bool is47 = map.version == 47;
    if (is47 && !read_47(e, &as47)) continue;
    const int falloff =
        is47 ? (as47.straight ? kLinear : kInverse2) : int(number(e.get("delay"), kLinear));
    if (falloff == kFloor || !e.get("_surface").empty()) continue;
    LightEntity l;
    l.entity = size_t(&e - map.entities.data());
    l.fitted = !e.get(kFittedKey).empty();
    const float f[3] = {float(o[0]), float(o[1]), float(o[2])};
    to_engine(f, l.pos);
    l.value = number(e.get("light"), 300);
    double wait = std::max(number(e.get("wait"), 1), 0.1);
    if (is47) {
      // Straight: from its value to nothing at value / fade. By the square: its value there.
      wait = as47.fade;
      l.value = as47.value * kPointScale *
                (as47.straight ? kLinearScale : 1 / (kMatchUnits * kMatchUnits));
      l.gain = 1 / (wait * wait);
    }
    l.reach = l.value / wait * kUnitM;
    if (falloff != kLinear && l.value > 0) {
      // The value at kMatchUnits / wait units, matched there by an inverse square: the strength a
      // metre off, value / 128 times that distance squared, over the straight one's
      // (value / 256 times its half reach squared, value^3 kUnitM^2 / 1024).
      double at = kMatchUnits / wait;
      if (falloff == kNone) {
        l.value = std::min(l.value, kMostLight);
        at = kMatchUnits;
        if (const auto t = named.find(e.get("target")); t != named.end()) {
          double d2 = 0;
          for (size_t k = 0; k < 3; ++k) d2 += (t->second[k] - o[k]) * (t->second[k] - o[k]);
          at = std::clamp(std::sqrt(d2), kMatchLeast, kMatchMost);
        }
      }
      l.match_m = at * kUnitM;
      // Level as far as its match with no fall-off; one brighter than a lightmap holds is white
      // that much farther out.
      l.near_m = falloff == kNone
                     ? l.match_m
                     : l.match_m * kCoreOfHalf * std::sqrt(std::max(l.value / kMostLight, 1.0));
      l.gain = 8 * at * at / (l.value * l.value);
      if (falloff == kInverse2Eased) l.soft_m = at * kUnitM;
      // Its window (1.5 reaches) ends where it gives what a straight light's does at the end of
      // its own (value / 2304 of 128): 1.5 reaches is sqrt(18) times the match's distance.
      l.reach = std::min(std::sqrt(18.0) * at * kUnitM / 1.5, 64.0);
    }
    l.torch = cls.find("torch") != std::string::npos || e.get(kFittedKey) == kFittedTorch;
    l.flame = l.torch || cls.find("flame") != std::string::npos;
    l.large = l.flame && !l.torch && cls.find("large") != std::string::npos;
    l.globe = cls.find("globe") != std::string::npos;
    l.style = int(number(e.get("style"), 0));
    static const double kBulb[3] = {1.0, 0.8, 0.58}, kTube[3] = {0.86, 0.95, 1.0};
    const double* kind = l.flame ? kFlame : cls.find("fluoro") != std::string::npos ? kTube : kBulb;
    double c[3] = {kind[0], kind[1], kind[2]}, given[3];
    // `_color`: the map's own, 0..255 or 0..1.
    if (vec3(e.get("_color"), given) && given[0] + given[1] + given[2] > 0) {
      const double scale = std::max({given[0], given[1], given[2]}) > 1 ? 1 / 255.0 : 1;
      for (int k = 0; k < 3; ++k) c[k] = std::max(given[k], 0.0) * scale;
      l.own_colour = true;
    }
    const double luma = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    for (int k = 0; k < 3; ++k) l.colour[k] = luma > 0 ? c[k] / luma : 1;
    // The spot: aimed by `mangle` or at its `target`.
    double aim[3], m[3];
    bool aimed = false;
    if (vec3(e.get("mangle"), m)) {
      const double yaw = m[0] * kDeg, pitch = m[1] * kDeg;
      const double q[3] = {libm::cos(pitch) * libm::cos(yaw), libm::cos(pitch) * libm::sin(yaw),
                           libm::sin(pitch)};
      aimed = engine_dir(q, aim);
    } else if (const auto t = named.find(e.get("target")); t != named.end()) {
      const double q[3] = {t->second[0] - o[0], t->second[1] - o[1], t->second[2] - o[2]};
      aimed = engine_dir(q, aim);
    }
    if (aimed) {
      const double cone = std::clamp(number(e.get("angle"), 40), 1.0, 179.0);
      double soft = number(e.get("_softangle"), 0);
      if (!(soft > 0 && soft < cone)) soft = 0;
      l.spot = true;
      for (int k = 0; k < 3; ++k) l.dir[k] = aim[k];
      l.cone_cos[0] = libm::cos(soft / 2 * kDeg);
      l.cone_cos[1] = libm::cos(cone / 2 * kDeg);
      if (const auto t = named.find(e.get("target")); is47 && t != named.end()) {
        double d2 = 0;
        for (size_t k = 0; k < 3; ++k) d2 += (t->second[k] - o[k]) * (t->second[k] - o[k]);
        cone_46(e, std::max(std::sqrt(d2), 1.0), l.cone_cos);
      }
    }
    out.push_back(l);
  }
  // The pale ones of the flames burn as flames (lights.hpp).
  const auto lies_by = [](const LightEntity& l, const LightEntity& o) {
    double d2 = 0;
    for (int k = 0; k < 3; ++k) d2 += (o.pos[k] - l.pos[k]) * (o.pos[k] - l.pos[k]);
    return d2 < kByFlameM * kByFlameM;
  };
  const auto by_flame = [&](const LightEntity& l) {
    if (l.flame || !l.spot) return l.flame;
    return std::any_of(out.begin(), out.end(),
                       [&](const LightEntity& o) { return o.flame && lies_by(l, o); });
  };
  const double luma = 0.2126 * kFlame[0] + 0.7152 * kFlame[1] + 0.0722 * kFlame[2];
  for (LightEntity& l : out) {
    const auto [least, most] = std::minmax({l.colour[0], l.colour[1], l.colour[2]});
    if (most > 0 && 1 - least / most < kPaleTint && by_flame(l))
      for (int k = 0; k < 3; ++k) l.colour[k] = kFlame[k] / luma;
  }
  return out;
}

bake::Light bake_light_of(const LightEntity& l, double strength) {
  bake::Light b;
  for (int k = 0; k < 3; ++k) b.pos[k] = l.pos[k];
  // Half of where a straight one ends (its `gain`: how a 47 map's `fade` moves that end).
  const double half = l.value * kUnitM / 2 * (l.match_m > 0 ? 1 : std::sqrt(l.gain));
  // The near limit: within it the light no longer grows as one over the distance's square, so
  // a torch on a wall lights it about as brightly as the classic's straight fall-off does there
  // (half again its brightest) and not a white blot; the strength grows to keep the match at half
  // the reach.
  b.core = l.near_m > 0 ? l.near_m : half * kCoreOfHalf;
  const double match = l.match_m > 0 ? l.match_m : half, near = std::min(b.core, match);
  const double at1 =
      l.value / (l.match_m > 0 ? 128.0 : 256.0) * (match * match + near * near) * strength;
  for (int k = 0; k < 3; ++k) b.colour[k] = l.colour[k] * at1;
  b.reach = l.reach * 1.5;
  b.radius = std::max(l.spot ? kSpotSizeM : 0.2, l.soft_m);
  if (l.spot) {
    b.kind = bake::LightKind::spot;
    for (int k = 0; k < 3; ++k) b.dir[k] = l.dir[k];
    b.cone_cos[0] = l.cone_cos[0];
    b.cone_cos[1] = l.cone_cos[1];
  }
  return b;
}

std::vector<bake::Light> map_bake_lights(const Map& map, double strength) {
  std::vector<bake::Light> out;
  for (const LightEntity& l : light_entities(map)) out.push_back(bake_light_of(l, strength));
  return out;
}

// ---- the third family (46) ---------------------------------------------------------------------

namespace {

// The bake's unit is a lightmap byte of 128; a map unit is kUnitM metres.
constexpr double kPerByte = 1.0 / 128;
constexpr double kNearUnits = 16;          // no nearer than this, as the compile holds it
constexpr double kAreaScale = 0.25;        // a face's strength x area to its light's
constexpr double kSkyScale = 0.75;         // a lit sky's strength to the open sky's light
constexpr double kBacksplashShare = 0.05;  // a whole face's light thrown from in front of it
constexpr double kBacksplashUnits = 23;    // that far out
constexpr double kReachMax = 64;           // m

// How long the arrow `a` is: the square root of its dot with itself.
double reach_of(const double a[3]) {
  double sq = 0;
  for (int k = 0; k < 3; ++k) sq += a[k] * a[k];
  return std::sqrt(sq);
}

// A point light of `strength` (bytes at one unit squared) at `at` (file frame) in `colour`, as
// the bake's: one over the distance's square, held at `near_units`, fading out where it gives
// about one byte.
bake::Light point_46(const double at[3], const double colour[3], double strength,
                     double near_units) {
  bake::Light b;
  const float f[3] = {float(at[0]), float(at[1]), float(at[2])};
  to_engine(f, b.pos);
  const double s = strength * kUnitM * kUnitM * kPerByte;
  for (int k = 0; k < 3; ++k) b.colour[k] = colour[k] * s;
  b.core = near_units * kUnitM;
  b.radius = std::min(0.1, b.core);
  b.reach = std::min(1.2 * std::sqrt(std::max(strength, 1.0)) * kUnitM, kReachMax);
  return b;
}

void sub3(const float a[3], const float b[3], double out[3]) {
  for (int k = 0; k < 3; ++k) out[k] = double(a[k]) - double(b[k]);
}

// A triangle cut at its longest edge's middle until every edge is at most `piece` units; each
// piece's area and middle handed on.
template <class Each>
void cut_triangle(const double a[3], const double b[3], const double c[3], double piece, int depth,
                  Each&& each) {
  const double* p[3] = {a, b, c};
  double longest = 0;
  int at = 0;
  for (int i = 0; i < 3; ++i) {
    const double* u = p[i];
    const double* v = p[(i + 1) % 3];
    const double e[3] = {v[0] - u[0], v[1] - u[1], v[2] - u[2]};
    const double l = reach_of(e);
    if (l > longest) longest = l, at = i;
  }
  if (longest <= piece || depth >= 16) {
    const double e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const double x[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                         e1[0] * e2[1] - e1[1] * e2[0]};
    const double mid[3] = {(a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3,
                           (a[2] + b[2] + c[2]) / 3};
    each(reach_of(x) / 2, mid);
    return;
  }
  const double* u = p[at];
  const double* v = p[(at + 1) % 3];
  const double* w = p[(at + 2) % 3];
  const double m[3] = {(u[0] + v[0]) / 2, (u[1] + v[1]) / 2, (u[2] + v[2]) / 2};
  cut_triangle(u, m, w, piece, depth + 1, each);
  cut_triangle(m, v, w, piece, depth + 1, each);
}

}  // namespace

Map46Lights map46_bake_lights(const Map& map, std::span<const SurfaceLight> by_texture,
                              const Sun* sun) {
  Map46Lights out;
  // Where each `targetname` stands, for the lights aimed at one.
  std::map<std::string, std::array<double, 3>> named;
  for (const Entity& e : map.entities) {
    double o[3];
    const std::string& name = e.get("targetname");
    if (!name.empty() && vec3(e.get("origin"), o)) named[name] = {o[0], o[1], o[2]};
  }
  for (const Entity& e : map.entities) {
    if (e.get("classname").rfind("light", 0) != 0) continue;
    double o[3];
    if (!vec3(e.get("origin"), o)) continue;
    double v = number(e.get("light"), 0);
    if (v == 0) v = number(e.get("_light"), 0);
    if (v == 0) v = 300;
    Light47 as47;
    const bool is47 = map.version == 47;
    if (is47 && !read_47(e, &as47)) continue;
    if (is47) v = as47.value;
    const bool straight = is47 ? as47.straight : (int(number(e.get("spawnflags"), 0)) & 1) != 0;
    double colour[3] = {1, 1, 1}, given[3];
    if (vec3(e.get("_color"), given)) {
      const double top = std::max({given[0], given[1], given[2]});
      if (top > 0)
        for (int k = 0; k < 3; ++k) colour[k] = std::max(given[k], 0.0) / top;
    }
    out.entities++;
    bake::Light b;
    if (straight) {
      // Straight: the first game's own fall-off at the compile's scale.
      LightEntity l;
      const float f[3] = {float(o[0]), float(o[1]), float(o[2])};
      to_engine(f, l.pos);
      l.value = v * kPointScale * kLinearScale;
      l.reach = l.value / as47.fade * kUnitM;
      l.gain = 1 / (as47.fade * as47.fade);
      const double luma = 0.2126 * colour[0] + 0.7152 * colour[1] + 0.0722 * colour[2];
      for (int k = 0; k < 3; ++k) l.colour[k] = luma > 0 ? colour[k] / luma : 1;
      b = bake_light_of(l);
      if (!is47) {
        out.lights.push_back(b);
        continue;
      }
    } else {
      b = point_46(o, colour, v * kPointScale, kNearUnits);
    }
    if (const auto t = named.find(e.get("target")); t != named.end()) {
      const double q[3] = {t->second[0] - o[0], t->second[1] - o[1], t->second[2] - o[2]};
      double aim[3];
      const double dist = std::max(reach_of(q), 1.0);
      if (engine_dir(q, aim)) {
        b.kind = bake::LightKind::spot;
        for (int k = 0; k < 3; ++k) b.dir[k] = aim[k];
        cone_46(e, dist, b.cone_cos);
      }
    }
    out.lights.push_back(b);
  }
  // The faces that light.
  for (const Surface& s : map.surfaces) {
    if (s.texture >= by_texture.size() || s.count < 3) continue;
    const SurfaceLight& sl = by_texture[s.texture];
    if (!(sl.strength > 0)) continue;
    if (sl.sky) {
      for (int k = 0; k < 3; ++k)
        out.sky[k] = std::max(out.sky[k], float(sl.colour[k] * sl.strength * kSkyScale * kPerByte));
      continue;
    }
    const double piece = sl.subdivide > 0 ? std::min(sl.subdivide, kPieceUnits) : kPieceUnits;
    double total = 0, centre[3] = {0, 0, 0}, normal[3] = {0, 0, 0}, lo[3], hi[3];
    for (int k = 0; k < 3; ++k) lo[k] = 1e30, hi[k] = -1e30;
    for (uint32_t t = 0; t + 2 < s.count; t += 3) {
      const Vertex* p[3];
      double q[3][3];
      for (int i = 0; i < 3; ++i) {
        p[i] = &map.vertices[map.indices[s.first + t + uint32_t(i)]];
        for (int k = 0; k < 3; ++k) {
          q[i][k] = p[i]->pos[k];
          lo[k] = std::min(lo[k], q[i][k]);
          hi[k] = std::max(hi[k], q[i][k]);
        }
      }
      // The way the face looks: its corners' normals (the file's frame), else its winding.
      double n[3] = {0, 0, 0};
      for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) n[k] += p[i]->nrm[k];
      if (!(reach_of(n) > 0)) {
        double e1[3], e2[3];
        sub3(p[1]->pos, p[0]->pos, e1);
        sub3(p[2]->pos, p[0]->pos, e2);
        n[0] = e1[1] * e2[2] - e1[2] * e2[1];
        n[1] = e1[2] * e2[0] - e1[0] * e2[2];
        n[2] = e1[0] * e2[1] - e1[1] * e2[0];
      }
      const double nl = reach_of(n);
      if (!(nl > 0)) continue;
      for (double& x : n) x /= nl;
      double aim[3];
      if (!engine_dir(n, aim)) continue;
      cut_triangle(q[0], q[1], q[2], piece, 0, [&](double area, const double mid[3]) {
        if (!(area > 0)) return;
        total += area;
        for (int k = 0; k < 3; ++k) {
          centre[k] += mid[k] * area;
          normal[k] += n[k] * area;
        }
        // A unit out in front of the face, as the compile sets it.
        const double at[3] = {mid[0] + n[0], mid[1] + n[1], mid[2] + n[2]};
        const double near_units = std::max(std::sqrt(area / 3.14159265358979323846), 4.0);
        bake::Light b = point_46(at, sl.colour, sl.strength * area * kAreaScale, near_units);
        b.kind = bake::LightKind::spot;  // lit in front only, falling toward the face's edge-on
        for (int k = 0; k < 3; ++k) b.dir[k] = aim[k];
        b.cone_cos[0] = 1;
        b.cone_cos[1] = 0;
        out.lights.push_back(b);
        out.pieces++;
      });
    }
    // A face the compile left whole throws a little light from in front of it.
    const double span = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
    const double whole = sl.subdivide > 0 ? sl.subdivide : 999;
    const double nl = reach_of(normal);
    if (total > 0 && span <= whole && nl > 0) {
      double at[3];
      for (int k = 0; k < 3; ++k) at[k] = centre[k] / total + normal[k] / nl * kBacksplashUnits;
      out.lights.push_back(
          point_46(at, sl.colour, sl.strength * total * kAreaScale * kBacksplashShare, kNearUnits));
      out.backsplash++;
    }
  }
  // The sky's sun: from its yaw and elevation, its light falling the other way.
  if (sun != nullptr && sun->set && sun->intensity > 0) {
    const double c[3] = {sun->colour[0], sun->colour[1], sun->colour[2]};
    const double cl = reach_of(c);
    if (cl > 0) {
      const double a = sun->degrees * kDeg, el = sun->elevation * kDeg;
      const double to_sun[3] = {libm::cos(a) * libm::cos(el), libm::sin(a) * libm::cos(el),
                                libm::sin(el)};
      double dir[3];
      if (engine_dir(to_sun, dir)) {
        bake::Light b;
        b.kind = bake::LightKind::sun;
        for (int k = 0; k < 3; ++k) {
          b.dir[k] = -dir[k];
          b.colour[k] = c[k] / cl * sun->intensity * kPerByte;
        }
        b.radius = 0.0047;  // the sun's angular radius, rad
        out.lights.push_back(b);
      }
    }
  }
  return out;
}

// ---- the panels (38) --------------------------------------------------------------------------

std::vector<Panel> lit_panels(const Map& map, std::span<const uint8_t> lit, double piece) {
  std::vector<Panel> panels;
  uint32_t first = 0, count = uint32_t(map.surfaces.size());
  if (!map.models.empty()) {
    first = std::min(map.models[0].first_surface, count);
    count = std::min(map.models[0].surface_count, count - first);
  }
  constexpr double kSameWay = 0.9;  // cos 25 degrees
  // A face (or a piece of one) joined to a panel of its texture facing its way whose middle is near
  // its own. Its centre and normal are sums yet, weighed by its area.
  const auto join = [&](const Panel& f) {
    if (!(f.area > 0) || !(reach_of(f.normal) > 0)) return;
    for (Panel& q : panels) {
      if (q.texture != f.texture) continue;
      const double cos_n =
          (q.normal[0] * f.normal[0] + q.normal[1] * f.normal[1] + q.normal[2] * f.normal[2]) /
          (reach_of(q.normal) * reach_of(f.normal));
      double gap[3];
      for (int a = 0; a < 3; ++a) gap[a] = q.centre[a] / q.area - f.centre[a] / f.area;
      if (cos_n < kSameWay || reach_of(gap) > kPanelJoinUnits) continue;
      q.area += f.area;
      q.faces += f.faces;
      q.given += f.given;
      for (int a = 0; a < 3; ++a) {
        q.centre[a] += f.centre[a];
        q.normal[a] += f.normal[a];
      }
      return;
    }
    panels.push_back(f);
  };
  for (uint32_t i = first; i < first + count; ++i) {
    const Surface& s = map.surfaces[i];
    if (s.texture >= lit.size() || lit[s.texture] == 0 || s.count < 3) continue;
    if (s.kind == SurfaceKind::sky) continue;
    if (piece > 0 && map.family == Family::v38 && s.lamp <= 0) continue;
    Panel f;
    f.texture = s.texture;
    f.faces = 1;
    for (uint32_t k = 0; k + 2 < s.count; k += 3) {
      const Vertex* p[3];
      for (int c = 0; c < 3; ++c) p[c] = &map.vertices[map.indices[s.first + k + uint32_t(c)]];
      double e1[3], e2[3];
      sub3(p[1]->pos, p[0]->pos, e1);
      sub3(p[2]->pos, p[0]->pos, e2);
      // The way the face looks: its winding's normal, turned to its corners' normals' side.
      double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                     e1[0] * e2[1] - e1[1] * e2[0]};
      const double area = reach_of(n) / 2;
      double given[3] = {0, 0, 0};
      for (int c = 0; c < 3; ++c)
        for (int a = 0; a < 3; ++a) given[a] += p[c]->nrm[a];
      if (given[0] * n[0] + given[1] * n[1] + given[2] * n[2] < 0)
        for (double& x : n) x = -x;
      if (!(area > 0)) continue;
      if (piece > 0) {
        double q[3][3];
        for (int c = 0; c < 3; ++c)
          for (int a = 0; a < 3; ++a) q[c][a] = p[c]->pos[a];
        cut_triangle(q[0], q[1], q[2], piece, 0, [&](double part, const double mid[3]) {
          Panel cut;
          cut.texture = s.texture;
          cut.area = part;
          cut.given = part * s.lamp;
          for (int a = 0; a < 3; ++a) {
            cut.centre[a] = part * mid[a];
            cut.normal[a] = n[a] * part / area;
          }
          join(cut);
        });
        continue;
      }
      f.area += area;
      for (int a = 0; a < 3; ++a) {
        f.centre[a] += area * (double(p[0]->pos[a]) + p[1]->pos[a] + p[2]->pos[a]) / 3;
        f.normal[a] += n[a];  // twice the area long: the faces weighed by their area
      }
    }
    if (piece <= 0) join(f);
  }
  for (Panel& q : panels) {
    const double nl = reach_of(q.normal);
    for (int a = 0; a < 3; ++a) {
      q.centre[a] /= q.area;
      q.normal[a] /= nl;
    }
  }
  return panels;
}

std::vector<PanelLight> panel_lights(const Map& map) {
  std::vector<uint8_t> lit(map.textures.size(), 0);
  for (size_t t = 0; t < lit.size(); ++t) {
    const Texture& tex = map.textures[t];
    lit[t] = tex.lamp > 0 && !tex.sky && tex.liquid == Liquid::none;
  }
  const std::vector<Panel> panels = lit_panels(map, lit);
  std::vector<PanelLight> out;
  out.reserve(panels.size());
  for (const Panel& q : panels) {
    double at[3];
    for (int a = 0; a < 3; ++a) at[a] = q.centre[a] + q.normal[a] * kPanelOutUnits;
    PanelLight p;
    p.texture = q.texture;
    p.area = q.area;
    p.faces = q.faces;
    const float f[3] = {float(at[0]), float(at[1]), float(at[2])};
    to_engine(f, p.light.pos);
    const double lamp = double(map.textures[q.texture].lamp);
    p.light.value = std::clamp(kPanelScale * std::sqrt(lamp * q.area), kPanelLeast, kPanelMost);
    p.light.reach = p.light.value * kUnitM;
    // A bulb's warm white until the caller tints it by the panel's texture.
    static const double kBulb[3] = {1.0, 0.8, 0.58};
    const double luma = 0.2126 * kBulb[0] + 0.7152 * kBulb[1] + 0.0722 * kBulb[2];
    for (int a = 0; a < 3; ++a) p.light.colour[a] = kBulb[a] / luma;
    out.push_back(p);
  }
  return out;
}

bool lamp_model_47(const Map& map, const Surface& s) {
  return map.version == 47 && s.kind == SurfaceKind::mesh && s.texture < map.textures.size() &&
         map.textures[s.texture].name.starts_with("models/mapobjects/light/");
}

}  // namespace ge::brush
