// A map's lights sorted by what the player can see shining (light_sources.hpp).
//
// ge:summary Defines glow_of, palette_glows, sort_lights, accent_lights and sourced_bake_lights
// ge:keywords light-sources fill-light handed nearest-source lamp-texture accent closest-point
// ge:skill brush
// ge:test tests/brush_light_sources_test.cpp
#include "brush/light_sources.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "bake/trace.hpp"
#include "brush/srgb.hpp"
#include "core/libm/libm.hpp"
#include "core/side_work.hpp"

namespace ge::brush {

namespace {

using V3 = std::array<double, 3>;

double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 add_scaled(const V3& a, const V3& b, double k) {
  return {a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k};
}
V3 cross(const V3& a, const V3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double length(const V3& a) { return std::sqrt(dot(a, a)); }

double luminance(const double c[3]) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

V3 engine_point(const float p[3]) {
  V3 out;
  to_engine(p, out.data());
  return out;
}

// The point of triangle abc nearest p (the triangle's regions, corners and edges first).
V3 closest_on_triangle(const V3& p, const V3& a, const V3& b, const V3& c) {
  const V3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
  const double d1 = dot(ab, ap), d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0) return a;
  const V3 bp = sub(p, b);
  const double d3 = dot(ab, bp), d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3) return b;
  const double vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0) return add_scaled(a, ab, d1 / (d1 - d3));
  const V3 cp = sub(p, c);
  const double d5 = dot(ab, cp), d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6) return c;
  const double vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0) return add_scaled(a, ac, d2 / (d2 - d6));
  const double va = d3 * d6 - d5 * d4;
  if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
    return add_scaled(b, sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6)));
  const double denom = 1 / (va + vb + vc);
  return add_scaled(add_scaled(a, ab, vb * denom), ac, vc * denom);
}

// A triangle a source may stand on: its corners, the way its face looks (unit) and its kind.
struct SourceTri {
  V3 a, b, c, n;
  V3 middle;  // of the whole face
  LightSource kind;
};

// The way a triangle of the map looks (unit, engine frame): its winding's normal turned to its
// corners' normals' side.
bool face_normal(const Map& map, uint32_t i0, const V3& a, const V3& b, const V3& c, V3* out) {
  V3 n = cross(sub(b, a), sub(c, a));
  V3 given = {0, 0, 0};
  for (uint32_t k = 0; k < 3; ++k) {
    const V3 q = engine_point(map.vertices[map.indices[i0 + k]].nrm);
    for (int x = 0; x < 3; ++x) given[size_t(x)] += q[size_t(x)];
  }
  if (dot(given, n) < 0)
    for (double& x : n) x = -x;
  const double len = length(n);
  if (!(len > 0)) return false;
  for (double& x : n) x /= len;
  *out = n;
  return true;
}

// The liquids that glow, so light a source (water passes light; a teleporter's is a doorway).
bool glowing_liquid(Liquid l) { return l == Liquid::lava || l == Liquid::slime; }

// The world's surfaces (model 0), first and count.
void world_surfaces(const Map& map, uint32_t* first, uint32_t* count) {
  *first = 0;
  *count = uint32_t(map.surfaces.size());
  if (!map.models.empty()) {
    *first = std::min(map.models[0].first_surface, *count);
    *count = std::min(map.models[0].surface_count, *count - *first);
  }
}

// The map's faces as a bake scene for the sight rays: every face but water's.
bake::Bvh sight_bvh(const Map& map) {
  bake::Scene scene;
  scene.positions.reserve(map.vertices.size() * 3);
  for (const Vertex& v : map.vertices) {
    const V3 p = engine_point(v.pos);
    for (const double x : p) scene.positions.push_back(float(x));
  }
  for (const Surface& s : map.surfaces) {
    const Liquid l =
        s.texture < map.textures.size() ? map.textures[s.texture].liquid : Liquid::none;
    if (s.kind == SurfaceKind::liquid && !glowing_liquid(l)) continue;
    for (uint32_t i = 0; i + 3 <= s.count; i += 3)
      for (uint32_t k = 0; k < 3; ++k) scene.indices.push_back(map.indices[s.first + i + k]);
  }
  scene.tri_material.assign(scene.triangles(), 0);
  scene.tri_chart.assign(scene.triangles(), bake::kNoChart);
  scene.materials.push_back({});
  return bake::build_bvh(scene);
}

