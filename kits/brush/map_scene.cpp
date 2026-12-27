// A map's faces turned into a light world's triangles (one material a texture, a glowing pool's
// underside dark) and its lamps, those sunk in a glowing pool raised out of it.
//
// ge:summary Defines map_scene: a map's faces, glows and lamps as the light solvers' scene
// ge:keywords bsp brush map_scene bake scene glow lava lamp-panel pool-light winding
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#include "brush/map_scene.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "brush/lights.hpp"

namespace ge::brush {

namespace {

// A liquid's surface (its upward face) over the plan: x and z bounds, m, and its level.
struct Pool {
  double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
  double level = 0;
};
constexpr double kPoolMargin = 0.5;  // m: a light this far outside a pool's bounds is still in it
constexpr double kPoolDepth = 3.0;   // m: how deep under a surface a sunk light is looked for
constexpr double kPoolLift = 0.25;   // m: a sunk light's height over its pool once raised
constexpr double kPoolSpread = 0.6;  // m: its size once raised (the surface spreads its light)

// How a liquid's surface glows, a share of its texture's colour, by the reader's mark.
double glow_of(Liquid l) {
  switch (l) {
    case Liquid::lava:
      return 8.0;
    case Liquid::slime:
      return 0.35;
    case Liquid::teleport:
      return 0.6;
    case Liquid::none:
    case Liquid::water:
    case Liquid::other:
      break;
  }
  return 0;
}

// A lamp's panel (`Texture::lamp`, family 38's surface lights): it shows its texture's mean colour
// scaled to a brightest channel of 1 and squared (a lamp's hue saturates), times its strength over
// kLampUnit, and lights the room by that.
constexpr double kLampUnit = 250.0;
void lamp_emit(const std::array<float, 3>& albedo, int32_t lamp, float out[3]) {
  const double top = std::max({double{albedo[0]}, double{albedo[1]}, double{albedo[2]}, 1e-6});
  for (int k = 0; k < 3; k++) {
    const double c = albedo[size_t(k)] / top;
    out[k] = static_cast<float>(c * c * lamp / kLampUnit);
  }
}

// The bake's front is the side its triangle turns counter-clockwise to; the file winds the other
// way once its axes are the engine's, so each triangle is turned to face its vertices' normal.
void face_front(const Map& map, bake::Scene& scene, uint32_t i) {
  uint32_t* t = &scene.indices[i];
  const float* a = &scene.positions[size_t{t[0]} * 3];
  const float* b = &scene.positions[size_t{t[1]} * 3];
  const float* c = &scene.positions[size_t{t[2]} * 3];
  const double e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
  const double e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
  const double x[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                       e1[0] * e2[1] - e1[1] * e2[0]};
  double n[3];
  to_engine(map.vertices[t[0]].nrm, n);
  if (x[0] * n[0] + x[1] * n[1] + x[2] * n[2] < 0) std::swap(t[1], t[2]);
}

// How far under where the file draws it a lift waits, map units: its `height`, or all of its own
// but a lip.
double lift_drop(const Map& map, const Entity& e, const Model& model) {
  const double height = std::atof(e.get_any_case("height").c_str());
  if (height != 0) return height;
  const std::string& told = e.get_any_case("lip");
  const double lip = map.family == Family::v29 || told.empty() ? 8 : std::atof(told.c_str());
  float low = 1e30f, high = -1e30f;
  for (uint32_t i = 0; i < model.surface_count; i++) {
    const Surface& s = map.surfaces[model.first_surface + i];
    for (uint32_t k = s.first; k < s.first + s.count; k++) {
      low = std::min(low, map.vertices[map.indices[k]].pos[2]);
      high = std::max(high, map.vertices[map.indices[k]].pos[2]);
    }
  }
  return std::max(double{high} - double{low} - lip, 0.0);
}

// Whether a brush model's face takes light where it rests: flat, solid, painted.
bool lit_at_rest(const Map& map, const Surface& s) {
  if (s.kind != SurfaceKind::planar) return false;
  if (s.texture >= map.textures.size()) return true;
  const Texture& t = map.textures[s.texture];
  return !t.sky && t.liquid == Liquid::none;
}

}  // namespace

std::vector<ModelRest> models_at_rest(const Map& map) {
  std::vector<ModelRest> out(map.models.size());
  for (const Entity& e : map.entities) {
    const std::string& named = e.get_any_case("model");
    if (named.size() < 2 || named[0] != '*') continue;
    const long m = std::atol(named.c_str() + 1);
    if (m < 1 || size_t(m) >= out.size()) continue;
    const std::string& kind = e.get("classname");
    if (kind.starts_with("trigger_") || kind == "func_train") continue;
    // One built round a point of its own is drawn off it, turned: no place to be read here.
    float at[3] = {0, 0, 0};
    std::sscanf(e.get_any_case("origin").c_str(), "%f %f %f", &at[0], &at[1], &at[2]);
    if (at[0] != 0 || at[1] != 0 || at[2] != 0) continue;
    ModelRest& rest = out[size_t(m)];
    rest.known = true;
    // A lift is drawn at its top and waits at its foot; in the first two families one that is
    // called waits where it is drawn.
    if (kind == "func_plat" && (map.family == Family::v46 || e.get_any_case("targetname").empty()))
      rest.off[1] = static_cast<float>(-lift_drop(map, e, map.models[size_t(m)]) * kUnitM);
  }
  return out;
}

size_t model_of(const Map& map, uint32_t surface) {
  for (size_t m = 1; m < map.models.size(); m++)
    if (surface >= map.models[m].first_surface &&
        surface - map.models[m].first_surface < map.models[m].surface_count)
      return m;
  return 0;
}

// The faces whose texture has holes, told to the scene with where each corner lies in the picture.
static void cut_faces(const Map& map, const std::vector<TextureHoles>& holes,
                      const std::vector<uint32_t>& surface, bake::Scene& scene) {
  std::vector<uint32_t> of(map.textures.size(), bake::kNoHoles);
  for (size_t t = 0; t < std::min(of.size(), holes.size()); t++) {
    if (holes[t].picture.stops.empty()) continue;
    of[t] = static_cast<uint32_t>(scene.holes.size());
    scene.holes.push_back(holes[t].picture);
  }
  const auto worn = [&](uint32_t s) {
    const Surface& f = map.surfaces[s];
    const bool plain = f.kind != SurfaceKind::sky && f.kind != SurfaceKind::liquid;
    return plain && f.texture < of.size() ? of[f.texture] : bake::kNoHoles;
  };
  if (std::none_of(surface.begin(), surface.end(),
                   [&](uint32_t s) { return worn(s) != bake::kNoHoles; })) {
    scene.holes.clear();
    return;
  }
  scene.uvs.assign(map.vertices.size() * 2, 0.0f);
  scene.tri_holes.reserve(surface.size());
  for (size_t t = 0; t < surface.size(); t++) {
    const uint32_t cut = worn(surface[t]);
    scene.tri_holes.push_back(cut);
    if (cut == bake::kNoHoles) continue;
    const float* per_st = holes[map.surfaces[surface[t]].texture].per_st;
    for (size_t c = 0; c < 3; c++) {
      const size_t v = scene.indices[t * 3 + c];
      for (size_t k = 0; k < 2; k++) scene.uvs[v * 2 + k] = map.vertices[v].st[k] * per_st[k];
    }
  }
}

MapScene map_scene(const Map& map, const LightInput& input, const MapSceneOptions& options) {
  MapScene out;
  bake::Scene& scene = out.scene;
  scene.positions.reserve(map.vertices.size() * 3);
  for (const Vertex& v : map.vertices) {
    double p[3];
    to_engine(v.pos, p);
    for (int k = 0; k < 3; k++) scene.positions.push_back(static_cast<float>(p[k]));
  }
  // Water lets the light through: a surface of a liquid that does not glow is left out of the
  // scene, so a pool's floor and its walls under the surface are lit as the room over them is
  // (the classic compile lets light through water alike). A glowing liquid (lava, slime, a
  // teleporter's field) stays a solid face that lights the room.
  std::vector<uint8_t> left(map.surfaces.size(), 0);  // the surfaces left out
  for (size_t si = 0; si < map.surfaces.size(); si++) {
    const Surface& s = map.surfaces[si];
    const Texture* t = s.texture < map.textures.size() ? &map.textures[s.texture] : nullptr;
    if (s.kind == SurfaceKind::liquid) left[si] = t == nullptr || glow_of(t->liquid) == 0;
    if (options.pass_clear && t != nullptr && t->clear && !t->sky) left[si] = 1;
    if (options.pass_lamps && lamp_model_47(map, s)) left[si] = 1;
  }
  std::vector<uint8_t> open(map.surfaces.size(), 0);  // those that take light and stop none
  if (options.world_only) {
    if (options.resting) out.rest = models_at_rest(map);
    for (size_t m = 1; m < map.models.size(); m++) {
      const Model& model = map.models[m];
      const bool rests = options.resting && out.rest[m].known;
      for (uint32_t i = model.first_surface; i < model.first_surface + model.surface_count; i++) {
        if (i >= left.size()) break;
        if (!rests || !lit_at_rest(map, map.surfaces[i])) {
          left[i] = 1;
          continue;
        }
        open[i] = 1;
        const Surface& s = map.surfaces[i];
        for (uint32_t k = s.first; k < s.first + s.count; k++) {
          const size_t v = map.indices[k];
          double p[3];
          to_engine(map.vertices[v].pos, p);
          for (size_t a = 0; a < 3; a++)
            scene.positions[v * 3 + a] = static_cast<float>(p[a]) + out.rest[m].off[a];
        }
      }
    }
  }
  std::vector<uint32_t>& first = out.first;
  first.assign(map.surfaces.size(), 0);
  scene.indices.reserve(map.indices.size());
  for (size_t si = 0; si < map.surfaces.size(); si++) {
    const Surface& s = map.surfaces[si];
    first[si] = static_cast<uint32_t>(scene.indices.size());
    if (left[si]) continue;
    const auto from = map.indices.begin() + static_cast<std::ptrdiff_t>(s.first);
    scene.indices.insert(scene.indices.end(), from,
                         from + static_cast<std::ptrdiff_t>(s.count / 3) * 3);
    out.surface.insert(out.surface.end(), s.count / 3, static_cast<uint32_t>(si));
  }
  if (std::find(open.begin(), open.end(), 1) != open.end()) {
    scene.tri_open.reserve(out.surface.size());
    for (const uint32_t s : out.surface) scene.tri_open.push_back(open[s]);
  }
  cut_faces(map, input.holes, out.surface, scene);
  out.flat.assign(map.surfaces.size(), 0);
  scene.tri_material.assign(scene.triangles(), 0);
  scene.tri_chart.assign(scene.triangles(), bake::kNoChart);
  // One material a texture, as it is drawn (sky, liquid or a lit face).
  for (size_t t = 0; t < map.textures.size(); t++) {
    bake::Material m;
    if (t < input.albedo.size()) {
      for (int k = 0; k < 3; k++) m.albedo[k] = input.albedo[t][k];
    }
    scene.materials.push_back(m);
  }
  if (scene.materials.empty()) scene.materials.push_back({});
  constexpr uint32_t kNone = ~0u;
  std::vector<uint32_t> below(scene.materials.size(), kNone);  // a liquid's dark underside
  uint32_t dark_sky = kNone;                                   // the sky that gives no light
  std::vector<Pool> pools;
  std::vector<uint32_t> tris;
  for (size_t si = 0; si < map.surfaces.size(); si++) {
    const Surface& s = map.surfaces[si];
    const uint32_t mat = s.texture < scene.materials.size() ? s.texture : 0;
    bake::Material& m = scene.materials[mat];
    tris.clear();
    if (left[si]) continue;
    for (uint32_t i = first[si]; i + 3 <= first[si] + s.count; i += 3) {
      scene.tri_material[i / 3] = mat;
      tris.push_back(i / 3);
      face_front(map, scene, i);
    }
    if (s.kind == SurfaceKind::sky) {
      if (options.dark_panels && map.family == Family::v38 && s.lamp <= 0) {
        if (dark_sky == kNone) {
          dark_sky = static_cast<uint32_t>(scene.materials.size());
          scene.materials.push_back({});
          for (float& a : scene.materials.back().albedo) a = 0;
        }
        for (const uint32_t t : tris) scene.tri_material[t] = dark_sky;
        continue;
      }
      m.sky = true;
      continue;
    }
    if (s.kind == SurfaceKind::liquid) {
      // A liquid glows up out of its surface only: the face a pool shows from beneath lights
      // nothing, or its glow reaches every wall under every pool it is joined to.
      double n[3] = {0, 0, 0};
      if (s.count >= 3) to_engine(map.vertices[map.indices[s.first]].nrm, n);
      if (n[1] < 0) {
        if (below[mat] == kNone) {
          below[mat] = static_cast<uint32_t>(scene.materials.size());
          bake::Material dark = scene.materials[mat];
          for (float& e : dark.emit) e = 0;
          scene.materials.push_back(dark);
        }
        for (const uint32_t t : tris) scene.tri_material[t] = below[mat];
        continue;
      }
      const double g = mat < map.textures.size() ? glow_of(map.textures[mat].liquid) : 0;
      for (int k = 0; k < 3; k++) m.emit[k] = static_cast<float>(m.albedo[k] * g);
      if (n[1] > 0 && !tris.empty()) {
        Pool pool;
        for (const uint32_t t : tris) {
          for (int c = 0; c < 3; c++) {
            const float* q = &scene.positions[size_t{scene.indices[t * 3 + c]} * 3];
            pool.lo[0] = std::min(pool.lo[0], double{q[0]});
            pool.lo[1] = std::min(pool.lo[1], double{q[2]});
            pool.hi[0] = std::max(pool.hi[0], double{q[0]});
            pool.hi[1] = std::max(pool.hi[1], double{q[2]});
            pool.level = q[1];
          }
        }
        pools.push_back(pool);
      }
      continue;
    }
    if (tris.empty() || s.kind != SurfaceKind::planar) continue;
    if (!options.dark_panels && mat < map.textures.size() && map.textures[mat].lamp > 0)
      lamp_emit(
          mat < input.albedo.size() ? input.albedo[mat] : std::array<float, 3>{0.5f, 0.5f, 0.5f},
          map.textures[mat].lamp, m.emit);
    out.flat[si] = 1;
  }
  scene.lights = input.lights;
  // A map's maker sinks lights in a pool to make it glow, and the classic compile lets their light
  // through the surface. The bake's glowing liquids are solid (water is left out above), so such a
  // light is raised to just above its pool and widened, lighting the room over the pool as it was
  // meant to (and not the walls under it, whose light would bleed up over the waterline as a bright
  // band).
  for (bake::Light& l : scene.lights) {
    if (l.kind == bake::LightKind::sun) continue;
    for (const Pool& p : pools) {
      if (l.pos[0] < p.lo[0] - kPoolMargin || l.pos[0] > p.hi[0] + kPoolMargin ||
          l.pos[2] < p.lo[1] - kPoolMargin || l.pos[2] > p.hi[1] + kPoolMargin)
        continue;
      if (l.pos[1] >= p.level || l.pos[1] < p.level - kPoolDepth) continue;
      l.pos[1] = p.level + kPoolLift;
      l.radius = std::max(l.radius, kPoolSpread);
      break;
    }
  }
  for (int k = 0; k < 3; k++) scene.sky[k] = input.sky[k];
  return out;
}

}  // namespace ge::brush
