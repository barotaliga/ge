// The lab's fixture palette and painted textures (fixtures.hpp).
//
// ge:summary Paints the classicenhance lab's fixture palette and textures
// ge:keywords fixture palette paint brick panel planks stripes rock water noise
// ge:skill classicenhance labs
#include "shooters_edge/classicenhance/labs/fixtures.hpp"

#include <algorithm>
#include <cmath>

#include "brush/write.hpp"
#include "shooters_edge/classicenhance/sound.hpp"
#include "core/libm/libm.hpp"
#include "core/noise.hpp"
#include "morph/read.hpp"
#include "morph/write.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"

namespace ge::classicenhance::labs {

namespace {

// A box from lo to hi (file units, the eye frame: +x forward, +y left, +z up) on texel `tx`
// of an 8 x 8 skin, its faces wound counter-clockwise seen from outside.
void box(morph::Model& m, morph::Frame& f, const float lo[3], const float hi[3], int tx, int ty) {
  const float c[3] = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
  for (int axis = 0; axis < 3; axis++) {
    for (int side = 0; side < 2; side++) {
      const int u = (axis + 1) % 3, v = (axis + 2) % 3;
      float q[4][3];
      for (int k = 0; k < 4; k++) {
        q[k][axis] = side ? hi[axis] : lo[axis];
        q[k][u] = (k == 1 || k == 2) ? hi[u] : lo[u];
        q[k][v] = (k >= 2) ? hi[v] : lo[v];
      }
      const auto base = uint32_t(m.st.size() / 2);
      for (auto& p : q) {
        f.positions.insert(f.positions.end(), {p[0], p[1], p[2]});
        m.st.insert(m.st.end(), {(float(tx) + 0.5f) / 8, (float(ty) + 0.5f) / 8});
        m.source_vertex.push_back(int(m.source_vertex.size()));
      }
      float e1[3], e2[3], n[3];
      for (int k = 0; k < 3; k++) e1[k] = q[1][k] - q[0][k], e2[k] = q[2][k] - q[0][k];
      n[0] = e1[1] * e2[2] - e1[2] * e2[1];
      n[1] = e1[2] * e2[0] - e1[0] * e2[2];
      n[2] = e1[0] * e2[1] - e1[1] * e2[0];
      const float out = n[0] * (q[0][0] - c[0]) + n[1] * (q[0][1] - c[1]) + n[2] * (q[0][2] - c[2]);
      if (out > 0) {
        m.indices.insert(m.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
      } else {
        m.indices.insert(m.indices.end(), {base, base + 2, base + 1, base, base + 3, base + 2});
      }
    }
  }
}

// Smooth tiling noise on a 64-texel loop: value noise over a lattice that wraps every `cells`.
double tile_noise(int x, int y, int cells, double seed) {
  const double fx = x * cells / 64.0, fy = y * cells / 64.0;
  const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
  const double tx = core::smooth(fx - ix), ty = core::smooth(fy - iy);
  auto h = [&](int a, int b) {
    return core::hash2(((a % cells) + cells) % cells, ((b % cells) + cells) % cells, seed);
  };
  const double top = h(ix, iy) + (h(ix + 1, iy) - h(ix, iy)) * tx;
  const double bottom = h(ix, iy + 1) + (h(ix + 1, iy + 1) - h(ix, iy + 1)) * tx;
  return top + (bottom - top) * ty;
}

double grit(int x, int y, double seed) { return core::hash2(x & 63, y & 63, seed); }

struct Painter {
  const classic::Palette& pal;
  FixtureTexture t;
  void put(int x, int y, double r, double g, double b) {
    t.indexed[size_t(y) * 64 + size_t(x)] =
        nearest_index(pal, int(std::clamp(r, 0.0, 255.0)), int(std::clamp(g, 0.0, 255.0)),
                      int(std::clamp(b, 0.0, 255.0)));
  }
};

}  // namespace

classic::Palette fixture_palette() {
  // Each ramp's brightest colour; the ramp runs from near black up to it.
  static const int kRamps[16][3] = {
      {255, 255, 255}, {190, 150, 110}, {150, 160, 200}, {120, 170, 90},
      {210, 90, 70},   {230, 190, 90},  {170, 120, 70},  {140, 140, 120},
      {200, 110, 150}, {110, 190, 200}, {220, 150, 60},  {160, 100, 90},
      {100, 110, 130}, {200, 200, 160}, {255, 230, 120}, {255, 90, 60}};
  classic::Palette p;
  for (int r = 0; r < 16; r++) {
    for (int s = 0; s < 16; s++) {
      const double k = r >= 14 ? 0.55 + 0.45 * s / 15.0 : (s + 1) / 16.0;
      for (int c = 0; c < 3; c++) {
        p.rgb[size_t(r * 16 + s) * 3 + size_t(c)] =
            uint8_t(std::clamp(kRamps[r][c] * k, 0.0, 255.0));
      }
    }
  }
  return p;
}

uint8_t nearest_index(const classic::Palette& palette, int r, int g, int b) {
  int best = 0;
  int best_d = 1 << 30;
  for (int i = 0; i < classic::kFullbrightFirst; i++) {
    const int dr = palette.rgb[size_t(i) * 3] - r, dg = palette.rgb[size_t(i) * 3 + 1] - g,
              db = palette.rgb[size_t(i) * 3 + 2] - b;
    const int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
    if (d < best_d) {
      best_d = d;
      best = i;
    }
  }
  return uint8_t(best);
}

std::vector<FixtureTexture> fixture_textures(const classic::Palette& pal) {
  std::vector<FixtureTexture> out;
  auto begin = [&](const char* name) {
    return Painter{pal, {name, 64, 64, std::vector<uint8_t>(size_t{64} * 64)}};
  };

  {  // Brick: courses of 16 × 8, staggered, each brick its own shade, dark mortar between.
    Painter p = begin("brick_fixture");
    for (int y = 0; y < 64; y++) {
      for (int x = 0; x < 64; x++) {
        const int course = y / 8;
        const int bx = (x + (course % 2) * 8) & 63;
        const bool mortar = y % 8 == 7 || bx % 16 == 15;
        const int block = bx / 16;
        const double shade = 0.75 + 0.25 * core::hash2(block, course, 3);
        const double n = 0.8 + 0.4 * grit(x, y, 4) * tile_noise(x, y, 8, 5);
        if (mortar) {
          p.put(x, y, 70 * n, 66 * n, 60 * n);
        } else {
          p.put(x, y, 170 * shade * n, 80 * shade * n, 60 * shade * n);
        }
      }
    }
    out.push_back(p.t);
  }
  {  // A metal panel: bevelled edges, a rivet in each corner, a glowing strip in the middle.
    Painter p = begin("metal_panel_fixture");
    for (int y = 0; y < 64; y++) {
      for (int x = 0; x < 64; x++) {
        const double n = 0.85 + 0.25 * grit(x, y, 7) * tile_noise(x, y, 4, 8);
        double r = 105 * n, g = 112 * n, b = 130 * n;
        const int ex = std::min(x, 63 - x), ey = std::min(y, 63 - y);
        if (std::min(ex, ey) < 3) {
          const double lit = (x < 3 || y < 3) ? 1.35 : 0.55;
          r *= lit;
          g *= lit;
          b *= lit;
        }
        for (const int cx : {8, 55}) {
          for (const int cy : {8, 55}) {
            const int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= 6) {
              const double lit = dx + dy < 0 ? 1.5 : 0.6;
              r = 140 * lit;
              g = 140 * lit;
              b = 150 * lit;
            }
          }
        }
        p.put(x, y, r, g, b);
        if (x >= 20 && x < 44 && y >= 28 && y < 36) {
          // The strip: the fullbright yellow ramp, brightest in the middle.
          const int s = 15 - std::min(15, std::abs(y - 31) * 3 + int(4 * grit(x, y, 9)));
          p.t.indexed[size_t(y) * 64 + size_t(x)] = uint8_t(224 + s);
        }
      }
    }
    out.push_back(p.t);
  }
  {  // Wood planks: four boards 16 wide, a grain that wanders down each, dark gaps between.
    Painter p = begin("wood_planks_fixture");
    for (int y = 0; y < 64; y++) {
      for (int x = 0; x < 64; x++) {
        const int board = x / 16;
        const double wob = 2.0 * core::libm::sin((y + board * 17) * 6.283185307179586 / 32.0);
        const double grain = 0.5 + 0.5 * core::libm::sin((x + wob) * 2.4 + board);
        const double n = 0.85 + 0.2 * grit(x, y, 11);
        const double k = (0.7 + 0.3 * grain) * n * (0.85 + 0.15 * core::hash2(board, 0, 12));
        if (x % 16 == 0) {
          p.put(x, y, 50, 34, 22);
        } else {
          p.put(x, y, 165 * k, 112 * k, 66 * k);
        }
      }
    }
    out.push_back(p.t);
  }
  {  // Hazard stripes: ochre and black at 45°, grimed.
    Painter p = begin("hazard_fixture");
    for (int y = 0; y < 64; y++) {
      for (int x = 0; x < 64; x++) {
        const bool ochre = ((x + y) / 8) % 2 == 0;
        const double n = 0.75 + 0.35 * grit(x, y, 13) * tile_noise(x, y, 8, 14);
        if (ochre) {
          p.put(x, y, 220 * n, 175 * n, 70 * n);
        } else {
          p.put(x, y, 40 * n, 38 * n, 34 * n);
        }
      }
    }
    out.push_back(p.t);
  }
  {  // Rock: three octaves of tiling noise, grey-brown, with dark cracks.
    Painter p = begin("rock_fixture");
    for (int y = 0; y < 64; y++) {
      for (int x = 0; x < 64; x++) {
        const double v = 0.5 * tile_noise(x, y, 4, 15) + 0.3 * tile_noise(x, y, 8, 16) +
                         0.2 * tile_noise(x, y, 16, 17);
        const double crack = std::fabs(tile_noise(x, y, 4, 18) - 0.5) < 0.03 ? 0.45 : 1.0;
        const double k = (0.45 + 0.75 * v) * crack;
        p.put(x, y, 150 * k, 138 * k, 120 * k);
      }
    }
    out.push_back(p.t);
  }
  {  // Water: two blues in a slow swirl.
    Painter p = begin("*water_fixture");
    for (int y = 0; y < 64; y++) {
      for (int x = 0; x < 64; x++) {
        const double v = 0.6 * tile_noise(x, y, 4, 19) + 0.4 * tile_noise(x, y, 8, 20);
        p.put(x, y, 40 + 50 * v, 80 + 70 * v, 120 + 90 * v);
      }
    }
    out.push_back(p.t);
  }
  return out;
}

// The lab's held weapon: a receiver, a barrel and a glowing sight, authored at the eye as the
// classic files author theirs; a rest frame and a recoiled one. Written as a classic model file
// and read back, so the lab goes through the reader the pack's weapons go through.
morph::Model fixture_weapon(const classic::Palette& palette) {
  morph::Model m;
  morph::Skin skin{8, 8, std::vector<uint8_t>(64), 0, 0};
  const uint8_t metal = nearest_index(palette, 92, 96, 108);
  const uint8_t wood = nearest_index(palette, 120, 76, 40);
  for (size_t i = 0; i < 64; i++) skin.indices[i] = i < 32 ? metal : wood;
  skin.indices[63] = 254;  // fullbright: the sight's lamp
  m.skins.push_back(skin);
  const float shift[2] = {0, -3};
  for (int k = 0; k < 2; k++) {
    morph::Frame f;
    f.name = k == 0 ? "rest" : "fire";
    const float s = shift[k];
    const float barrel_lo[3] = {12 + s, -9, -9}, barrel_hi[3] = {34 + s, -6, -6};
    const float body_lo[3] = {2 + s, -11, -14}, body_hi[3] = {16 + s, -4, -7};
    const float grip_lo[3] = {4 + s, -10, -22}, grip_hi[3] = {9 + s, -5, -13};
    const float sight_lo[3] = {30 + s, -8, -6}, sight_hi[3] = {32 + s, -7, -4.5f};
    m.st.clear();
    m.indices.clear();
    m.source_vertex.clear();
    box(m, f, barrel_lo, barrel_hi, 2, 1);
    box(m, f, body_lo, body_hi, 3, 2);
    box(m, f, grip_lo, grip_hi, 3, 6);
    box(m, f, sight_lo, sight_hi, 7, 7);
    for (int a = 0; a < 3; a++) f.min[size_t(a)] = 1e9f, f.max[size_t(a)] = -1e9f;
    for (size_t i = 0; i + 2 < f.positions.size(); i += 3) {
      for (size_t a = 0; a < 3; a++) {
        f.min[a] = std::min(f.min[a], f.positions[i + a]);
        f.max[a] = std::max(f.max[a], f.positions[i + a]);
      }
    }
    m.frames.push_back(std::move(f));
  }
  m.radius = 40;
  morph::Model back;
  std::string error;
  if (!morph::read_model(morph::write_model(m), "fixture.mdl", &back, &error)) return m;
  return back;
}

std::vector<uint8_t> fixture_pack(const classic::Palette& palette) {
  const std::vector<uint8_t> pal(palette.rgb.begin(), palette.rgb.end());
  std::vector<uint8_t> map, wad, out;
  std::string error;
  brush::write_bsp(brush::sample_fixture(), brush::Family::v29, &map, &error);
  // A tone at the classic 11 025 Hz, looping from its 1000th sample.
  Pcm tone;
  tone.rate = 11025;
  tone.loop_start = 1000;
  for (int i = 0; i < 4000; i++) tone.samples.push_back(float((i % 50) - 25) / 50.0f);
  vfs::IndexedPicture bar;
  bar.width = 4, bar.height = 2, bar.indices = {1, 2, 255, 4, 5, 6, 7, 8};
  vfs::write_wad({{"SBAR", vfs::kPictureLump, vfs::write_picture(bar)}}, &wad, &error);
  vfs::write_pak({{"gfx/palette.lmp", pal},
                  {"gfx.wad", wad},
                  {"maps/b_hall.bsp", map},
                  {"maps/a_copy.bsp", map},
                  {"sound/ambience/hum1.wav", write_wav(tone)},
                  {"progs/thing.mdl", morph::write_model(morph::sample_model())},
                  {"progs/s_light.spr", morph::write_sprite(morph::sample_sprite())}},
                 &out, &error);
  return out;
}

}  // namespace ge::classicenhance::labs
