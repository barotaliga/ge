// A picture that does not repeat, is seen through in places or shines, grown by engine/blueprint:
// its sides, its clear parts and its glow.
//
// ge:summary Pictures grown whole: sides that end, clear parts without a fringe, glow, any size
// ge:keywords test blueprint picture skin sky font alpha cutout fringe glow mask pad
// ge:skill testing textures
#include "blueprint/picture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

#include "check.hpp"

namespace bp = ge::blueprint;

namespace {
struct Texel {
  uint8_t r, g, b, a;
};
std::vector<uint8_t> painted(int w, int h, auto texel) {
  std::vector<uint8_t> out;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const Texel t = texel(x, y);
      out.insert(out.end(), {t.r, t.g, t.b, t.a});
    }
  return out;
}
bp::PictureOptions alone(int scale) {
  bp::PictureOptions o;
  o.grow.scale = scale;
  o.tiles_x = o.tiles_y = false;
  return o;
}
}  // namespace

TEST(a_wall_is_grown_as_grow_does_it) {
  const std::vector<uint8_t> wall = painted(32, 32, [](int x, int y) {
    const auto v = static_cast<uint8_t>(90 + ((x * 7 + y * 13) % 11) * 4 - (y % 16 == 0 ? 60 : 0));
    return Texel{v, v, static_cast<uint8_t>(v / 2), 255};
  });
  bp::PictureOptions o;
  o.grow.scale = 2;
  const bp::MapSet a = bp::grow_picture(wall, 32, 32, o),
                   b = bp::pack(bp::grow(bp::planes_of(wall, 32, 32), o.grow));
  CHECK(a.colour == b.colour);
  CHECK(a.normal == b.normal);
  CHECK(a.orm == b.orm);
  CHECK(a.height == b.height);
  CHECK(a.glow.empty());
}

// Dark on the left, light on the right: where it repeats the two meet at the side, where it ends
// they do not.
TEST(what_ends_takes_nothing_from_the_far_side) {
  const std::vector<uint8_t> halves = painted(40, 24, [](int x, int) {
    const uint8_t v = x < 20 ? 20 : 220;
    return Texel{v, v, v, 255};
  });
  const bp::MapSet m = bp::grow_picture(halves, 40, 24, alone(4));
  CHECK(m.w == 160);
  CHECK(m.h == 96);
  int left = 0, right = 255;
  for (int y = 0; y < m.h; ++y) {
    const size_t row = 4 * static_cast<size_t>(y) * static_cast<size_t>(m.w);
    left = std::max<int>(left, m.colour[row]);
    right = std::min<int>(right, m.colour[row + 4 * static_cast<size_t>(m.w - 1)]);
  }
  CHECK(left < 40);
  CHECK(right > 200);
}

// A grey disc on a clear ground of a loud colour: the disc keeps its size, its outline is hard, and
// none of the loud colour is where anything is seen.
TEST(clear_parts_leave_no_fringe) {
  const int n = 48;
  const auto inside = [&](int x, int y) {
    const int dx = 2 * x + 1 - n, dy = 2 * y + 1 - n;
    return dx * dx + dy * dy < 32 * 32;
  };
  size_t whole = 0;
  const std::vector<uint8_t> disc = painted(n, n, [&](int x, int y) {
    whole += inside(x, y) ? 1 : 0;
    return inside(x, y) ? Texel{128, 128, 128, 255} : Texel{255, 0, 255, 0};
  });
  bp::PictureOptions o = alone(4);
  o.cut = true;
  const bp::MapSet m = bp::grow_picture(disc, n, n, o);
  double area = 0;
  int fringe = 0, soft = 0;
  for (size_t i = 0; i < m.colour.size(); i += 4) {
    const uint8_t* q = &m.colour[i];
    area += q[3] / 255.0;
    soft += q[3] > 20 && q[3] < 235 ? 1 : 0;
    if (q[3] > 0 && std::abs(q[0] - q[1]) > 24) ++fringe;
  }
  CHECK(fringe == 0);
  CHECK(std::fabs(area / 16.0 - static_cast<double>(whole)) < 0.06 * static_cast<double>(whole));
  CHECK(soft < 4 * 4 * 110);  // its outline is about 100 texels round: a texel wide at most
  CHECK(static_cast<int>(m.colour[3]) == 0);
}

TEST(only_what_shines_is_in_the_glow_map) {
  const std::vector<uint8_t> lamp = painted(32, 32, [](int x, int) {
    return x < 16 ? Texel{250, 220, 120, 255} : Texel{60, 50, 40, 255};
  });
  std::vector<uint8_t> shines(lamp.size() / 4);
  for (size_t i = 0; i < shines.size(); ++i) shines[i] = i % 32 < 16 ? 255 : 0;
  const bp::MapSet m = bp::grow_picture(lamp, 32, 32, alone(4), shines);
  CHECK(m.glow.size() == m.colour.size());
  const auto wide = static_cast<size_t>(m.w);
  const size_t row = 256 * wide, lit = row + 96, dark = row + 400;
  for (size_t c = 0; c < 3; ++c) {
    CHECK(static_cast<int>(m.glow[lit + c]) == static_cast<int>(m.colour[lit + c]));
    CHECK(static_cast<int>(m.glow[dark + c]) == 0);
  }
}

TEST(any_size_grows_and_a_clear_one_stays_clear) {
  for (const auto& [w, h, k] : {std::array{1, 1, 4}, std::array{5, 3, 2}, std::array{99, 32, 1}}) {
    bp::PictureOptions o = alone(k);
    o.cut = true, o.grow.drawn = true;
    const bp::MapSet m =
        bp::grow_picture(painted(w, h, [](int, int) { return Texel{9, 9, 9, 0}; }), w, h, o);
    CHECK(m.w == w * k);
    CHECK(m.h == h * k);
    CHECK(m.colour.size() == static_cast<size_t>(4 * m.w * m.h));
    bool clear = true;
    for (size_t i = 3; i < m.colour.size(); i += 4) clear = clear && m.colour[i] == 0;
    CHECK(clear);
  }
}

// Lettering has no grain: a flat field between its strokes is as flat grown.
TEST(what_is_drawn_gets_no_marks) {
  const std::vector<uint8_t> sign = painted(64, 32, [](int x, int y) {
    const auto v = static_cast<uint8_t>(x % 16 < 4 ? 210 : 70 + 6 * ((x + y) % 2));
    return Texel{v, v, v, 255};
  });
  const auto rough = [&](bool drawn) {
    bp::PictureOptions o = alone(4);
    o.grow.drawn = drawn;
    o.grow.kind = bp::Kind::stone;
    const bp::MapSet m = bp::grow_picture(sign, 64, 32, o);
    double sum = 0;
    for (int y = 40; y < 88; ++y)
      for (int x = 96; x < 116; ++x) {
        const uint8_t* q = &m.colour[4 * static_cast<size_t>(y * m.w + x)];
        sum += std::abs(q[0] - q[4]);
      }
    return sum / (48 * 20);
  };
  const double plain = rough(true), marked = rough(false);
  CHECK(plain < 1.0);
  CHECK(plain < 0.7 * marked);
}