bool sees(const bake::Bvh& bvh, const V3& from, const V3& to) {
  bake::Ray r;
  for (int k = 0; k < 3; ++k) {
    r.o[k] = float(from[size_t(k)]);
    r.d[k] = float(to[size_t(k)] - from[size_t(k)]);
  }
  r.t_min = 1e-3f;
  r.t_max = 0.999f;
  return !bake::occluded(bvh, r);
}

// Whether a light at `p`, in front of a face looking along `n` (unit), stands in a niche: the walls
// hem it in, to kNicheM, on more than half the ways along the face.
bool in_niche(const bake::Bvh& bvh, const V3& p, const V3& n) {
  const V3 up = std::fabs(n[1]) < 0.9 ? V3{0, 1, 0} : V3{1, 0, 0};
  V3 a = cross(up, n);
  const double len = length(a);
  for (double& x : a) x /= len;
  const V3 b = cross(n, a);
  int shut = 0;
  for (int i = -1; i <= 1; ++i)
    for (int j = -1; j <= 1; ++j) {
      if (i == 0 && j == 0) continue;
      const double r = i != 0 && j != 0 ? kNicheM * 0.7071 : kNicheM;
      if (!sees(bvh, p, add_scaled(add_scaled(p, a, i * r), b, j * r))) ++shut;
    }
  return shut > 4;
}

// Where a light handed to a face shines from: `at`, a little way out from it. A lamp let into a
// wall would light nothing but its own niche from there, so its light stands as far out as clears
// the niche's mouth.
V3 out_of_niche(const bake::Bvh& bvh, const V3& at, const V3& n) {
  constexpr int kSteps = 12;
  if (!in_niche(bvh, at, n)) return at;
  for (int i = 1; i <= kSteps; ++i) {
    const V3 q = add_scaled(at, n, kNicheDeepM * i / kSteps);
    if (!sees(bvh, at, q)) break;
    if (in_niche(bvh, q, n)) continue;
    const V3 clear = add_scaled(q, n, kOutM);
    return sees(bvh, q, clear) ? clear : q;
  }
  return at;
}

// The mouth of the hole a lamp's face is let into, on the way out along `n` from `on`, a point of
// the face: the last place the hole's walls still hem in. False for a face that is not sunk.
bool mouth_of(const bake::Bvh& bvh, const V3& on, const V3& n, V3* mouth) {
  constexpr int kSteps = 60;  // 2 cm each
  constexpr double kStepM = kNicheDeepM / kSteps;
  bool sunk = false;
  for (int i = 1; i <= kSteps; ++i) {
    const V3 q = add_scaled(on, n, kStepM * i);
    if (!in_niche(bvh, q, n)) return sunk;
    if (!sees(bvh, add_scaled(on, n, kStepM / 2), q)) return false;
    *mouth = q;
    sunk = true;
  }
  return false;
}

}  // namespace

Glow glow_of(const Texture& t, const TextureGlow& g) {
  if (t.sky || t.liquid != Liquid::none) return Glow::none;
  if (t.lamp > 0) return Glow::lamp;
  if (!(g.share >= kGlowLeast)) return Glow::none;
  return luminance(g.colour) >= kLampLuminance ? Glow::lamp : Glow::accent;
}

std::vector<TextureGlow> palette_glows(const Map& map, std::span<const uint8_t> palette,
                                       int fullbright_first) {
  std::vector<TextureGlow> out(map.textures.size());
  if (palette.size() < 768 || fullbright_first > 255) return out;
  for (size_t t = 0; t < map.textures.size(); ++t) {
    const std::vector<uint8_t>& px = map.textures[t].indexed;
    if (px.empty()) continue;
    double sum[3] = {0, 0, 0}, n = 0;
    for (const uint8_t ix : px) {
      if (int(ix) < fullbright_first) continue;
      for (int k = 0; k < 3; ++k) sum[k] += srgb_decode(palette[size_t(ix) * 3 + size_t(k)]);
      n += 1;
    }
    out[t].share = n / double(px.size());
    if (n > 0)
      for (int k = 0; k < 3; ++k) out[t].colour[k] = sum[k] / n;
  }
  return out;
}

std::vector<LightAt> lights_at(std::span<const LightEntity> lights) {
  std::vector<LightAt> out;
  out.reserve(lights.size());
  for (const LightEntity& l : lights) {
    LightAt a;
    for (int k = 0; k < 3; ++k) a.pos[k] = l.pos[k];
    a.reach = l.reach;
    a.fixture = l.flame || l.globe || l.fitted;
    a.aimed = l.spot;
    out.push_back(a);
  }
  return out;
}

