// WHERE THE SOLO PLAYER WENT, for the `campaign-play` lab: the level's own floors from above
// (engine/overview), drawn on the CPU from the map file's up-facing faces under their lightmaps,
// with his trail over them, dark where it begins and light where it ends, a cross where he died,
// a disc where he began and a ring where he got out.
//
// Header-only, beside the labs (a lab's helper never goes into a library: the labs skill).
//
// ge:summary The solo player's trail, deaths, start and exit drawn over the level's real floors
// ge:keywords lab campaign-play trail picture overview floors top-down deaths solo_picture
// ge:skill shooterbots labs
// ge:test tests/shooters_edge_solo_q1_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "lab/raster.hpp"
#include "overview/plate.hpp"
#include "play/level_run.hpp"
#include "shooter/trace.hpp"
#include "vfs/palette.hpp"

namespace shooters_edge::labs {

namespace gl = ge::lab;
namespace ov = ge::overview;

// The highest floor of every column of `m`'s world, in its picture's colours where the map holds
// it (`palette`; null: stone) under its lightmap.
inline ov::Floors solo_floors(const ge::brush::Map& m, const ov::Frame& fr,
                              const ge::vfs::Palette* palette) {
  constexpr int kSamples = 2;  // a pixel, each way
  constexpr float kStone[3] = {0.52f, 0.46f, 0.38f};
  // The lightmaps' own brightness is for a dark room; where the pictures lie elsewhere, stone.
  const float lit_by = palette != nullptr ? 2.2f : 1.4f;
  ov::Floors out = ov::empty_floors(fr, kSamples);
  const ge::brush::Model& world = m.models[0];
  for (uint32_t f = world.first_surface; f < world.first_surface + world.surface_count; f++) {
    const ge::brush::Surface& s = m.surfaces[f];
    if (s.kind == ge::brush::SurfaceKind::sky) continue;
    const ge::brush::Texture& tex = m.textures[s.texture];
    const bool wet = s.kind == ge::brush::SurfaceKind::liquid;
    const ge::brush::Lightmap* lit =
        s.lightmap >= 0 ? &m.lightmaps[static_cast<size_t>(s.lightmap)] : nullptr;
    for (uint32_t i = s.first; i + 2 < s.first + s.count; i += 3) {
      const ge::brush::Vertex* v[3];
      float x[3], y[3];
      for (int k = 0; k < 3; k++) {
        v[k] = &m.vertices[m.indices[i + static_cast<uint32_t>(k)]];
        x[k] = fr.px(static_cast<double>(v[k]->pos[0])) * kSamples;
        y[k] = fr.py(static_cast<double>(v[k]->pos[1])) * kSamples;
      }
      const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
      if (v[0]->nrm[2] < 0.3f || std::fabs(area) < 1e-4f) continue;
      const int x0 = std::max(0, static_cast<int>(std::min({x[0], x[1], x[2]})));
      const int x1 = std::min(out.w - 1, static_cast<int>(std::max({x[0], x[1], x[2]})) + 1);
      const int y0 = std::max(0, static_cast<int>(std::min({y[0], y[1], y[2]})));
      const int y1 = std::min(out.h - 1, static_cast<int>(std::max({y[0], y[1], y[2]})) + 1);
      for (int py = y0; py <= y1; py++)
        for (int px = x0; px <= x1; px++) {
          const float cx = static_cast<float>(px) + 0.5f, cy = static_cast<float>(py) + 0.5f;
          float w[3];
          w[1] = ((cx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (cy - y[0])) / area;
          w[2] = ((x[1] - x[0]) * (cy - y[0]) - (cx - x[0]) * (y[1] - y[0])) / area;
          w[0] = 1 - w[1] - w[2];
          if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
          const auto blend = [&](auto of) {
            return of(*v[0]) * w[0] + of(*v[1]) * w[1] + of(*v[2]) * w[2];
          };
          const float z = blend([](const auto& a) { return a.pos[2]; });
          const size_t at =
              static_cast<size_t>(py) * static_cast<size_t>(out.w) + static_cast<size_t>(px);
          std::vector<float>& high = wet ? out.wet : out.top;
          if (z <= high[at]) continue;
          high[at] = z;
          float rgb[3] = {kStone[0], kStone[1], kStone[2]};
          if (palette != nullptr && !tex.indexed.empty()) {
            const auto wrap = [](float t, uint32_t n) {
              const auto whole = static_cast<int64_t>(std::floor(t));
              const auto size = static_cast<int64_t>(n);
              return static_cast<size_t>((whole % size + size) % size);
            };
            const size_t tx = wrap(blend([](const auto& a) { return a.st[0]; }), tex.width);
            const size_t ty = wrap(blend([](const auto& a) { return a.st[1]; }), tex.height);
            const size_t c = tex.indexed[ty * tex.width + tx];
            for (size_t k = 0; k < 3; k++)
              rgb[k] = static_cast<float>(palette->rgb[c * 3 + k]) / 255;
          }
          if (wet) {
            if (rgb[0] == kStone[0]) rgb[0] = 0.2f, rgb[1] = 0.35f, rgb[2] = 0.45f;
            out.wkind[at] = tex.liquid == ge::brush::Liquid::lava    ? ov::kLava
                            : tex.liquid == ge::brush::Liquid::slime ? ov::kSlime
                                                                     : ov::kWater;
          } else if (lit != nullptr && lit->width > 0 && lit->height > 0) {
            const auto luxel = [](float t, uint32_t n) {
              return static_cast<size_t>(
                  std::clamp(t * static_cast<float>(n), 0.f, static_cast<float>(n) - 1));
            };
            const size_t lx = luxel(blend([](const auto& a) { return a.lm[0]; }), lit->width);
            const size_t ly = luxel(blend([](const auto& a) { return a.lm[1]; }), lit->height);
            const uint8_t* l = &m.light_rgb[lit->offset + (ly * lit->width + lx) * 3];
            for (int k = 0; k < 3; k++) rgb[k] *= 0.35f + lit_by * static_cast<float>(l[k]) / 255;
          }
          std::vector<float>& into = wet ? out.wrgb : out.rgb;
          for (size_t k = 0; k < 3; k++) into[at * 3 + k] = std::min(rgb[k], 1.f);
        }
    }
  }
  return out;
}

// What is drawn of a run: the way that got through, where he died, and whether he got out.
struct SoloDrawn {
  std::span<const ge::shooter::Vec3f> trail;
  std::span<const ge::play::LevelDeath> died;
  bool out = false;
};

// `r` over the map in `file`; false with the reason in `*error`.
inline bool solo_picture(std::span<const uint8_t> file, const ge::vfs::Palette* palette,
                         const SoloDrawn& r, int most_px, gl::Picture* out, std::string* error) {
  ge::brush::Map m;
  if (!ge::brush::read_bsp(file, &m, error)) return false;
  double lo[3], hi[3];
  for (int k = 0; k < 3; k++) {
    lo[k] = static_cast<double>(m.models[0].mins[k]);
    hi[k] = static_cast<double>(m.models[0].maxs[k]);
  }
  const ov::Frame fr = ov::frame_for(lo, hi, most_px);
  const ge::ui::Image floors = ov::shade_floors(solo_floors(m, fr, palette), fr);
  *out = {floors.width, floors.height, floors.rgba};

  using ge::shooter::Vec3f;
  const auto x = [&](Vec3f p) { return static_cast<double>(fr.px(static_cast<double>(p.x))); };
  const auto y = [&](Vec3f p) { return static_cast<double>(fr.py(static_cast<double>(p.y))); };
  constexpr float kJump = 200;  // units between two marks of the trail: he was carried
  const gl::Rgba dark{20, 16, 12, 255};
  for (int pass = 0; pass < 2; pass++)
    for (size_t i = 1; i < r.trail.size(); i++) {
      const Vec3f a = r.trail[i - 1], b = r.trail[i];
      if (ge::shooter::length(b - a) > kJump) continue;
      const float late = static_cast<float>(i) / static_cast<float>(r.trail.size());
      const auto mix = [&](float from, float to) {
        return static_cast<uint8_t>(from + (to - from) * late);
      };
      const gl::Rgba c{mix(230, 255), mix(90, 235), mix(30, 120), 255};
      gl::draw_line(*out, x(a), y(a), x(b), y(b), pass == 0 ? dark : c, pass == 0 ? 6 : 3);
    }
  const gl::Rgba red{235, 40, 40, 255}, green{70, 220, 90, 255}, white{255, 255, 255, 255};
  for (const ge::play::LevelDeath& d : r.died) {
    const auto px = static_cast<double>(fr.px(d.at[0])), py = static_cast<double>(fr.py(d.at[1]));
    for (int pass = 0; pass < 2; pass++)
      for (const double way : {-1.0, 1.0})
        gl::draw_line(*out, px - 7, py - 7 * way, px + 7, py + 7 * way, pass == 0 ? dark : red,
                      pass == 0 ? 6 : 3);
  }
  if (!r.trail.empty()) {
    gl::fill_disc(*out, x(r.trail.front()), y(r.trail.front()), 10, dark);
    gl::fill_disc(*out, x(r.trail.front()), y(r.trail.front()), 7, green);
    if (r.out)
      for (const double wide : {9.0, 10.0, 11.0, 12.0})
        gl::draw_ring(*out, x(r.trail.back()), y(r.trail.back()), wide, white);
  }
  return true;
}

}  // namespace shooters_edge::labs
