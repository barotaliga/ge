// engine/blueprint: a painted texture grown is a pure function of its texels. Drawn here from a
// seed (never a game's picture): a dithered brick wall whose joints must come back sunk, a steel
// plate whose rivets must stand out, a dithered grey that must come
// back plain. What tiles goes on tiling, shrinking the colour gives the source back, and every
// map holds its digest against tests/golden/blueprint_grow.txt (row: picture, then the colour,
// normal, ORM and height digests). A deliberate change rewrites the table:
// `GE_GOLDEN_WRITE=1 build/<preset>/tests/tests_blueprint --file=blueprint_grow_test`, and the PR
// says why.
//
// ge:summary Tests the texture grower: rivets, joints, dither, tiling, the proof, a digest golden
// ge:keywords test blueprint grow upscale rivets dither tiling seam digest golden kinds
// ge:skill testing textures
#include "blueprint/draw.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "blueprint/maps.hpp"
#include "core/prng.hpp"
#include "golden.hpp"

namespace bp = ge::blueprint;

namespace {

constexpr const char* kGolden = "tests/golden/blueprint_grow.txt";
constexpr int kSide = 32;

bool env_set(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  const bool set = _dupenv_s(&v, &n, name) == 0 && v != nullptr;
  std::free(v);
  return set;
#else
  return std::getenv(name) != nullptr;
#endif
}

// Shades a palette apart, dithered in ordered pairs, as the old pictures are.
float dithered(float l, int x, int y) {
  constexpr float kStep = 0.05f, kAt[4] = {-0.375f, 0.125f, 0.375f, -0.125f};
  return kStep * std::floor(l / kStep + 0.5f + kAt[(x & 1) + 2 * (y & 1)]);
}

template <class Lightness>
bp::LabPlanes painted(uint32_t seed, float a, float b, float grain, const Lightness& at) {
  ge::core::Rng rng = ge::core::make_rng(seed);
  bp::LabPlanes p(kSide, kSide);
  for (int y = 0; y < kSide; ++y)
    for (int x = 0; x < kSide; ++x) {
      const float speckle = grain * (2 * static_cast<float>(ge::core::next(rng)) - 1);
      p.set(p.l.index(x, y), {dithered(at(x, y) + speckle, x, y), a, b});
    }
  return p;
}

// Two courses of two bricks: joints dark, each brick lit along its top and shaded below.
bool in_joint(int x, int y) { return y % 16 < 2 || (x + (y / 16) * 8) % 16 < 2; }
bp::LabPlanes bricks() {
  return painted(7, 0.06f, 0.05f, 0.03f, [](int x, int y) {
    return in_joint(x, y) ? 0.22f : y % 16 == 2 ? 0.58f : y % 16 == 15 ? 0.40f : 0.50f;
  });
}

// Rivets as a painter draws them small: a bright cap, a dark rim under it, a short shadow.
constexpr int kRivets[4][2] = {{6, 5}, {24, 5}, {6, 21}, {24, 21}};
bp::LabPlanes plate() {
  return painted(9, 0.0f, 0.0f, 0.012f, [](int x, int y) {
    for (const auto& r : kRivets) {
      const int i = std::abs(x - r[0]), j = y - r[1];
      if (i <= 1 && j >= -1 && j <= 0) return 0.62f;                           // the cap
      if (i <= 1 && j == 1) return 0.30f;                                      // the rim
      if ((i == 2 && j >= -1 && j <= 1) || (i <= 1 && j == -2)) return 0.40f;  // the sides
      if (i <= 1 && j >= 2 && j <= 4) return 0.30f + 0.03f * static_cast<float>(j - 2);
    }
    return 0.46f;
  });
}

std::string row_of(const std::string& name, const bp::MapSet& m) {
  std::string row = name;
  for (const auto* map : {&m.colour, &m.normal, &m.orm, &m.height}) {
    char word[20];
    std::snprintf(word, sizeof word, " %016llx",
                  static_cast<unsigned long long>(bp::map_digest(*map)));
    row += word;
  }
  return row;
}

bp::Grown grown(const bp::LabPlanes& p, bp::Kind kind) {
  bp::GrowOptions o;
  o.scale = 4;
  o.kind = kind;
  return bp::grow(p, o);
}
// Grown once for every case that looks at them.
const bp::Grown& bricks_grown() {
  static const bp::Grown g = grown(bricks(), bp::Kind::brick);
  return g;
}
const bp::Grown& plate_grown() {
  static const bp::Grown g = grown(plate(), bp::Kind::metal);
  return g;
}

}  // namespace

TEST(names_tell_materials) {
  CHECK(bp::kind_of_name("GRASS1_2") == bp::Kind::grass);
  CHECK(bp::kind_of_name("rusty_metal") == bp::Kind::metal);
  CHECK(bp::kind_of_name("wbrick1_4") == bp::Kind::brick);
  CHECK(bp::kind_of_name("zzz") == bp::Kind::unknown);
}