std::vector<SourcedLight> sort_lights(const Map& map, std::span<const LightAt> lights,
                                      std::span<const TextureGlow> glows) {
  std::vector<SourcedLight> out(lights.size());
  // The triangles a source may stand on: lamp faces, sky faces, glowing pools' upper faces.
  std::vector<SourceTri> tris;
  for (const Surface& s : map.surfaces) {
    if (s.texture >= map.textures.size() || s.count < 3) continue;
    const Texture& t = map.textures[s.texture];
    LightSource kind;
    if (s.kind == SurfaceKind::sky || t.sky) {
      kind = LightSource::sky;
    } else if (s.kind == SurfaceKind::liquid) {
      if (!glowing_liquid(t.liquid)) continue;
      kind = LightSource::liquid;
    } else {
      const TextureGlow g = s.texture < glows.size() ? glows[s.texture] : TextureGlow{};
      if (glow_of(t, g) != Glow::lamp) continue;
      kind = LightSource::lamp;
    }
    const size_t first_tri = tris.size();
    for (uint32_t i = s.first; i + 3 <= s.first + s.count; i += 3) {
      SourceTri st{};
      st.a = engine_point(map.vertices[map.indices[i]].pos);
      st.b = engine_point(map.vertices[map.indices[i + 1]].pos);
      st.c = engine_point(map.vertices[map.indices[i + 2]].pos);
      if (!face_normal(map, i, st.a, st.b, st.c, &st.n)) continue;
      if (kind == LightSource::liquid && st.n[1] <= 0) continue;  // a pool lights from its top
      st.kind = kind;
      tris.push_back(st);
    }
    // The middle of the whole face, which each of its triangles carries.
    double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
    for (size_t j = first_tri; j < tris.size(); ++j)
      for (const V3* v : {&tris[j].a, &tris[j].b, &tris[j].c})
        for (int k = 0; k < 3; ++k) {
          lo[k] = std::min(lo[k], (*v)[size_t(k)]);
          hi[k] = std::max(hi[k], (*v)[size_t(k)]);
        }
    for (size_t j = first_tri; j < tris.size(); ++j)
      tris[j].middle = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
  }
  // The lamps first: a fixture, or a light at a lamp face's fitting.
  std::vector<size_t> lamps;
  for (size_t i = 0; i < lights.size(); ++i) {
    const V3 p = {lights[i].pos[0], lights[i].pos[1], lights[i].pos[2]};
    bool lamp = lights[i].fixture;
    for (size_t t = 0; t < tris.size() && !lamp; ++t) {
      if (tris[t].kind != LightSource::lamp) continue;
      lamp = length(sub(closest_on_triangle(p, tris[t].a, tris[t].b, tris[t].c), p)) <= kFixtureM;
    }
    for (int k = 0; k < 3; ++k) out[i].at[k] = p[size_t(k)];
    if (lamp) {
      out[i].kind = LightSource::lamp;
      if (!lights[i].aimed) lamps.push_back(i);
    }
  }
  if (tris.empty() && lamps.empty()) return out;
  const bake::Bvh bvh = sight_bvh(map);
  // A light in front of a lamp let into a wall shines from the hole's mouth, so the hole's sides
  // keep it off the wall round it.
  for (size_t i = 0; i < lights.size(); ++i) {
    if (out[i].kind != LightSource::lamp || lights[i].fixture || lights[i].aimed) continue;
    const V3 p = {lights[i].pos[0], lights[i].pos[1], lights[i].pos[2]};
    double best = kFixtureM;
    const SourceTri* face = nullptr;
    for (const SourceTri& t : tris) {
      if (t.kind != LightSource::lamp || dot(sub(p, t.a), t.n) <= 0) continue;
      const double d = length(sub(closest_on_triangle(p, t.a, t.b, t.c), p));
      if (d > best) continue;
      best = d;
      face = &t;
    }
    V3 mouth = {0, 0, 0};
    if (face == nullptr || !mouth_of(bvh, face->middle, face->n, &mouth)) continue;
    if (dot(sub(p, mouth), face->n) <= 0 || !sees(bvh, p, mouth)) continue;
    for (int k = 0; k < 3; ++k) out[i].at[k] = mouth[size_t(k)];
  }
  struct Candidate {
    double d;
    V3 at, n;  // n: the way its face looks; none for a lamp light
    LightSource kind;
    const SourcedLight* lamp = nullptr;  // the lamp light it is
  };
  std::vector<Candidate> cands;
  for (size_t i = 0; i < lights.size(); ++i) {
    if (out[i].kind == LightSource::lamp || lights[i].aimed) continue;
    const V3 p = {lights[i].pos[0], lights[i].pos[1], lights[i].pos[2]};
    const double reach = lights[i].reach;
    cands.clear();
    for (const SourceTri& t : tris) {
      // Only a face that looks toward the light can light where it stood.
      if (dot(sub(p, t.a), t.n) <= 0) continue;
      const V3 q = closest_on_triangle(p, t.a, t.b, t.c);
      const V3 at = add_scaled(q, t.n, kOutM);
      const double d = length(sub(at, p));
      if (d <= reach) cands.push_back({d, at, t.n, t.kind, nullptr});
    }
    for (const size_t l : lamps) {
      const V3 stands = {lights[l].pos[0], lights[l].pos[1], lights[l].pos[2]};
      const double d = length(sub(stands, p));
      if (d <= reach) cands.push_back({d, stands, {0, 0, 0}, LightSource::lamp, &out[l]});
    }
    const size_t tries = std::min(cands.size(), size_t(kSightTries));
    std::partial_sort(cands.begin(), cands.begin() + std::ptrdiff_t(tries), cands.end(),
                      [](const Candidate& a, const Candidate& b) { return a.d < b.d; });
    for (size_t c = 0; c < tries; ++c) {
      if (!sees(bvh, p, cands[c].at)) continue;
      out[i].kind = cands[c].kind;
      out[i].handed = true;
      if (cands[c].lamp != nullptr) {
        std::copy_n(cands[c].lamp->at, 3, out[i].at);
        break;
      }
      const V3 from = cands[c].kind == LightSource::lamp && length(cands[c].n) > 0
                          ? out_of_niche(bvh, cands[c].at, cands[c].n)
                          : cands[c].at;
      for (int k = 0; k < 3; ++k) out[i].at[k] = from[size_t(k)];
      break;
    }
  }
  return out;
}

