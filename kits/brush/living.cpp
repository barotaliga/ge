// The map's world as a field's scene, the lightmaps read at a point of a triangle, and the field
// worked out over both.
//
// ge:summary Defines living_light, map_mood (the lightmap at a point) and lamp_levels
// ge:keywords bsp brush living-light relight map_mood lightmap bilinear barycentric lamp_levels
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#include "brush/living.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <type_traits>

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

std::string living_key(const Map& map, const MapScene& world, double mood_gain,
                       const relight::Spec& spec) {
  KeyBytes k;
  const bake::Scene& s = world.scene;
  k.add_all(s.positions);
  k.add_all(s.indices);
  k.add_all(s.tri_material);
  k.add_all(s.tri_open);
  for (const bake::Material& m : s.materials) {
    k.add_all(m.albedo);
    k.add_all(m.emit);
    k.add(uint32_t{m.sky});
  }
  k.add_all(s.sky);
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
  if (spec.mood > 0 || spec.learn > 0) {
    k.add(mood_gain);
    k.add_all(map.light_rgb);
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
  out.world = map_scene(map, input.light,
                        {.world_only = true, .resting = true, .dark_panels = input.panels});
  bake::Scene& scene = out.world.scene;
  if (std::none_of(scene.materials.begin(), scene.materials.end(),
                   [](const bake::Material& m) { return m.sky; }))
    for (float& s : scene.sky) s = 0;  // no face shows a sky: nothing may take a crack for one
  out.style = input.style;
  out.style.resize(out.world.scene.lights.size(), 0);
  out.sky = input.sky;
  out.sky.resize(out.style.size(), 0);
  std::string key;
  if (store) {
    key = living_key(map, out.world, input.mood_gain, spec);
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
    if (!map.light_rgb.empty()) mood = map_mood(map, out.world, input.mood_gain);
    out.field = relight::build_field(out.world.scene, spec, mood, &out.stats, now_ms);
    if (told()) {  // cut short, or whole and wanted by nobody: neither is kept
      out.field = {};
      return out;
    }
    if (store) store->write(key, relight::write_field(out.field));
  }
  out.tree = bake::build_bvh(out.world.scene);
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

void lamp_levels(const LivingLight& light, std::span<const float> styles, std::vector<float>* out,
                 float open) {
  std::vector<float> linear(styles.size());
  for (size_t k = 0; k < styles.size(); k++)
    linear[k] = styles[k] <= 0 ? 0.0f : static_cast<float>(libm::pow(styles[k], kShown));
  out->assign(light.style.size(), 1.0f);
  for (size_t i = 0; i < light.style.size(); i++) {
    const int s = light.style[i];
    if (s >= 0 && size_t(s) < linear.size()) (*out)[i] = linear[size_t(s)];
    if (i < light.sky.size() && light.sky[i] != 0) (*out)[i] *= open;
  }
}

}  // namespace ge::brush