TEST(every_map_holds_its_digest) {
  const std::string got[] = {row_of("bricks", bp::pack(bricks_grown())),
                             row_of("plate", bp::pack(plate_grown())),
                             row_of("lawn", bp::pack(grown(bricks(), bp::Kind::grass)))};
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden), std::ios::binary);
    for (const std::string& row : got) out << row << "\n";
    return;
  }
  std::ifstream in(ge::test::root_path(kGolden));
  size_t n = 0;
  for (std::string line; std::getline(in, line); ++n) {
    if (n >= std::size(got)) break;
    CHECK(line == got[n]);
    if (line != got[n]) std::printf("  want %s\n  got  %s\n", line.c_str(), got[n].c_str());
  }
  CHECK(n == std::size(got));
}

TEST(joints_sink_and_the_colour_shrinks_back) {
  const bp::Grown& g = bricks_grown();
  CHECK(g.w == 4 * kSide && g.h == 4 * kSide);
  double joint = 0, brick = 0;
  int joints = 0, faces = 0;
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      const float z = g.height.v[g.height.index(x, y)];
      if (in_joint(x / 4, y / 4))
        joint += static_cast<double>(z), ++joints;
      else
        brick += static_cast<double>(z), ++faces;
    }
  CHECK(joint / joints < brick / faces - 0.1);
  CHECK(g.proof < 0.03f);
}

TEST(rivets_stand_out) {
  const bp::Grown& g = plate_grown();
  for (const auto& r : kRivets) {
    const auto high = [&](int x, int y) { return g.height.v[g.height.index(x, y)]; };
    CHECK(high(4 * r[0] + 2, 4 * r[1] + 2) > high(4 * r[0] + 2, 4 * (r[1] + 5)) + 0.2f);
  }
}

TEST(dither_is_not_taken_for_a_pattern) {
  // One grey between two of the palette's: painted as a checker, meant as plain.
  const bp::LabPlanes p = painted(3, 0, 0, 0, [](int, int) { return 0.475f; });
  const bp::Grown g = grown(p, bp::Kind::metal);
  // How much of the checker is left: the light on its even texels against its odd ones.
  const auto checker = [](const bp::Plane& l, int scale) {
    double sum = 0;
    for (int y = 0; y < l.h; ++y)
      for (int x = 0; x < l.w; ++x)
        sum += ((x / scale + y / scale) & 1 ? 1 : -1) * static_cast<double>(l.v[l.index(x, y)]);
    return std::fabs(sum) / static_cast<double>(l.v.size());
  };
  CHECK(checker(p.l, 1) > 0.02);
  CHECK(checker(g.colour.l, 4) < 0.25 * checker(p.l, 1));
}

// Every map laid side by side with itself shows no seam. The step over the border says nothing
// alone (a joint may lie there), so it is held against the same place grown from the middle of the
// picture: the source is moved by half its size, and what was the border is then inside.
TEST(what_tiles_goes_on_tiling) {
  constexpr int kScale = 4;
  const bp::LabPlanes pictures[] = {bricks(), plate()};
  const bp::Kind kinds[] = {bp::Kind::brick, bp::Kind::metal};
  for (int n = 0; n < 2; ++n) {
    const bp::LabPlanes& p = pictures[n];
    const int w = p.l.w, h = p.l.h;
    bp::LabPlanes moved(w, h);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x)
        moved.set(moved.l.index(x, y), p.get(p.l.index((x + w / 2) % w, (y + h / 2) % h)));
    const bp::Grown &at_border = n == 0 ? bricks_grown() : plate_grown(),
                    inside = grown(moved, kinds[n]);
    const bp::Plane* maps[][2] = {
        {&at_border.colour.l, &inside.colour.l}, {&at_border.colour.a, &inside.colour.a},
        {&at_border.height, &inside.height},     {&at_border.occlusion, &inside.occlusion},
        {&at_border.rough, &inside.rough},       {&at_border.metal, &inside.metal}};
    const char* names[] = {"lightness", "hue", "height", "occlusion", "roughness", "metal"};
    for (size_t m = 0; m < std::size(maps); ++m) {
      const bp::Plane &a = *maps[m][0], &b = *maps[m][1];
      double border = 0, middle = 0;
      for (int y = 0; y < a.h; ++y) {
        border += std::fabs(static_cast<double>(a.at(0, y) - a.at(a.w - 1, y)));
        middle += std::fabs(static_cast<double>(b.at(b.w / 2, y) - b.at(b.w / 2 - 1, y)));
      }
      for (int x = 0; x < a.w; ++x) {
        border += std::fabs(static_cast<double>(a.at(x, 0) - a.at(x, a.h - 1)));
        middle += std::fabs(static_cast<double>(b.at(x, b.h / 2) - b.at(x, b.h / 2 - 1)));
      }
      // The grain falls elsewhere when the picture moves: a fifth either way is its own chance.
      const double per = 2.0 * kScale * w;
      const bool same = border / per < 1.2 * middle / per + 0.002;
      CHECK(same);
      if (!same)
        std::printf("  picture %d, %s: steps %.4f over the border, %.4f inside\n", n, names[m],
                    border / per, middle / per);
    }
  }
}