std::vector<AccentLight> accent_lights(const Map& map, std::span<const TextureGlow> glows) {
  struct Spot {
    uint32_t texture = 0;
    double area = 0;                            // m^2
    V3 centre = {0, 0, 0}, normal = {0, 0, 0};  // area-weighted sums
  };
  std::vector<Spot> spots;
  uint32_t first = 0, count = 0;
  world_surfaces(map, &first, &count);
  constexpr double kSameWay = 0.9;  // cos 25 degrees
  for (uint32_t si = first; si < first + count; ++si) {
    const Surface& s = map.surfaces[si];
    if (s.texture >= map.textures.size() || s.count < 3 || s.kind != SurfaceKind::planar) continue;
    const TextureGlow g = s.texture < glows.size() ? glows[s.texture] : TextureGlow{};
    if (glow_of(map.textures[s.texture], g) != Glow::accent) continue;
    Spot f;
    f.texture = s.texture;
    for (uint32_t i = s.first; i + 3 <= s.first + s.count; i += 3) {
      const V3 a = engine_point(map.vertices[map.indices[i]].pos);
      const V3 b = engine_point(map.vertices[map.indices[i + 1]].pos);
      const V3 c = engine_point(map.vertices[map.indices[i + 2]].pos);
      V3 n;
      if (!face_normal(map, i, a, b, c, &n)) continue;
      const double area = length(cross(sub(b, a), sub(c, a))) / 2;
      f.area += area;
      for (int k = 0; k < 3; ++k) {
        f.centre[size_t(k)] += area * (a[size_t(k)] + b[size_t(k)] + c[size_t(k)]) / 3;
        f.normal[size_t(k)] += area * n[size_t(k)];
      }
    }
    if (!(f.area > 0) || !(length(f.normal) > 0)) continue;
    Spot* into = nullptr;
    for (Spot& q : spots) {
      if (q.texture != f.texture) continue;
      if (dot(q.normal, f.normal) < kSameWay * length(q.normal) * length(f.normal)) continue;
      V3 gap;
      for (int k = 0; k < 3; ++k)
        gap[size_t(k)] = q.centre[size_t(k)] / q.area - f.centre[size_t(k)] / f.area;
      if (length(gap) <= kAccentJoinM) {
        into = &q;
        break;
      }
    }
    if (into == nullptr) {
      spots.push_back(f);
      continue;
    }
    into->area += f.area;
    for (int k = 0; k < 3; ++k) {
      into->centre[size_t(k)] += f.centre[size_t(k)];
      into->normal[size_t(k)] += f.normal[size_t(k)];
    }
  }
  std::vector<AccentLight> out;
  out.reserve(spots.size());
  for (const Spot& q : spots) {
    const TextureGlow& g = glows[q.texture];
    const double nl = length(q.normal);
    AccentLight a;
    a.texture = q.texture;
    for (int k = 0; k < 3; ++k)
      a.pos[k] = q.centre[size_t(k)] / q.area + q.normal[size_t(k)] / nl * kOutM;
    const double lum = luminance(g.colour);
    for (int k = 0; k < 3; ++k) a.colour[k] = lum > 0 ? g.colour[k] / lum * kAccentLevel : 0;
    a.radius =
        std::clamp(kAccentRadiusPerM * std::sqrt(q.area * g.share), kAccentLeastM, kAccentMostM);
    out.push_back(a);
  }
  return out;
}

