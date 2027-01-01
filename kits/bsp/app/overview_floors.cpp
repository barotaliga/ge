// A classic BSP map seen from above (overview_floors.hpp).
//
// ge:summary A brush map's top floor a pixel in its texture and light, for the overview
// ge:keywords overview map-floors top-floor liquid
// ge:skill bsp map-design
#include "bsp/app/overview_floors.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "bsp/map.hpp"

namespace ge::bsp::app {

namespace {
namespace ov = ge::overview;
}  // namespace

namespace {

// A texel of the atlas's level `mip` at the vertex's texture rectangle (mip 0 texels).
void texel(const Atlas& a, int mip, const float rect[4], double s, double t, float out[3]) {
  if (a.levels.empty()) {
    out[0] = out[1] = out[2] = 0.5f;
    return;
  }
  mip = std::min<int>(mip, int(a.levels.size()) - 1);
  const double k = 1.0 / double(1 << mip);
  const uint32_t aw = std::max<uint32_t>(1, a.width >> mip);
  const uint32_t ah = std::max<uint32_t>(1, a.height >> mip);
  const double rw = std::max(1.0, rect[2] * k), rh = std::max(1.0, rect[3] * k);
  const auto x = uint32_t(rect[0] * k + ov::wrap(s * k, rw));
  const auto y = uint32_t(rect[1] * k + ov::wrap(t * k, rh));
  const uint8_t* p =
      &a.levels[size_t(mip)][(size_t(std::min(y, ah - 1)) * aw + std::min(x, aw - 1)) * 4];
  out[0] = p[0] / 255.0f;
  out[1] = p[1] / 255.0f;
  out[2] = p[2] / 255.0f;
}

// The light at the lightmap atlas's uv, bilinear, 0..~2 (128 the light as baked).
void light_at(const Atlas& a, double u, double v, float out[3]) {
  if (a.levels.empty() || a.width == 0) {
    out[0] = out[1] = out[2] = 1;
    return;
  }
  const double x = u * a.width - 0.5, y = v * a.height - 0.5;
  const int x0 = std::clamp(int(std::floor(x)), 0, int(a.width) - 1);
  const int y0 = std::clamp(int(std::floor(y)), 0, int(a.height) - 1);
  const int x1 = std::min(x0 + 1, int(a.width) - 1), y1 = std::min(y0 + 1, int(a.height) - 1);
  const double fx = std::clamp(x - x0, 0.0, 1.0), fy = std::clamp(y - y0, 0.0, 1.0);
  const auto& L = a.levels[0];
  for (int c = 0; c < 3; ++c) {
    const auto at = [&](int xx, int yy) {
      return L[(size_t(yy) * a.width + size_t(xx)) * 4 + size_t(c)];
    };
    const double top = at(x0, y0) * (1 - fx) + at(x1, y0) * fx;
    const double bot = at(x0, y1) * (1 - fx) + at(x1, y1) * fx;
    out[c] = float((top * (1 - fy) + bot * fy) / 128.0);
  }
}

}  // namespace

// A triangle of the scene on the floors' samples: its corners there and their heights.
struct FloorTriangle {
  const DrawVertex* corner[3];
  double x[3], y[3], height[3];
  double twice_area;

