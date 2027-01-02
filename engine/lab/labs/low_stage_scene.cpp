// The `gpu-low-stage` lab's yard drawn in code, its runs, and the painter that is its twin.
//
// ge:summary Draws the gpu-low-stage lab's yard, lays it out at a tick and paints it on the CPU
// ge:keywords lab low stage yard hills floor flame gate walker runs painter
// ge:skill render labs
#include "lab/labs/low_stage_scene.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "lab/labs/sprite_figure.hpp"

namespace ge::lab::low_stage_scene {

namespace {

namespace gr = render;
namespace sf = sprite_figure;

constexpr uint32_t kHills = 0, kStone = 1, kTorch = 2, kFlame0 = 3, kFlames = 4,
                   kGate0 = kFlame0 + kFlames, kGates = 5, kFigure = kGate0 + kGates;
constexpr uint32_t kSide = 2;  // the walker's picture from its right hand
constexpr int kFloor = 168;    // the stage's row the floor begins on

vfs::HoledPicture blank(uint32_t w, uint32_t h, float ox, float oy) {
  vfs::HoledPicture p;
  p.picture.width = static_cast<int>(w);
  p.picture.height = static_cast<int>(h);
  p.picture.indices.assign(size_t{w} * h, 0);
  p.there.assign(size_t{w} * h, 0);
  p.origin[0] = ox;
  p.origin[1] = oy;
  return p;
}
void put(vfs::HoledPicture& p, uint32_t x, uint32_t y, uint32_t ramp, int shade) {
  const size_t i = size_t{y} * static_cast<size_t>(p.picture.width) + x;
  p.picture.indices[i] = static_cast<uint8_t>(ramp * 16 + std::clamp(shade, 0, 15));
  p.there[i] = 1;
}

vfs::HoledPicture hills() {
  vfs::HoledPicture p = blank(kWidth, kHeight, 0, 0);
  for (uint32_t x = 0; x < kWidth; ++x) {
    const int far =
        88 + static_cast<int>(18 * core::libm::sin(x * 0.021) + 6 * core::libm::sin(x * 0.07));
    const int near = 128 + static_cast<int>(14 * core::libm::sin(x * 0.033 + 2));
    for (uint32_t y = 0; y < kHeight; ++y) {
      const int at = static_cast<int>(y);
      if (at >= near) {
        put(p, x, y, 13, 9 - (at - near) / 10);
      } else if (at >= far) {
        put(p, x, y, 12, 8 - (at - far) / 12);
      } else {
        put(p, x, y, 3, 6 + at / 12 + static_cast<int>((x + y) & 1) * (at % 12 > 5 ? 1 : 0));
      }
    }
  }
  return p;
}
vfs::HoledPicture stone() {
  vfs::HoledPicture p = blank(32, 32, 0, 0);
  for (uint32_t y = 0; y < 32; ++y) {
    for (uint32_t x = 0; x < 32; ++x) {
      const bool joint = y % 16 == 15 || (x + (y / 16) * 16) % 32 == 31;
      put(p, x, y, 0, joint ? 3 : y % 16 == 0 ? 11 : 7 + static_cast<int>((x * 7 + y * 13) % 3));
    }
  }
  return p;
}
vfs::HoledPicture torch() {
  vfs::HoledPicture p = blank(6, 30, 3, 30);
  for (uint32_t y = 0; y < 30; ++y) {
    for (uint32_t x = 1; x < 5; ++x) put(p, x, y, 6, y < 4 ? 4 : 8 + static_cast<int>(x));
  }
  return p;
}
vfs::HoledPicture flame(uint32_t k) {
  vfs::HoledPicture p = blank(16, 24, 8, 24);
  for (uint32_t y = 0; y < 24; ++y) {
    const double up = (24 - y) / 24.0;
    const double middle = 8 + 2.5 * up * core::libm::sin(up * 5 + k * 1.5707963267948966);
    const double half = 5.5 * (1 - up) * (0.5 + up) * 1.8 + 0.6;
    for (uint32_t x = 0; x < 16; ++x) {
      const double off = std::abs(x + 0.5 - middle) / half;
      if (off < 1) put(p, x, y, off < 0.5 ? 7 : 14, 15 - static_cast<int>(off * 5 + up * 4));
    }
  }
  return p;
}
// A gate of bars `open` of kGates - 1 parts up.
vfs::HoledPicture gate(uint32_t open) {
  vfs::HoledPicture p = blank(48, 72, 24, 72);
  const uint32_t foot = 68 - open * 14;
  for (uint32_t y = 0; y < 72; ++y) {
    for (uint32_t x = 0; x < 48; ++x) {
      const bool post = x < 6 || x > 41 || y < 8;
      if (post) {
        put(p, x, y, 11, y % 8 == 0 || x == 5 || x == 42 ? 5 : 10);
      } else if (y < foot && (x % 7 < 2 || (foot - y) % 14 < 2)) {
        put(p, x, y, 10, x % 7 == 0 ? 11 : 7);
      }
    }
  }
  return p;
}

}  // namespace

Scene yard() {
  Scene s;
  s.pictures = {hills(), stone(), torch()};
  for (uint32_t k = 0; k < kFlames; ++k) s.pictures.push_back(flame(k));
  for (uint32_t k = 0; k < kGates; ++k) s.pictures.push_back(gate(k));
  for (vfs::HoledPicture& p : sf::walker()) s.pictures.push_back(std::move(p));
  const uint32_t a = kFigure + kSide, b = a + sf::kDrawnSides;
  s.runs = {{{{a, 5}, {b, 5}}, static_cast<int32_t>(kWalk)},
            {{{kFlame0, 3}, {kFlame0 + 1, 3}, {kFlame0 + 2, 3}, {kFlame0 + 3, 3}},
             static_cast<int32_t>(kFlame)},
            {{{kGate0, 20}, {kGate0 + 1, 6}, {kGate0 + 2, 6}, {kGate0 + 3, 6}},
             static_cast<int32_t>(kGateOpen)},
            {{{kGate0 + 4, 0}}, loop::kRunStops}};
  const std::vector<uint8_t> day = sf::palette();
  constexpr uint32_t kNight[3] = {35, 45, 80};  // percent of red, green and blue left
  s.palettes = day;
  for (size_t i = 0; i < day.size(); ++i) {
    const size_t ramp = i / 48;
    const bool burns = ramp == 7 || ramp == 14;  // the flames keep their colours
    s.palettes.push_back(static_cast<uint8_t>(burns ? day[i] : day[i] * kNight[i % 3] / 100));
  }
  return s;
}

std::vector<gr::SpriteDraw> draws(const Scene& scene, uint64_t ticks) {
  std::vector<gr::SpriteDraw> out;
  auto lay = [&](uint32_t picture, double x, double y, bool mirrored = false) {
    gr::SpriteDraw d;
    d.frame = picture;
    d.facing = gr::SpriteFacing::stage;
    d.position[0] = x;
    d.position[1] = y;
    d.scale = 1;
    d.smooth = false;
    d.mirrored = mirrored;
    out.push_back(d);
  };
  auto at = [&](uint32_t run, uint64_t t) { return loop::picture_at(scene.runs, run, t).picture; };
  lay(kHills, 0, 0);
  for (uint32_t x = 0; x < kWidth; x += 32) lay(kStone, x, kFloor);
  lay(at(kGate, ticks), 210, kFloor);
  // Two torches in step, one on a clock of its own.
  for (const auto& [x, late] : {std::pair<double, uint64_t>{150, 0}, {270, 0}, {60, 5}}) {
    lay(kTorch, x, kFloor);
    lay(at(kFlame, ticks + late), x, kFloor - 28);
  }
  lay(at(kWalk, ticks), static_cast<double>(20 + ticks % 280), kFloor + 4);
  lay(at(kWalk, ticks + 3), static_cast<double>(300 - ticks % 280), kFloor + 10, true);
  return out;
}

std::vector<uint8_t> painted(const Scene& scene, const std::vector<gr::SpriteDraw>& draws) {
  std::vector<uint8_t> out(size_t{kWidth} * kHeight, 0);
  for (const gr::SpriteDraw& d : draws) {
    const vfs::HoledPicture& p = scene.pictures[d.frame];
    const int w = p.picture.width, h = p.picture.height;
    const int ox = static_cast<int>(p.origin[0]), oy = static_cast<int>(p.origin[1]);
    const int left = static_cast<int>(d.position[0]) - (d.mirrored ? w - ox : ox);
    const int top = static_cast<int>(d.position[1]) - oy;
    for (int y = std::max(0, -top); y < h && top + y < static_cast<int>(kHeight); ++y) {
      for (int x = std::max(0, -left); x < w && left + x < static_cast<int>(kWidth); ++x) {
        const auto i = static_cast<size_t>(y) * static_cast<size_t>(w) +
                       static_cast<size_t>(d.mirrored ? w - 1 - x : x);
        if (!p.there.empty() && p.there[i] == 0) continue;
        out[static_cast<size_t>(top + y) * kWidth + static_cast<size_t>(left + x)] =
            p.picture.indices[i];
      }
    }
  }
  return out;
}

std::vector<uint8_t> shown(const Scene& scene, const std::vector<uint8_t>& numbers,
                           uint32_t palette) {
  std::vector<uint8_t> out;
  out.reserve(numbers.size() * 4);
  for (uint8_t n : numbers) {
    const uint8_t* c = &scene.palettes[(size_t{palette} * 256 + n) * 3];
    out.insert(out.end(), {c[0], c[1], c[2], 255});
  }
  return out;
}

}  // namespace ge::lab::low_stage_scene