std::vector<bake::Light> sourced_bake_lights(const Map& map, std::span<const TextureGlow> glows,
                                             double strength, std::vector<LightSource>* kinds) {
  const std::vector<LightEntity> entities = light_entities(map);
  const std::vector<LightAt> at = lights_at(entities);
  const std::vector<SourcedLight> sorted = sort_lights(map, at, glows);
  std::vector<bake::Light> out;
  out.reserve(entities.size());
  if (kinds != nullptr) kinds->clear();
  for (size_t i = 0; i < entities.size(); ++i) {
    if (kinds != nullptr) kinds->push_back(sorted[i].kind);
    LightEntity l = entities[i];
    for (int k = 0; k < 3; ++k) l.pos[k] = sorted[i].at[k];
    bake::Light b = bake_light_of(l, strength);
    if (sorted[i].kind == LightSource::fill && !l.spot) b.radius = std::max(b.radius, kFillSoftM);
    out.push_back(b);
  }
  return out;
}

void widen_sky_lights(const Map& map, std::span<const LightSource> kinds,
                      std::span<bake::Light> lights) {
  const size_t n = std::min(kinds.size(), lights.size());
  if (std::find(kinds.begin(), kinds.begin() + std::ptrdiff_t(n), LightSource::sky) ==
      kinds.begin() + std::ptrdiff_t(n))
    return;
  const bake::Bvh bvh = sight_bvh(map);
  for (size_t i = 0; i < n; ++i) {
    if (kinds[i] != LightSource::sky) continue;
    bake::Light& l = lights[i];
    const auto free_way = [&](const V3& way) {
      bake::Ray r;
      for (int k = 0; k < 3; ++k) {
        r.o[k] = float(l.pos[k]);
        r.d[k] = float(way[size_t(k)]);
      }
      r.t_min = 1e-3f;
      r.t_max = float(kSkyWideM);
      const bake::Hit h = bake::closest_hit(bvh, r);
      return h.hit() ? double(h.t) : kSkyWideM;
    };
    // The face it hangs from is the nearest thing: the ways run along that.
    V3 off = {0, 1, 0};
    double near = kSkyWideM;
    for (int k = 0; k < 6; ++k) {
      V3 way = {0, 0, 0};
      way[size_t(k / 2)] = k % 2 != 0 ? -1 : 1;
      if (const double d = free_way(way); d < near) {
        near = d;
        off = way;
      }
    }
    const V3 up = std::fabs(off[1]) < 0.9 ? V3{0, 1, 0} : V3{1, 0, 0};
    const V3 along = cross(off, up), across = cross(off, along);
    double wide = 0;
    for (int k = 0; k < kSkyWays; ++k) {
      const double a = 2 * 3.14159265358979323846 * k / kSkyWays;
      V3 way;
      for (size_t c = 0; c < 3; ++c)
        way[c] = along[c] * core::libm::cos(a) + across[c] * core::libm::sin(a);
      wide += free_way(way) / kSkyWays;
    }
    wide = std::max({wide, l.radius, l.core});
    const double was = std::max(l.radius, l.core), meets = kSkyMeetsM * kSkyMeetsM;
    const double gain = (meets + wide * wide) / (meets + was * was);
    for (double& c : l.colour) c *= gain;
    l.radius = l.core = wide;
  }
}

