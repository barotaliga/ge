// Quake II's menu plaque drawn large (q2_plaque.hpp).
//
// ge:summary The plaque's strokes, their light and shade, and the plate under them cleared
// ge:keywords menu q2 m_main_plaque plaque plate steel strokes tube light shade
// ge:skill ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#include "shooters_edge/games/q2/menu/q2_plaque.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include "shooters_edge/classic/carved_sheet.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::classic::enlarge;
using ge::classic::Sheet;
using ge::classic::stone_noise;
using Rgb = std::array<float, 3>;

// The painting the letters were measured on, by the FNV-1a print of its pixels.
constexpr uint64_t kPrint = 0xba39c7bfd77a60a5ULL;

struct Spot {
  float x, y;
};
// A stroke through its spots (a smooth curve, or straight from one to the next), its half width at
// the start and the end in texels, and how bright its steel is.
struct Stroke {
  std::span<const Spot> spots;
  bool curve = false;
  float from = .5f, to = .5f, bright = 1;
};

constexpr Spot kRing[] = {{12.6f, 7.4f}, {8.6f, 11.2f}, {6.6f, 17},     {7.4f, 23.4f},
                          {11, 28.6f},   {16, 30.9f},   {22, 30.9f},    {27.4f, 28.6f},
                          {31, 23.4f},   {31.8f, 17},   {29.8f, 11.2f}, {26, 7.4f}};
constexpr Spot kNailTop[] = {{15.2f, 24.5f}, {23, 24.5f}};
constexpr Spot kNailLeft[] = {{17.4f, 25}, {17.4f, 32}, {18, 42}};
constexpr Spot kNailRight[] = {{20.9f, 25}, {20.9f, 32}, {20.2f, 42}};
constexpr Spot kU1[] = {{11.2f, 47.5f}, {17, 47.5f}}, kU2[] = {{21.2f, 47.5f}, {27, 47.5f}};
constexpr Spot kU3[] = {{13.6f, 48}, {13.6f, 54}, {13.6f, 60}, {15.4f, 64}, {19.2f, 65.6f},
                        {23, 64},    {24.7f, 60}, {24.7f, 54}, {24.7f, 48}};
constexpr Spot kA1[] = {{14.2f, 69.5f}, {21.4f, 69.5f}}, kA2[] = {{18.9f, 70}, {13.2f, 86.5f}};
constexpr Spot kA3[] = {{21, 70}, {26.4f, 86.5f}}, kA4[] = {{15.4f, 80.5f}, {24.4f, 80.5f}};
constexpr Spot kA5[] = {{11.3f, 86.9f}, {16.6f, 86.9f}}, kA6[] = {{23.3f, 86.9f}, {28.7f, 86.9f}};
constexpr Spot kK1[] = {{11.3f, 90.5f}, {18.5f, 90.5f}}, kK2[] = {{22.2f, 90.5f}, {27.8f, 90.5f}};
constexpr Spot kK3[] = {{14.6f, 91}, {14.6f, 108}}, kK4[] = {{24.3f, 91.5f}, {15, 100.3f}};
constexpr Spot kK5[] = {{19.9f, 98.9f}, {23, 101.4f}, {25.2f, 106.6f}, {27.9f, 108.3f}};
constexpr Spot kK6[] = {{11.3f, 108.3f}, {18.3f, 108.3f}};
constexpr Spot kE1[] = {{12.3f, 111.4f}, {26.8f, 111.4f}}, kE2[] = {{15.4f, 112}, {15.4f, 128.5f}};
constexpr Spot kE3[] = {{16, 119.5f}, {21.4f, 119.5f}}, kE4[] = {{21.5f, 117.2f}, {21.5f, 122}};
constexpr Spot kE5[] = {{26.6f, 112}, {26.6f, 115}}, kE6[] = {{12.3f, 128.7f}, {26.9f, 128.7f}};
constexpr Spot kE7[] = {{26.9f, 124.4f}, {26.9f, 128.7f}};
constexpr Spot k21[] = {{14.4f, 136.6f}, {16, 133.2f}, {20, 132.2f}, {24.2f, 133.6f},
                        {25.6f, 137},    {24, 141.4f}, {19, 146.6f}, {13.5f, 151.9f}};
constexpr Spot k22[] = {{13.7f, 152}, {25.4f, 152}}, k23[] = {{25.7f, 150.2f}, {25.5f, 152}};

