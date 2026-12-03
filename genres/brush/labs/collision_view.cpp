// The collision view (collision_view.hpp): every pixel one question to the brush trace. The eye's
// lines are a pinhole's, their directions worked out in double with the engine's own sine and
// cosine and rounded to float, so the picture is the same on every machine the trace is.
//
// ge:summary Lab tool: the collision view's fixture world and its three panels drawn from traces
// ge:keywords lab bsp brush collision trace view slice stand fall fixture pinhole
// ge:skill brush labs
// ge:test tests/brush_trace_q3_test.cpp
#include "collision_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>

#include "core/libm/libm.hpp"

namespace ge::brush::labs {

namespace {

using lab::Picture;
using lab::Rgba;

// The box a player stands in, and what stops it and a line in each family's contents.
const float kBoxLo[3] = {-15, -15, -24}, kBoxHi[3] = {15, 15, 32}, kPoint[3] = {0, 0, 0};
constexpr double kPi = 3.14159265358979323846;

int32_t box_mask(const Map& m) { return m.family == Family::v46 ? 0x2010001 : 0x2010003; }
int32_t line_mask(const Map& m) { return m.family == Family::v46 ? 0x1 : 0x3; }

void mix(uint64_t* h, const void* p, size_t n) {
  const auto* b = static_cast<const uint8_t*>(p);
  for (size_t i = 0; i < n; ++i) *h = (*h ^ b[i]) * 0x100000001b3ull;
}

WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1, const char* texture) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return box_brush(lo, hi, 1, texture);
}

Rgba scaled(const uint8_t c[3], double l) {
  const auto ch = [&](int k) { return uint8_t(std::clamp(c[k] * l, 0.0, 255.0)); };
  return {ch(0), ch(1), ch(2)};
}

// A surface's base colour, by its texture's index: a few building materials.
const uint8_t* material(int32_t texture) {
  static const uint8_t k[6][3] = {{196, 188, 172}, {172, 160, 150}, {150, 170, 186},
                                  {186, 172, 140}, {164, 182, 160}, {190, 164, 164}};
  return k[texture < 0 ? 0 : texture % 6];
}

// A height between the map's lowest and highest floor as a colour: deep teal up to pale sand.
Rgba height_colour(double t) {
  static const double stops[5][3] = {
      {24, 52, 72}, {34, 110, 120}, {96, 164, 130}, {196, 196, 128}, {246, 236, 200}};
  t = std::clamp(t, 0.0, 1.0) * 4;
  const int i = std::min(int(t), 3);
  const double f = t - i;
  const auto ch = [&](int k) { return uint8_t(stops[i][k] + (stops[i + 1][k] - stops[i][k]) * f); };
  return {ch(0), ch(1), ch(2)};
}

}  // namespace