bool fold_source_gain(Rebaked* sourced, const Rebaked& plain) {
  const size_t n = size_t(plain.width) * plain.height;
  if (sourced->width != plain.width || sourced->height != plain.height ||
      sourced->rgb9e5.size() != n || plain.rgb9e5.size() != n || sourced->dir.size() != n * 4 ||
      sourced->lm != plain.lm) {
    return false;
  }
  constexpr double kDarkest = 1e-3;  // the light under which a luxel's ratio means nothing
  // Each covered luxel's light in both bakes, and the plain bake's in octaves (the weights' key).
  std::vector<double> ls(n, 0), lp(n, 0), key(n, 0);
  std::vector<uint8_t> covered(n, 0);
  // Rows in bands on threads of its own: a map's textures hold the shared workers as this runs.
  constexpr size_t kBand = 32;
  const size_t bands = (size_t(plain.height) + kBand - 1) / kBand;
  const auto rows_of = [&](size_t band, const auto& each) {
    const size_t to = std::min(size_t(plain.height), (band + 1) * kBand);
    for (size_t y = band * kBand; y < to; ++y) each(y);
  };
  const auto light_row = [&](size_t y) {
    for (size_t i = y * plain.width; i < (y + 1) * plain.width; ++i) {
      if (sourced->dir[i * 4 + 3] == 0) continue;
      float s[3], p[3];
      unpack_rgb9e5(sourced->rgb9e5[i], s);
      unpack_rgb9e5(plain.rgb9e5[i], p);
      ls[i] = 0.2126 * s[0] + 0.7152 * s[1] + 0.0722 * s[2];
      lp[i] = 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
      key[i] = core::libm::log2(lp[i] + kDarkest);
      covered[i] = 1;
    }
  };
  core::run_pieces(bands, {}, {}, [&](size_t band) { rows_of(band, light_row); });
  // The ratio of the two bakes' light gathered over the luxels round each (kGainRadius a side),
  // each weighted by how near its plain light is to this one's: the bakes' grain (each a few
  // hundred rays a luxel) cancels out, the edges of the plain bake's light and shadow hold.
  const auto w = int64_t(plain.width), h = int64_t(plain.height);
  // A row at a time, its luxels' sums side by side over one neighbour offset after another: each
  // luxel's own additions stay in the same order. An uncovered neighbour's lights are zero and add
  // nothing.
  const auto gain_row = [&](size_t at, std::vector<double>& sum_s, std::vector<double>& sum_p) {
    const auto y = int64_t(at);
    const size_t row = at * size_t(w);
    if (std::any_of(&covered[row], &covered[row] + w, [](uint8_t c) { return c != 0; })) {
      std::fill(sum_s.begin(), sum_s.end(), 0.0);
      std::fill(sum_p.begin(), sum_p.end(), 0.0);
      for (int64_t v = std::max<int64_t>(0, y - kGainRadius);
           v <= std::min<int64_t>(h - 1, y + kGainRadius); ++v) {
        for (int64_t u = -kGainRadius; u <= kGainRadius; ++u) {
          const int64_t first = std::max<int64_t>(0, -u), end = std::min(w, w - u);
          const double* here = &key[row];
          const double* there = key.data() + v * w + u;
          const double* s = ls.data() + v * w + u;
          const double* p = lp.data() + v * w + u;
          double* to_s = sum_s.data();
          double* to_p = sum_p.data();
          for (int64_t x = first; x < end; ++x) {
            const double d = (there[x] - here[x]) / kGainEdgeOctaves;
            const double k = 1 / (1 + d * d);
            to_s[x] += k * s[x];
            to_p[x] += k * p[x];
          }
        }
      }
    }
    for (size_t x = 0; x < size_t(w); ++x) {
      uint8_t& a = sourced->dir[(row + x) * 4 + 3];
      if (covered[row + x] == 0) {
        a = 128;
        continue;
      }
      const double octaves =
          std::clamp(core::libm::log2((sum_s[x] + kDarkest) / (sum_p[x] + kDarkest)), -kGainOctaves,
                     kGainOctaves);
      a = uint8_t(std::clamp(std::lround(128 + kGainStep * octaves), 1L, 254L));
    }
  };
  core::run_pieces(bands, {}, {}, [&](size_t band) {
    std::vector<double> sum_s(plain.width), sum_p(plain.width);
    rows_of(band, [&](size_t y) { gain_row(y, sum_s, sum_p); });
  });
  return true;
}

}  // namespace ge::brush