  // The sample at (px, py) as weights of the three corners; false outside the triangle.
  bool weights_at(double px, double py, double w[3]) const {
    w[0] = seen_from(px, py, 1, 2) / twice_area;
    w[1] = seen_from(px, py, 2, 0) / twice_area;
    w[2] = 1 - w[0] - w[1];
    return std::none_of(w, w + 3, [](double share) { return share < -1e-6; });
  }
  // Twice the signed area of the triangle a point makes with corners `a` and `b`.
  double seen_from(double px, double py, int a, int b) const {
    return (x[a] - px) * (y[b] - py) - (x[b] - px) * (y[a] - py);
  }
  // A number of the corners (read by `of`) at those weights.
  template <typename Of>
  double mixed(const double w[3], Of of) const {
    return w[0] * of(*corner[0]) + w[1] * of(*corner[1]) + w[2] * of(*corner[2]);
  }
};

namespace {

// The columns whose highest floor is a beam overhead given the floor under it. `under` and
// `under_rgb` are each column's second highest floor.
void see_under_beams(ov::Floors& floors, const std::vector<float>& under,
                     const std::vector<float>& under_rgb, double samples_a_unit) {
  const int w = floors.w, h = floors.h;
  const int wide = std::max(1, int(kBeamWide * samples_a_unit));
  const float level = 8;  // units: floors this near in height are one surface
  // How far each column's surface runs along its row and along its column, in samples.
  std::vector<int> across(size_t(w) * size_t(h), 0), along(size_t(w) * size_t(h), 0);
  const auto runs = [&](std::vector<int>& out, int outer, int inner, auto at) {
    for (int o = 0; o < outer; ++o) {
      int start = 0;
      for (int i = 1; i <= inner; ++i) {
        const bool joined = i < inner && floors.top[at(o, i)] > ov::kNone &&
                            floors.top[at(o, i - 1)] > ov::kNone &&
                            std::fabs(floors.top[at(o, i)] - floors.top[at(o, i - 1)]) <= level;
        if (joined) continue;
        for (int k = start; k < i; ++k) out[at(o, k)] = i - start;
        start = i;
      }
    }
  };
  runs(across, h, w, [w](int row, int column) { return size_t(row) * size_t(w) + size_t(column); });
  runs(along, w, h, [w](int column, int row) { return size_t(row) * size_t(w) + size_t(column); });
  std::vector<size_t> seen;
  for (size_t s = 0; s < floors.top.size(); ++s) {
    if (floors.top[s] <= ov::kNone || under[s] <= ov::kNone) continue;
    if (floors.top[s] - under[s] < kBeamOver || std::min(across[s], along[s]) > wide) continue;
    seen.push_back(s);
  }
  for (const size_t s : seen) {
    floors.top[s] = under[s];
    for (size_t c = 0; c < 3; ++c) floors.rgb[s * 3 + c] = under_rgb[s * 3 + c];
  }
}

}  // namespace

ov::Floors overview_floors(const Scene& scene, const ov::Frame& fr, int ss, bool under_beams,
                           float ceiling) {
  ov::Floors floors = ov::empty_floors(fr, ss);
  // Each column's second highest floor, kept only to look under a beam.
  std::vector<float> under, under_rgb;
  if (under_beams) {
    under.assign(floors.top.size(), ov::kNone);
    under_rgb.assign(floors.rgb.size(), 0.0f);
  }
  // The texture's level: a texel a unit, `scale * ss` samples a unit.
  const double samples_a_unit = fr.scale * ss;
  int mip = 0;
  while (mip < 3 && samples_a_unit * (1 << (mip + 1)) <= 1.0) ++mip;
  const double to_m = 1 / kUnitM;
  for (size_t first = 0; first + 2 < scene.indices.size(); first += 3) {
    FloorTriangle tri;
    for (size_t c = 0; c < 3; ++c) tri.corner[c] = &scene.vertices[scene.indices[first + c]];
    const DrawVertex& lead = *tri.corner[0];
    const uint32_t kind = lead.kind;
    if (kind == kSky || kind == kHidden) continue;
    // Walls and ceilings are left out: the three normals lean up too little.
    if (tri.corner[0]->nrm[1] + tri.corner[1]->nrm[1] + tri.corner[2]->nrm[1] < 0.45) continue;
    for (int c = 0; c < 3; ++c) {
      tri.x[c] = double(fr.px(tri.corner[c]->pos[0] * to_m)) * ss;
      tri.y[c] = double(fr.py(tri.corner[c]->pos[2] * to_m)) * ss;
      tri.height[c] = tri.corner[c]->pos[1] * to_m;
    }
    if (std::min({tri.height[0], tri.height[1], tri.height[2]}) > ceiling) continue;
    tri.twice_area = (tri.x[1] - tri.x[0]) * (tri.y[2] - tri.y[0]) -
                     (tri.x[2] - tri.x[0]) * (tri.y[1] - tri.y[0]);
    if (std::fabs(tri.twice_area) < 1e-9) continue;
    const bool liquid = kind == kWater || kind == kSlime || kind == kLava;
    const bool lit = !liquid && kind != kTele;
    std::vector<float>& tops = liquid ? floors.wet : floors.top;
    std::vector<float>& colours = liquid ? floors.wrgb : floors.rgb;
    const auto [left, right] = std::minmax_element(tri.x, tri.x + 3);
    const auto [upper, lower] = std::minmax_element(tri.y, tri.y + 3);
    const int columns[2] = {std::max(0, int(std::floor(*left))),
                            std::min(floors.w - 1, int(std::ceil(*right)))};
    const int rows[2] = {std::max(0, int(std::floor(*upper))),
                         std::min(floors.h - 1, int(std::ceil(*lower)))};
    for (int row = rows[0]; row <= rows[1]; ++row) {
      for (int column = columns[0]; column <= columns[1]; ++column) {
        double w[3];
        if (!tri.weights_at(column + 0.5, row + 0.5, w)) continue;
        const auto height =
            float(w[0] * tri.height[0] + w[1] * tri.height[1] + w[2] * tri.height[2]);
        const size_t sample = size_t(row) * size_t(floors.w) + size_t(column);
        // Under the highest floor so far: kept as the floor under it, when that is asked for.
        const bool below = height <= tops[sample];
        // (A face at the highest floor's own height is that floor again, never the one under.)
        if (below &&
            (liquid || !under_beams || height <= under[sample] || height > tops[sample] - 1.0f))
          continue;
        if (!below && under_beams && !liquid) {
          under[sample] = tops[sample];
          for (size_t channel = 0; channel < 3; ++channel)
            under_rgb[sample * 3 + channel] = colours[sample * 3 + channel];
        }
        if (below)
          under[sample] = height;
        else
          tops[sample] = height;
        float* const into = below ? &under_rgb[sample * 3] : &colours[sample * 3];
        float colour[3], light[3] = {1, 1, 1};
        texel(scene.textures, mip, lead.rect,
              tri.mixed(w, [](const DrawVertex& v) { return v.st[0]; }),
              tri.mixed(w, [](const DrawVertex& v) { return v.st[1]; }), colour);
        if (lit)
          light_at(scene.light, tri.mixed(w, [](const DrawVertex& v) { return v.lm[0]; }),
                   tri.mixed(w, [](const DrawVertex& v) { return v.lm[1]; }), light);
        for (size_t channel = 0; channel < 3; ++channel)
          into[channel] = std::min(1.0f, colour[channel] * (0.5f + 1.25f * light[channel]));
        if (liquid) floors.wkind[sample] = uint8_t(kind);
      }
    }
  }
  // Twice: where two beams cross, the square they share is thin only once both are seen under.
  for (int pass = 0; pass < 2 && under_beams; ++pass)
    see_under_beams(floors, under, under_rgb, samples_a_unit);
  return floors;
}

ov::Frame overview_frame(const Scene& scene, int max_px) {
  const double k = 1 / kUnitM;
  const double lo[3] = {scene.mins[0] * k, scene.mins[2] * k, scene.mins[1] * k};
  const double hi[3] = {scene.maxs[0] * k, scene.maxs[2] * k, scene.maxs[1] * k};
  return ov::frame_for(lo, hi, max_px);
}

ov::Mesh overview_box(const Scene& scene) {
  ov::Mesh out;
  if (scene.textures.levels.empty()) return out;
  // Off the finest level still held (free_finer_textures).
  size_t held = 0;
  while (held + 1 < scene.textures.levels.size() && scene.textures.levels[held].empty()) ++held;
  const float t = 1.0f / float(1u << held);
  const double k = 1 / kUnitM;
  for (const DrawVertex& v : scene.vertices) {
    out.pos.insert(out.pos.end(), {float(v.pos[0] * k), float(v.pos[2] * k), float(v.pos[1] * k)});
    out.st.insert(out.st.end(), {v.st[0] * t, v.st[1] * t});
    out.rect.insert(out.rect.end(), {v.rect[0] * t, v.rect[1] * t, v.rect[2] * t, v.rect[3] * t});
  }
  out.idx = scene.indices;
  out.tw = int(scene.textures.width >> held);
  out.th = int(scene.textures.height >> held);
  out.tex.assign(scene.textures.levels[held].begin(), scene.textures.levels[held].end());
  return out;
}

}  // namespace ge::bsp::app