constexpr std::array<Stroke, 29> kStrokes = {{
    {kRing, true, .45f, .45f, 1},      {kNailTop, false, .55f, .55f, 1},
    {kNailLeft, true, .42f, .2f, .5f}, {kNailRight, true, .42f, .2f, .5f},
    {kU1, false, .55f, .55f, 1.3f},    {kU2, false, .55f, .55f, 1.3f},
    {kU3, true, .45f, .45f, 1},        {kA1, false, .55f, .55f, 1.2f},
    {kA2, false, .45f, .45f, 1},       {kA3, false, .45f, .45f, 1},
    {kA4, false, .45f, .45f, .9f},     {kA5, false, .6f, .6f, .9f},
    {kA6, false, .6f, .6f, .9f},       {kK1, false, .55f, .55f, 1.2f},
    {kK2, false, .55f, .55f, 1.2f},    {kK3, false, .45f, .45f, 1},
    {kK4, false, .5f, .5f, 1.15f},     {kK5, true, .45f, .55f, 1},
    {kK6, false, .6f, .6f, .9f},       {kE1, false, .55f, .55f, 1.3f},
    {kE2, false, .45f, .45f, 1},       {kE3, false, .45f, .45f, .9f},
    {kE4, false, .4f, .4f, 1},         {kE5, false, .4f, .4f, 1},
    {kE6, false, .55f, .55f, .85f},    {kE7, false, .45f, .45f, 1},
    {k21, true, .5f, .5f, 1.1f},       {k22, false, .55f, .55f, .95f},
    {k23, false, .45f, .45f, 1},
}};

// A stroke as short straight runs, its half width at each.
struct Run {
  Spot p;
  float half;
};
std::vector<Run> runs_of(const Stroke& s) {
  std::vector<Run> out;
  const auto n = static_cast<int>(s.spots.size());
  const auto at = [&](int i) { return s.spots[static_cast<size_t>(std::clamp(i, 0, n - 1))]; };
  const int steps = s.curve ? 10 : 1;
  for (int i = 0; i + 1 < n; i++)
    for (int k = i == 0 ? 0 : 1; k <= steps; k++) {
      const float t = static_cast<float>(k) / static_cast<float>(steps);
      const Spot a = at(i - 1), b = at(i), c = at(i + 1), e = at(i + 2);
      const auto mid = [&](float p, float q, float r, float u) {
        if (!s.curve) return q + (r - q) * t;
        return q + .5f * t * (r - p + t * (2 * p - 5 * q + 4 * r - u + t * (3 * (q - r) + u - p)));
      };
      const float along = (static_cast<float>(i) + t) / static_cast<float>(n - 1);
      out.push_back(
          {{mid(a.x, b.x, c.x, e.x), mid(a.y, b.y, c.y, e.y)}, s.from + (s.to - s.from) * along});
    }
  return out;
}

}  // namespace