BrushWorld collision_fixture() {
  BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  // The hall: 1024 × 512, its walls 288 high, a flat ceiling over the vault.
  m.push_back(box(0, 0, -16, 1024, 512, 0, "hall/floor"));
  m.push_back(box(0, 0, 272, 1024, 512, 288, "hall/roof"));
  m.push_back(box(-16, -16, -16, 0, 528, 288, "hall/wall"));
  m.push_back(box(1024, -16, -16, 1040, 528, 288, "hall/wall"));
  m.push_back(box(0, -16, -16, 1024, 0, 288, "hall/wall"));
  m.push_back(box(0, 512, -16, 1024, 528, 288, "hall/wall"));
  m.push_back(box(288, 96, 0, 336, 144, 288, "hall/pillar"));
  // Five steps of 16 up to a landing against the far wall.
  for (int k = 0; k < 5; ++k)
    m.push_back(box(704 + 32 * float(k), 32, 0, 1024, 224, 16 * float(k + 1), "hall/step"));
  // A ramp beside them, rising 96 over 320 toward the far wall.
  WorldBrush ramp = box(704, 288, 0, 1024, 480, 96, "hall/ramp");
  const float up[3] = {-0.3f, 0, 1};
  add_side(&ramp, up, -0.3f * 704 / std::sqrt(0.09f + 1), "hall/ramp");
  m.push_back(ramp);

  w.patches.resize(1);
  // The vault: one sheet from wall to wall, springing at 160 and cresting at 256, facing down.
  WorldPatch vault;
  for (int j = 0; j < 3; ++j) {
    const float x = 512 * float(j);
    vault.points.insert(vault.points.end(), {x, 0, 160, x, 256, 352, x, 512, 160});
  }
  vault.texture = "hall/vault";
  w.patches[0].push_back(vault);
  // A hump across the floor, 40 high at its crest, facing up.
  WorldPatch hump;
  for (int j = 0; j < 3; ++j) {
    const float y = 256 * float(j);
    hump.points.insert(hump.points.end(), {480, y, 0, 560, y, 80, 640, y, 0});
  }
  hump.texture = "hall/hump";
  w.patches[0].push_back(hump);
  // A round column from the floor up through the vault: eight pieces closed on themselves.
  const float ring[9][2] = {{40, 0},    {40, 40}, {0, 40},   {-40, 40}, {-40, 0},
                            {-40, -40}, {0, -40}, {40, -40}, {40, 0}};
  WorldPatch column;
  column.width = 9;
  for (int j = 0; j < 3; ++j) {
    for (const auto& r : ring)
      column.points.insert(column.points.end(), {320 + r[0], 384 + r[1], 136 * float(j)});
  }
  column.texture = "hall/column";
  w.patches[0].push_back(column);

  Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "96 256 24"}, {"angle", "0"}};
  w.entities.push_back(start);
  return w;
}

TexturedEye collision_fixture_eye() {
  TexturedEye e;
  e.at[0] = 96, e.at[1] = 256, e.at[2] = 46;  // 22 over the start, which stands on the floor
  return e;
}

