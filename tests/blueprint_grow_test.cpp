// engine/blueprint: a painted texture grown is a pure function of its texels. Drawn here from a
// seed (never a game's picture): a dithered brick wall whose joints must come back sunk, a steel
// plate whose rivets must come back as domes and not as blots, a dithered grey that must come
// back plain. What tiles goes on tiling, shrinking the colour gives the source back, and every
// map holds its digest against tests/golden/blueprint_grow.txt (row: picture, then the colour,
// normal, ORM and height digests). A deliberate change rewrites the table:
// `GE_GOLDEN_WRITE=1 build/<preset>/tests/blueprint_grow_test`, and the PR says why.
//
// ge:summary Tests the texture grower: rivets, joints, dither, tiling, the proof, a digest golden
// ge:keywords test blueprint grow upscale rivets studs dither tiling seam digest golden kinds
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
#include "blueprint/relief.hpp"
#include "blueprint/studs.hpp"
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
      p.set(static_cast<size_t>(y * kSide + x), {dithered(at(x, y) + speckle, x, y), a, b});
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

}  // namespace

TEST(names_tell_materials) {
  CHECK(bp::kind_of_name("GRASS1_2") == bp::Kind::grass);
  CHECK(bp::kind_of_name("rusty_metal") == bp::Kind::metal);
  CHECK(bp::kind_of_name("wbrick1_4") == bp::Kind::brick);
  CHECK(bp::kind_of_name("zzz") == bp::Kind::unknown);
}

TEST(every_map_holds_its_digest) {
  const std::string got[] = {row_of("bricks", bp::pack(grown(bricks(), bp::Kind::brick))),
                             row_of("plate", bp::pack(grown(plate(), bp::Kind::metal))),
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
  const bp::Grown g = grown(bricks(), bp::Kind::brick);
  CHECK(g.w == 4 * kSide && g.h == 4 * kSide);
  double joint = 0, brick = 0;
  int joints = 0, faces = 0;
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      const float z = g.height.v[static_cast<size_t>(y * g.w + x)];
      if (in_joint(x / 4, y / 4))
        joint += static_cast<double>(z), ++joints;
      else
        brick += static_cast<double>(z), ++faces;
    }
  CHECK(joint / joints < brick / faces - 0.1);
  CHECK(g.proof < 0.03f);
}

TEST(rivets_are_found_and_stand_out) {
  const bp::Studs s = bp::find_studs(plate());
  CHECK(s.all.size() == std::size(kRivets));
  const bp::Grown g = grown(plate(), bp::Kind::metal);
  for (const auto& r : kRivets) {
    const bool found = std::any_of(s.all.begin(), s.all.end(), [&](const bp::Stud& q) {
      return std::fabs(q.x - static_cast<float>(r[0])) < 1.2f &&
             std::fabs(q.y - static_cast<float>(r[1])) < 1.2f;
    });
    CHECK(found);
    const auto high = [&](int x, int y) { return g.height.v[static_cast<size_t>(y * g.w + x)]; };
    CHECK(high(4 * r[0] + 2, 4 * r[1] + 2) > high(4 * r[0] + 2, 4 * (r[1] + 5)) + 0.2f);
  }
  CHECK(bp::find_studs(bricks()).all.empty());
}

TEST(faces_level_out_and_edges_stand) {
  // A plate a texel proud with a ripple a texel and a half long on its face: the ripple goes, the
  // step stays.
  constexpr int kScale = 4, kSize = 24 * kScale, kHalf = 6 * kScale;
  bp::Plane rippled(kSize, kSize);
  for (int y = 0; y < kSize; ++y)
    for (int x = 0; x < kSize; ++x)
      rippled.v[rippled.index(x, y)] =
          std::abs(x - kSize / 2) < kHalf ? 1.0f + (x / 3 % 2 == 0 ? 0.04f : -0.04f) : 0.0f;
  const bp::Plane flat = bp::squared_off(rippled, 0.35f, 1.2f, kScale);
  const auto at = [&](const bp::Plane& p, int x) { return p.v[p.index(kSize / 2 + x, 5)]; };
  const auto swing = [&](const bp::Plane& p) {
    float least = at(p, 0), most = least;
    for (int x = 1; x < 12; ++x) least = std::min(least, at(p, x)), most = std::max(most, at(p, x));
    return most - least;
  };
  CHECK(swing(flat) < 0.25f * swing(rippled));
  CHECK(at(flat, kHalf - kScale) - at(flat, kHalf + kScale) > 0.8f);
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

TEST(what_tiles_goes_on_tiling) {
  const bp::Grown g = grown(bricks(), bp::Kind::brick);
  // The step across the wrapped edge is no more than that at any joint inside, bar the grain, in
  // every map and both ways.
  const auto held = [&](const std::vector<float>& v, int parts, bool across) {
    double edge = 0, inner = 0;
    const int lines = across ? g.w : g.h, along = across ? g.h : g.w;
    for (int n = 0; n < lines; ++n) {
      double step = 0;
      for (int k = 0; k < along; ++k)
        for (int c = 0; c < parts; ++c) {
          const auto at = [&](int line) {
            const int x = across ? line : k, y = across ? k : line;
            return static_cast<double>(v[static_cast<size_t>(parts * (y * g.w + x) + c)]);
          };
          step += std::fabs(at(n) - at((n + 1) % lines));
        }
      (n == lines - 1 ? edge : inner) = std::max(n == lines - 1 ? edge : inner, step);
    }
    return edge <= 1.15 * inner;
  };
  for (const bool across : {false, true}) {
    CHECK(held(g.colour.l.v, 1, across));
    CHECK(held(g.colour.a.v, 1, across));
    CHECK(held(g.colour.b.v, 1, across));
    CHECK(held(g.height.v, 1, across));
    CHECK(held(g.normal, 3, across));
    CHECK(held(g.rough.v, 1, across));
    CHECK(held(g.occlusion.v, 1, across));
  }
}
