// The map's world as a field's scene, the lightmaps read at a point of a triangle, and the field
// worked out over both.
//
// ge:summary Defines living_light, map_mood (the lightmap at a point) and lamp_levels
// ge:keywords bsp brush living-light relight map_mood lightmap bilinear barycentric lamp_levels
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#include "brush/living.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <type_traits>
#include <utility>

#include "brush/living_lean.hpp"
#include "core/libm/libm.hpp"
#include "relight/store.hpp"
#include "save/xxh64.hpp"

namespace ge::brush {

namespace {

namespace libm = core::libm;

// Numbers end to end, with no padding between them.
struct KeyBytes {
  std::vector<uint8_t> bytes;

  template <class T>
  void add(const T& v) {
    static_assert(std::is_arithmetic_v<T>);
    const size_t at = bytes.size();
    bytes.resize(at + sizeof v);
    std::memcpy(&bytes[at], &v, sizeof v);
  }
  // How many, then each.
  template <class Row>
  void add_all(const Row& row) {
    add(uint64_t{std::size(row)});
    for (const auto& v : row) add(v);
  }
};

constexpr double kShown = 2.2;  // the power a shown value is linear light by

// `p`'s shares of the corners `c` (positions in `at`, three floats each); false for a sliver.
bool shares_of(const std::vector<float>& at, const uint32_t c[3], const double p[3],
               double share[3]) {
  double a[3], e1[3], e2[3], q[3];
  for (size_t k = 0; k < 3; k++) {
    a[k] = at[size_t{c[0]} * 3 + k];
    e1[k] = at[size_t{c[1]} * 3 + k] - a[k];
    e2[k] = at[size_t{c[2]} * 3 + k] - a[k];
    q[k] = p[k] - a[k];
  }
  double d11 = 0, d12 = 0, d22 = 0, q1 = 0, q2 = 0;
  for (int k = 0; k < 3; k++) {
    d11 += e1[k] * e1[k];
    d12 += e1[k] * e2[k];
    d22 += e2[k] * e2[k];
    q1 += q[k] * e1[k];
    q2 += q[k] * e2[k];
  }
  const double det = d11 * d22 - d12 * d12;
  if (!(det > 1e-12)) return false;
  share[1] = (q1 * d22 - q2 * d12) / det;
  share[2] = (q2 * d11 - q1 * d12) / det;
  share[0] = 1 - share[1] - share[2];
  return true;
}

}  // namespace

relight::MoodSample map_mood(const Map& map, const MapScene& world, double gain) {
  return [&map, &world, gain](uint32_t tri, const double p[3], float rgb[3]) {
    const Surface& s = map.surfaces[world.surface[tri]];
    // A lift's lightmap was made at its top, and it is lit at its foot.
    if (tri < world.scene.tri_open.size() && world.scene.tri_open[tri] != 0) {
      const float* off = world.rest[model_of(map, world.surface[tri])].off;
      if (off[0] != 0 || off[1] != 0 || off[2] != 0) return false;
    }
    if (s.lightmap < 0 || size_t(s.lightmap) >= map.lightmaps.size()) return false;
    const uint32_t* c = &world.scene.indices[size_t{tri} * 3];
    double share[3];
    if (!shares_of(world.scene.positions, c, p, share)) return false;
    const Lightmap& lm = map.lightmaps[size_t(s.lightmap)];
    double at[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
      for (int i = 0; i < 3; i++) at[k] += share[i] * map.vertices[c[i]].lm[k];
      at[k] = at[k] * (k == 0 ? lm.width : lm.height) - 0.5;
    }
    const auto x0 = static_cast<int>(std::floor(at[0])), y0 = static_cast<int>(std::floor(at[1]));
    const double fx = at[0] - x0, fy = at[1] - y0;
    double sum[3] = {0, 0, 0};
    const size_t luxels = size_t{lm.width} * lm.height;
    const size_t layers = std::max<size_t>(s.styles, 1);
    if (lm.offset + luxels * layers * 3 > map.light_rgb.size()) return false;
    for (int j = 0; j < 2; j++) {
      for (int i = 0; i < 2; i++) {
        const auto x = static_cast<size_t>(std::clamp(x0 + i, 0, int(lm.width) - 1));
        const auto y = static_cast<size_t>(std::clamp(y0 + j, 0, int(lm.height) - 1));
        const double w = (i == 0 ? 1 - fx : fx) * (j == 0 ? 1 - fy : fy);
        for (size_t layer = 0; layer < layers; layer++) {
          const uint8_t* px = &map.light_rgb[lm.offset + (layer * luxels + y * lm.width + x) * 3];
          for (int k = 0; k < 3; k++) sum[k] += w * px[k];
        }
      }
    }
    // The games multiply a texel by its light as both are shown, so a byte of 64 is not half the
    // light of 128 but as much as looks half as bright.
    for (int k = 0; k < 3; k++) rgb[k] = static_cast<float>(libm::pow(sum[k] / 128 * gain, kShown));
    return true;
  };
}

namespace {

// The unit normal of a triangle of `world`, by its winding; false for one of no area.
bool normal_of(const MapScene& world, uint32_t tri, double n[3]) {
  double c[3][3];
  for (size_t i = 0; i < 3; i++)
    for (size_t k = 0; k < 3; k++)
      c[i][k] = world.scene.positions[size_t{world.scene.indices[size_t{tri} * 3 + i]} * 3 + k];
  for (size_t k = 0; k < 3; k++) {
    const size_t a = (k + 1) % 3, b = (k + 2) % 3;
    n[k] = (c[1][a] - c[0][a]) * (c[2][b] - c[0][b]) - (c[1][b] - c[0][b]) * (c[2][a] - c[0][a]);
  }
  const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
  if (!(len > 0)) return false;
  for (size_t k = 0; k < 3; k++) n[k] /= len;
  return true;
}

}  // namespace

relight::MoodSample mood_with_hung(relight::MoodSample mood, const MapScene& world,
                                   const bake::Bvh& tree, std::span<const bake::Light> hung) {
  if (!mood || hung.empty()) return mood;
  return
      [mood = std::move(mood), &world, &tree, hung](uint32_t tri, const double p[3], float rgb[3]) {
        if (!mood(tri, p, rgb)) return false;
        double n[3];
        if (!normal_of(world, tri, n)) return true;
        for (const bake::Light& l : hung) {
          const double to[3] = {l.pos[0] - p[0], l.pos[1] - p[1], l.pos[2] - p[2]};
          const double d2 = to[0] * to[0] + to[1] * to[1] + to[2] * to[2];
          const double facing = to[0] * n[0] + to[1] * n[1] + to[2] * n[2];
          if (d2 >= kHungPoolM * kHungPoolM || d2 < 1e-6) continue;
          // Either way round: a lamp behind a face is hidden by it.
          const double d = std::sqrt(d2), near = std::max(l.core, l.radius);
          const double side = facing < 0 ? -1 : 1;
          bake::Ray r;
          for (size_t k = 0; k < 3; k++) {
            r.o[k] = static_cast<float>(p[k] + n[k] * side * 0.01);
            r.d[k] = static_cast<float>(to[k] / d);
          }
          r.t_min = 1e-3f;
          r.t_max = static_cast<float>(d - 0.02);
          if (bake::occluded(tree, r)) continue;
          const double fade = 1 - d2 / (kHungPoolM * kHungPoolM);
          const double gives = std::fabs(facing) / d / (d2 + near * near) * fade * fade;
          for (size_t k = 0; k < 3; k++) rgb[k] += static_cast<float>(l.colour[k] * gives);
        }
        return true;
      };
}

relight::MoodSample mood_without(relight::MoodSample mood, const MapScene& world,
                                 const bake::Bvh& tree, std::span<const bake::Light> off,
                                 std::span<const bake::Light> lit) {
  if (!mood || off.empty()) return mood;
  return [mood = std::move(mood), &world, &tree, off, lit](uint32_t tri, const double p[3],
                                                           float rgb[3]) {
    if (!mood(tri, p, rgb)) return false;
    double n[3];
    if (!normal_of(world, tri, n)) return true;
    const auto given = [&](std::span<const bake::Light> by) {
      double sum = 0;
      for (const bake::Light& l : by) {
        if (l.kind == bake::LightKind::sun) continue;
        const double to[3] = {l.pos[0] - p[0], l.pos[1] - p[1], l.pos[2] - p[2]};
        const double d = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (d < 1e-3 || (l.reach > 0 && d >= l.reach)) continue;
        const double facing = (to[0] * n[0] + to[1] * n[1] + to[2] * n[2]) / d;
        double gives = relight::lamp_fall(l, d) * std::max({l.colour[0], l.colour[1], l.colour[2]});
        if (l.kind == bake::LightKind::spot) {
          const double c = -(to[0] * l.dir[0] + to[1] * l.dir[1] + to[2] * l.dir[2]) / d;
          const double wide = std::max(l.cone_cos[0] - l.cone_cos[1], 1e-6);
          gives *= std::clamp((c - l.cone_cos[1]) / wide, 0.0, 1.0);
        }
        gives *= std::fabs(facing);
        if (gives < 1e-4) continue;
        const double side = facing < 0 ? -1 : 1;
        bake::Ray r;
        for (size_t k = 0; k < 3; k++) {
          r.o[k] = static_cast<float>(p[k] + n[k] * side * 0.01);
          r.d[k] = static_cast<float>(to[k] / d);
        }
        r.t_min = 1e-3f;
        r.t_max = static_cast<float>(d - 0.02);
        if (!bake::occluded(tree, r)) sum += gives;
      }
      return sum;
    };
    const double gone = given(off);
    if (gone <= 0) return true;
    const double stays = given(lit), had = std::max({rgb[0], rgb[1], rgb[2]});
    if (had <= 0) return true;
    const double keep = std::max(stays / (stays + gone), 1 - gone / had);
    for (size_t k = 0; k < 3; k++) rgb[k] *= static_cast<float>(keep);
    return true;
  };
}

void ease_near_beams(const bake::Bvh& tree, std::span<bake::Light> lights) {
  constexpr double kOpen = 0.17;  // the cosine of 80 degrees: all before the lamp but its edge-on
  for (bake::Light& l : lights) {
    if (l.kind != bake::LightKind::spot || l.cone_cos[1] <= kOpen) continue;
    bake::Ray r;
    for (size_t k = 0; k < 3; k++) {
      r.o[k] = static_cast<float>(l.pos[k]);
      r.d[k] = static_cast<float>(l.dir[k]);
    }
    r.t_min = 1e-3f;
    r.t_max = static_cast<float>(kBeamFarM);
    const bake::Hit hit = bake::closest_hit(tree, r);
    if (!hit.hit()) continue;
    const double share = std::clamp((kBeamFarM - hit.t) / (kBeamFarM - kBeamNearM), 0.0, 1.0);
    const double top = std::max({l.colour[0], l.colour[1], l.colour[2]});
    const double gives = top * relight::lamp_fall(l, hit.t);
    const double held = gives > kBeamMost ? kBeamMost / gives : 1;
    for (double& c : l.colour) c *= 1 + (held - 1) * share;
    l.cone_cos[0] += (1 - l.cone_cos[0]) * share;
    l.cone_cos[1] += (kOpen - l.cone_cos[1]) * share;
  }
}

std::string living_key(const Map& map, const MapScene& world, const LivingInput& input,
                       const relight::Spec& spec) {
  KeyBytes k;
  const bake::Scene& s = world.scene;
  k.add_all(s.positions);
  k.add_all(s.indices);
  k.add_all(s.tri_material);
  k.add_all(s.tri_open);
  for (const bake::DoorBox& d : s.doors) {
    k.add_all(d.low);
    k.add_all(d.high);
  }
  k.add_all(s.uvs);
  k.add_all(s.tri_holes);
  for (const bake::Holes& h : s.holes) {
    k.add(h.width);
    k.add_all(h.stops);
  }
  for (const bake::Material& m : s.materials) {
    k.add_all(m.albedo);
    k.add_all(m.emit);
    k.add(uint32_t{m.sky});
  }
  k.add_all(s.sky);
  if (s.dome)
    for (const auto& piece : s.dome->light) k.add_all(piece);
  for (const bake::Light& l : s.lights) {
    k.add(uint32_t(l.kind));
    k.add_all(l.pos);
    k.add_all(l.dir);
    k.add_all(l.colour);
    k.add(l.radius);
    k.add(l.reach);
    k.add(l.core);
    k.add_all(l.cone_cos);
  }
  k.add(spec.spacing);
  k.add(spec.max_tiles);
  k.add(spec.lamp_samples);
  k.add(spec.gather);
  k.add(spec.bounces);
  k.add(spec.fill);
  k.add(spec.occlusion);
  k.add(spec.faint);
  k.add(spec.mood);
  k.add(spec.learn);
  k.add(input.mood_gain);
  k.add_all(map.light_rgb);
  k.add(uint64_t{input.hung.size()});
  for (const bake::Light& l : input.hung) k.add_all(l.pos);  // the rest is among the lamps'
  for (const bake::Light& l : input.off) {
    k.add_all(l.pos);
    k.add_all(l.colour);
    k.add(l.reach);
  }
  char name[48];
  std::snprintf(name, sizeof name, "field-%u-%016llx", relight::kFieldVersion,
                static_cast<unsigned long long>(save::xxh64(k.bytes.data(), k.bytes.size())));
  return name;
}

relight::Spec draft_spec(relight::Spec spec) {
  spec.spacing *= 3;
  spec.lamp_samples = std::max(spec.lamp_samples / 4, 1);
  spec.gather = std::max(spec.gather / 4, 1);
  return spec;
}

LivingLight living_light(const Map& map, const LivingInput& input, const relight::Spec& spec,
                         double (*now_ms)(), const FieldStore* store, const LivingDraft& draft) {
  LivingLight out;
  const auto told = [&spec] { return spec.stop && spec.stop->load(std::memory_order_relaxed); };
  if (told()) return out;
  out.world = map_scene(
      map, input.light,
      {.world_only = true, .resting = true, .dark_panels = input.panels, .pass_lamps = true});
  bake::Scene& scene = out.world.scene;
  if (std::none_of(scene.materials.begin(), scene.materials.end(),
                   [](const bake::Material& m) { return m.sky; }))
    for (float& s : scene.sky) s = 0;  // no face shows a sky: nothing may take a crack for one
  else
    scene.dome = input.dome;
  scene.doors = shut_doors(map).boxes;
  out.style = input.style;
  out.style.resize(out.world.scene.lights.size(), 0);
  out.tree = bake::build_bvh(scene);
  ease_near_beams(out.tree, scene.lights);
  std::string key;
  if (store) {
    key = living_key(map, out.world, input, spec);
    std::vector<uint8_t> bytes;
    std::string why;
    out.kept =
        store->read(key, &bytes) && relight::read_field(bytes, out.world.scene, out.field, why);
  }
  if (!out.kept) {
    if (draft) {
      LivingLight rough = living_light(map, input, draft_spec(spec), now_ms);
      if (told()) return out;
      draft(std::move(rough));
    }
    relight::MoodSample mood;
    if (!map.light_rgb.empty())
      mood = mood_with_hung(mood_without(map_mood(map, out.world, input.mood_gain), out.world,
                                         out.tree, input.off, out.world.scene.lights),
                            out.world, out.tree, input.hung);
    out.field = relight::build_field(out.world.scene, spec, mood, &out.stats, now_ms);
    if (told()) {  // cut short, or whole and wanted by nobody: neither is kept
      out.field = {};
      return out;
    }
    if (store) store->write(key, relight::write_field(out.field));
  }
  lean_on_lamps(out.field, out.world.scene, input.lean);
  return out;
}

bool fills_its_box(const Map& map, size_t model) {
  constexpr double kFilled = 0.5;
  const Model& m = map.models[model];
  double seen[3] = {0, 0, 0};  // the faces' area along each axis, both ways
  double low[3] = {1e300, 1e300, 1e300}, high[3] = {-1e300, -1e300, -1e300};
  for (uint32_t i = 0; i < m.surface_count; ++i) {
    const Surface& s = map.surfaces[m.first_surface + i];
    if (s.alpha >= 0 && s.alpha < 1) return false;
    if (s.texture < map.textures.size()) {
      const Texture& t = map.textures[s.texture];
      if (t.clear || t.portal || t.fire || t.liquid != Liquid::none || t.name.starts_with('{'))
        return false;
    }
    for (uint32_t k = 0; k + 3 <= s.count; k += 3) {
      const float* a = map.vertices[map.indices[s.first + k]].pos;
      const float* b = map.vertices[map.indices[s.first + k + 1]].pos;
      const float* c = map.vertices[map.indices[s.first + k + 2]].pos;
      for (int x = 0; x < 3; ++x) {
        const int y = (x + 1) % 3, z = (x + 2) % 3;
        seen[x] += 0.5 * std::fabs(double(b[y] - a[y]) * double(c[z] - a[z]) -
                                   double(b[z] - a[z]) * double(c[y] - a[y]));
        low[x] = std::min({low[x], double(a[x]), double(b[x]), double(c[x])});
        high[x] = std::max({high[x], double(a[x]), double(b[x]), double(c[x])});
      }
    }
  }
  for (int x = 0; x < 3; ++x) {
    const int y = (x + 1) % 3, z = (x + 2) % 3;
    if (high[x] <= low[x]) return false;
    if (seen[x] < 2 * kFilled * (high[y] - low[y]) * (high[z] - low[z])) return false;
  }
  return true;
}

ShutDoors shut_doors(const Map& map) {
  std::vector<std::array<float, 3>> at(map.models.size());
  std::vector<uint8_t> door(map.models.size(), 0);
  for (const Entity& e : map.entities) {
    if (!e.get("classname").starts_with("func_door")) continue;
    const std::string& named = e.get_any_case("model");
    const long m = named.size() > 1 && named[0] == '*' ? std::atol(named.c_str() + 1) : 0;
    if (m < 1 || size_t(m) >= door.size()) continue;
    door[size_t(m)] = 1;
    float* o = at[size_t(m)].data();
    std::sscanf(e.get_any_case("origin").c_str(), "%f %f %f", &o[0], &o[1], &o[2]);
  }
  ShutDoors out;
  for (size_t m = 1; m < door.size(); ++m) {
    if (door[m] == 0 || !fills_its_box(map, m)) continue;
    bake::DoorBox box = {{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    const Model& model = map.models[m];
    for (uint32_t i = 0; i < model.surface_count; ++i) {
      const Surface& s = map.surfaces[model.first_surface + i];
      for (uint32_t k = s.first; k < s.first + s.count; ++k) {
        const float* v = map.vertices[map.indices[k]].pos;
        const float q[3] = {v[0] + at[m][0], v[1] + at[m][1], v[2] + at[m][2]};
        double p[3];
        to_engine(q, p);
        for (int x = 0; x < 3; ++x) {
          box.low[x] = std::min(box.low[x], static_cast<float>(p[x]));
          box.high[x] = std::max(box.high[x], static_cast<float>(p[x]));
        }
      }
    }
    out.model.push_back(static_cast<uint32_t>(m));
    out.boxes.push_back(box);
  }
  return out;
}

void lamp_levels(const LivingLight& light, std::span<const float> styles, std::vector<float>* out) {
  std::vector<float> linear(styles.size());
  for (size_t k = 0; k < styles.size(); k++)
    linear[k] = styles[k] <= 0 ? 0.0f : static_cast<float>(libm::pow(styles[k], kShown));
  out->assign(light.style.size(), 1.0f);
  for (size_t i = 0; i < light.style.size(); i++) {
    const int s = light.style[i];
    if (s >= 0 && size_t(s) < linear.size()) (*out)[i] = linear[size_t(s)];
  }
}

}  // namespace ge::brush