void draw_collision(Picture& p, int x0, int y0, int w, int h, const Map& map, TraceRules rules,
                    const TexturedEye& eye, CollisionCounts* counts, std::vector<float>* falls) {
  BrushTracer tracer(map, rules);
  CollisionCounts c;
  const float at[3] = {float(eye.at[0]), float(eye.at[1]), float(eye.at[2])};

  // What a line hits: a pinhole at the eye, `fov_deg` across the panel.
  {
    const double yaw = eye.yaw_deg * kPi / 180, pitch = eye.pitch_deg * kPi / 180;
    const double cy = core::libm::cos(yaw), sy = core::libm::sin(yaw);
    const double cp = core::libm::cos(pitch), sp = core::libm::sin(pitch);
    const double fwd[3] = {cy * cp, sy * cp, sp}, right[3] = {sy, -cy, 0};
    const double upv[3] = {-cy * sp, -sy * sp, cp};
    const double half = core::libm::tan(eye.fov_deg * kPi / 360);
    const double reach = 16384;
    for (int py = 0; py < h; ++py) {
      for (int px = 0; px < w; ++px) {
        const double u = ((px + 0.5) / w * 2 - 1) * half;
        const double v = (1 - (py + 0.5) / h * 2) * half * h / w;
        double d[3];
        for (int k = 0; k < 3; ++k) d[k] = fwd[k] + right[k] * u + upv[k] * v;
        const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        float end[3];
        for (int k = 0; k < 3; ++k) end[k] = float(eye.at[k] + d[k] / len * reach);
        const Trace t = tracer.trace(at, end, kPoint, kPoint, line_mask(map));
        ++c.lines;
        mix(&c.hash, &t.fraction, 4);
        mix(&c.hash, t.plane.n, 12);
        Rgba colour{38, 48, 74};  // nothing in reach: the open sky
        if (t.start_solid) {
          colour = {120, 40, 40};
        } else if (t.fraction < 1) {
          ++c.lines_hit;
          // Lit from over the eye's shoulder by the plane's own facing, dimmed by the distance.
          const float* n = t.plane.n;
          const double facing = -(n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) / len;
          const double l = (0.34 + 0.46 * std::max(0.0, facing) + 0.2 * (0.5 + 0.5 * n[2])) /
                           (1 + double(t.fraction) * reach / 2600);
          colour = scaled(material(t.texture), l * 1.25);
        }
        lab::set_pixel(p, x0 + px, y0 + py, colour);
      }
    }
  }

  // The slice from above at the start's height, and the fall from each of its cells.
  const Model& world = map.models[0];
  const double span = std::max(double(world.maxs[0]) - world.mins[0],
                               (double(world.maxs[1]) - world.mins[1]) * w / h) *
                      1.06;
  const double s = w / span;
  const double mx = (double(world.maxs[0]) + world.mins[0]) / 2;
  const double my = (double(world.maxs[1]) + world.mins[1]) / 2;
  const float z = at[2] - 22 + 9;  // where a game puts a player down: 9 over the start
  const double z_lo = world.mins[2];
  std::vector<float> lands(size_t(w) * size_t(h), kNoCell);
  for (int py = 0; py < h; ++py) {
    for (int px = 0; px < w; ++px) {
      const float o[3] = {float(mx + (px + 0.5 - w / 2.0) / s),
                          float(my - (py + 0.5 - h / 2.0) / s), z};
      const Trace stand = tracer.trace(o, o, kBoxLo, kBoxHi, box_mask(map));
      ++c.cells;
      const uint8_t in = stand.start_solid ? 1 : 0;
      mix(&c.hash, &in, 1);
      const bool open = !stand.start_solid;
      c.standing += open ? 1 : 0;
      // The drop starts at the first height the box is free at: the start's, or a step of 48 up
      // (four at most), so a stair or a hump the slice cuts through still shows its top.
      float from[3] = {o[0], o[1], z};
      bool free = !stand.start_solid;
      for (int up = 1; !free && up <= 4; ++up) {
        from[2] = z + 48 * float(up);
        free = !tracer.trace(from, from, kBoxLo, kBoxHi, box_mask(map)).start_solid;
      }
      if (free) {
        const float below[3] = {o[0], o[1], float(z_lo) - 64};
        const Trace t = tracer.trace(from, below, kBoxLo, kBoxHi, box_mask(map));
        mix(&c.hash, &t.end[2], 4);
        float land = kNoFloor;
        if (t.fraction < 1) {
          ++c.landed;
          land = t.end[2] + kBoxLo[2];  // the height of its feet
        }
        lands[size_t(py) * size_t(w) + size_t(px)] = land;
      }
      // Paper where it stands with a floor under it, pale violet where it stands over nothing.
      const float under = lands[size_t(py) * size_t(w) + size_t(px)];
      lab::set_pixel(p, x0 + w + px, y0 + py,
                     !open               ? Rgba{52, 54, 60}
                     : under == kNoFloor ? Rgba{214, 200, 222}
                                         : Rgba{236, 232, 220});
    }
  }
  // The landings as a height map, from the lowest landing to the highest.
  float low = kNoFloor, high = kNoCell;
  for (const float land : lands) {
    if (land == kNoCell || land == kNoFloor) continue;
    low = std::min(low, land), high = std::max(high, land);
  }
  for (int py = 0; py < h; ++py) {
    for (int px = 0; px < w; ++px) {
      const float land = lands[size_t(py) * size_t(w) + size_t(px)];
      Rgba fall{52, 54, 60};
      if (land == kNoFloor) {
        fall = {96, 40, 96};  // nothing under it: it falls out of the map
      } else if (land != kNoCell) {
        fall = height_colour(high > low ? (double(land) - low) / (double(high) - low) : 0);
      }
      lab::set_pixel(p, x0 + 2 * w + px, y0 + py, fall);
    }
  }
  if (falls) *falls = std::move(lands);
  // The eye on both: a disc and the way it looks.
  const double yaw = eye.yaw_deg * kPi / 180;
  for (int k = 1; k <= 2; ++k) {
    const double ex = x0 + k * w + w / 2.0 + (eye.at[0] - mx) * s;
    const double ey = y0 + h / 2.0 - (eye.at[1] - my) * s;
    lab::draw_line(p, ex, ey, ex + core::libm::cos(yaw) * 14, ey - core::libm::sin(yaw) * 14,
                   Rgba{232, 120, 40}, 2);
    lab::fill_disc(p, ex, ey, 3.5, Rgba{232, 120, 40});
  }
  if (counts) *counts = c;
}

}  // namespace ge::brush::labs