ui::Image large_steel_plaque(const ui::Image& small, int d) {
  constexpr int kW = kSteelPlaqueW, kH = kSteelPlaqueH;
  if (small.width != kW || small.height != kH || d < 1) return {};
  uint64_t print = 0xcbf29ce484222325ULL;
  for (const uint8_t b : small.rgba) print = (print ^ b) * 0x100000001b3ULL;
  if (print != kPrint) return {};

  // The plate without its letters: the painting's slow light, what is brighter than steel in the
  // dark held down before it is spread.
  std::array<Sheet, 3> plate = {Sheet(kW, kH), Sheet(kW, kH), Sheet(kW, kH)};
  Sheet seen(kW, kH);
  const auto texel = [&small](int x, int y) {
    return &small.rgba[static_cast<size_t>(y * kW + x) * 4];
  };
  for (int y = 0; y < kH; y++)
    for (int x = 0; x < kW; x++) {
      seen.at(x, y) = texel(x, y)[3] >= 128 ? 1.0f : 0.0f;
      std::array<float, 3> sum{};
      float n = 0;
      for (int j = -3; j <= 3; j++)
        for (int i = -3; i <= 3; i++) {
          const int px = x + i, py = y + j;
          if (px < 0 || py < 0 || px >= kW || py >= kH || texel(px, py)[3] < 128) continue;
          const uint8_t* p = texel(px, py);
          if (p[1] > 46) continue;
          const float w = 1 / (1 + static_cast<float>(i * i + j * j) * .35f);
          for (size_t k = 0; k < 3; k++) sum[k] += w * static_cast<float>(p[k]);
          n += w;
        }
      for (size_t k = 0; k < 3; k++) plate[k].at(x, y) = n > 0 ? sum[k] / n : 24;
    }
  for (Sheet& s : plate) s = enlarge(s, d);
  // The outline without the painting's stairs: each texel leans on its neighbours first.
  Sheet round = seen;
  for (int pass = 0; pass < 3; pass++) {
    const Sheet was = round;
    for (int y = 0; y < kH; y++)
      for (int x = 0; x < kW; x++) {
        float sum = 0, n = 0;
        for (int j = -1; j <= 1; j++)
          for (int i = -1; i <= 1; i++) {
            const float w = (i == 0 ? 2.0f : 1.0f) * (j == 0 ? 2.0f : 1.0f);
            const bool on = x + i >= 0 && y + j >= 0 && x + i < kW && y + j < kH;
            // Past the painting's side edges the plate goes on, so it is not rounded there.
            const float v = on ? was.get(x + i, y + j) : was.get(x, y);
            sum += w * v;
            n += w;
          }
        round.at(x, y) = sum / n;
      }
  }
  const Sheet cover = ge::classic::edge_at(enlarge(round, d), .5f);

  // The strokes: each pixel takes the brightest steel over it, and the deepest shade beside it.
  const int w = kW * d, h = kH * d;
  const float unit = static_cast<float>(d);
  Sheet steel(w, h), lit(w, h), shade(w, h), near(w, h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) near.at(x, y) = 1e9f;
  for (const Stroke& s : kStrokes) {
    const std::vector<Run> runs = runs_of(s);
    for (size_t i = 0; i + 1 < runs.size(); i++) {
      const Run &a = runs[i], &b = runs[i + 1];
      const float vx = b.p.x - a.p.x, vy = b.p.y - a.p.y, len2 = vx * vx + vy * vy;
      if (len2 <= 0) continue;
      constexpr float kReach = 3;
      const int x0 = std::max(0, static_cast<int>((std::min(a.p.x, b.p.x) - kReach) * unit));
      const int x1 = std::min(w - 1, static_cast<int>((std::max(a.p.x, b.p.x) + kReach) * unit));
      const int y0 = std::max(0, static_cast<int>((std::min(a.p.y, b.p.y) - kReach) * unit));
      const int y1 = std::min(h - 1, static_cast<int>((std::max(a.p.y, b.p.y) + kReach) * unit));
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
          const float px = (static_cast<float>(x) + .5f) / unit;
          const float py = (static_cast<float>(y) + .5f) / unit;
          const auto off = [&](float qx, float qy) {
            const float t = std::clamp(((qx - a.p.x) * vx + (qy - a.p.y) * vy) / len2, 0.0f, 1.0f);
            return Spot{qx - a.p.x - t * vx, qy - a.p.y - t * vy};
          };
          const Spot o = off(px, py), under = off(px - .35f, py - .5f);
          const float far = std::hypot(o.x, o.y), half = a.half;
          const float over = std::clamp((half - far) * unit + .5f, 0.0f, 1.0f);
          const float dark =
              1 - std::clamp((std::hypot(under.x, under.y) - half) / 1.9f, 0.0f, 1.0f);
          shade.at(x, y) = std::max(shade.at(x, y), dark);
          if (over <= 0) continue;
          // A round bar: its side turned up and to the left takes the light.
          const float nx = o.x / half, ny = o.y / half;
          const float nz = std::sqrt(std::max(0.0f, 1 - std::min(1.0f, nx * nx + ny * ny)));
          const float glow = std::max(0.0f, -.42f * nx - .80f * ny + .43f * nz);
          // How much of the sky the bar's length shows: one that lies flat more than an upright.
          const float flat = std::abs(vx) / std::sqrt(len2);
          const float gleam =
              .9f + .35f * std::pow(std::max(0.0f, std::sin(px * .55f + py * .21f)), 4.0f);
          const float light = gleam * s.bright * (44 + (62 + 62 * flat) * glow + 24 * flat);
          // The run whose middle is nearest lights it, so a bend made of runs stays smooth.
          if (far < near.at(x, y)) {
            lit.at(x, y) = light;
            near.at(x, y) = far;
          }
          steel.at(x, y) = std::max(steel.at(x, y), over);
        }
    }
  }

  ui::Image out = ui::make_image(w, h, {0, 0, 0, 0});
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const float tx = (static_cast<float>(x) + .5f) / unit;
      const float ty = (static_cast<float>(y) + .5f) / unit;
      const float fine = stone_noise(tx, ty, .4f, 11) * .6f + stone_noise(tx, ty, .2f, 12) * .4f;
      const float brushed = stone_noise(tx, ty * .25f, .5f, 13);
      // The rivet's hole near the bottom goes through, a dark ring round it.
      const float hole = std::hypot(tx - 19.5f, ty - 159);
      const float k = (1 + .10f * fine + .07f * brushed) * (1 - .62f * shade.get(x, y)) *
                      (.25f + .75f * std::clamp((hole - 1.9f) / 1.6f, 0.0f, 1.0f));
      // The plate's rim catches a little light where it turns away at the bottom.
      const int in = std::max(1, d * 9 / 10);
      const bool low =
          ty > 140 && hole > 5 && (x + in >= w || y + in >= h || cover.get(x + in, y + in) < .5f);
      const float rim = low ? 26 * std::min(1.0f, (ty - 140) / 14) : 0;
      const float s = steel.get(x, y), l = lit.get(x, y) * (1 + .06f * fine);
      const Rgb bar = {l * 1.01f, l * .985f, l};
      uint8_t* p =
          &out.rgba[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4];
      for (size_t c = 0; c < 3; c++) {
        const float v = plate[c].get(x, y) * k + rim;
        p[c] = static_cast<uint8_t>(std::clamp(v + (bar[c] - v) * s + .5f, 0.0f, 255.0f));
      }
      p[3] = static_cast<uint8_t>(
          std::lround(cover.get(x, y) * std::clamp((hole - 1.4f) * unit, 0.0f, 1.0f) * 255));
    }
  return out;
}

}  // namespace shooters_edge::menu
