// A scene's lights sorted by their real sources (draw_data.hpp's sort_scene_lights; the sorting
// itself is brush/light_sources.hpp's).
//
// ge:summary A scene's lights sorted by their real sources, the fills handed, the accents made
// ge:keywords light-sources fill-light handed atlas-glow accent r_light_sources r_light_accents
// ge:skill brush
// ge:test tests/brush_light_sources_test.cpp
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/light_sources.hpp"
#include "brush/srgb.hpp"

namespace ge::brush::app {

std::vector<TextureGlow> atlas_glows(const Scene& scene) {
  std::vector<TextureGlow> out(scene.map.textures.size());
  const Atlas& a = scene.textures;
  if (a.levels.empty()) return out;
  std::vector<bool> done(out.size(), false);
  for (size_t si = 0; si < scene.face_runs.size() && si < scene.map.surfaces.size(); ++si) {
    const uint32_t first = scene.face_runs[si][0], count = scene.face_runs[si][1];
    const uint32_t tex = scene.map.surfaces[si].texture;
    if (count < 3 || tex >= out.size() || done[tex]) continue;
    done[tex] = true;
    const DrawVertex& v0 = scene.vertices[scene.indices[first]];
    const auto x0 = uint32_t(v0.rect[0]), y0 = uint32_t(v0.rect[1]);
    const uint32_t x1 = std::min(x0 + uint32_t(v0.rect[2]), a.width),
                   y1 = std::min(y0 + uint32_t(v0.rect[3]), a.height);
    double sum[3] = {0, 0, 0}, lit = 0, n = 0;
    for (uint32_t y = y0; y < y1; ++y)
      for (uint32_t x = x0; x < x1; ++x) {
        const uint8_t* t = &a.levels[0][(size_t(y) * a.width + x) * 4];
        n += 1;
        if (t[3] != 255) continue;
        lit += 1;
        for (int k = 0; k < 3; ++k) sum[k] += srgb_decode(t[k]);
      }
    if (n > 0) out[tex].share = lit / n;
    if (lit > 0)
      for (int k = 0; k < 3; ++k) out[tex].colour[k] = sum[k] / lit;
  }
  return out;
}

size_t sort_scene_lights(Scene& scene, bool hand, bool accents) {
  const std::vector<TextureGlow> glows = atlas_glows(scene);
  std::vector<LightAt> at;
  at.reserve(scene.lights.size());
  for (PointLight& l : scene.lights) {
    LightAt a;
    for (int k = 0; k < 3; ++k) a.pos[k] = l.home[k] = l.pos[k];
    a.reach = l.reach;
    a.fixture = l.flame || l.fire != Fire::none || l.globe || l.panel || l.fitted;
    a.aimed = l.spot;
    at.push_back(a);
  }
  const std::vector<SourcedLight> sorted = sort_lights(scene.map, at, glows);
  size_t handed = 0;
  for (size_t i = 0; i < scene.lights.size(); ++i) {
    PointLight& l = scene.lights[i];
    if (l.physical) continue;  // a glowing pool's own light is its source
    l.source = sorted[i].kind;
    // Without handing, only a lamp shows its source; a light that sees one from afar stays a fill.
    if (!hand && sorted[i].handed) l.source = LightSource::fill;
    l.seen = l.source != LightSource::fill;
    if (hand && sorted[i].handed) {
      for (int k = 0; k < 3; ++k) l.pos[k] = sorted[i].at[k];
      ++handed;
    }
  }
  scene.accents.clear();
  if (accents) scene.accents = accent_lights(scene.map, glows);
  return handed;
}

void add_accents(const Scene& scene, const double eye[3], size_t most,
                 std::vector<DynamicLight>& out) {
  std::vector<std::pair<double, size_t>> near;
  near.reserve(scene.accents.size());
  for (size_t i = 0; i < scene.accents.size(); ++i) {
    const AccentLight& a = scene.accents[i];
    double d2 = 0;
    for (int k = 0; k < 3; ++k) d2 += (a.pos[k] - eye[k]) * (a.pos[k] - eye[k]);
    near.push_back({std::sqrt(d2) - a.radius, i});
  }
  const size_t n = std::min(most, near.size());
  std::partial_sort(near.begin(), near.begin() + std::ptrdiff_t(n), near.end());
  for (size_t j = 0; j < n; ++j) {
    const AccentLight& a = scene.accents[near[j].second];
    DynamicLight l;
    for (int k = 0; k < 3; ++k) l.pos[k] = a.pos[k];
    l.radius = a.radius;
    for (int k = 0; k < 3; ++k) l.colour[k] = a.colour[k];
    l.accent = true;
    out.push_back(l);
  }
}

}  // namespace ge::brush::app
