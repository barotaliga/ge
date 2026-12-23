// engine/blueprint's reader, the network that says what a small texture shows. Its bits are the
// same everywhere (the golden digest in blueprint_grow_test covers them through the maps); here:
// what tiles goes on tiling whatever the size, a picture laid out twice reads as itself twice, and
// a damaged weights file is refused with a reason.
//
// ge:summary Tests the reader: no seam at any size, shifts carried through, bad weights refused
// ge:keywords test blueprint reader network seam tile wrap shift weights refused
// ge:skill testing textures
#include "blueprint/reader.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"

namespace bp = ge::blueprint;

namespace {

// A few boxes and a speckle over the border, so a seam would have something to break.
bp::LabPlanes picture(int w, int h) {
  ge::core::Rng rng = ge::core::make_rng(21);
  bp::LabPlanes p(w, h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const bool bar = (x + 3) % w < 6 || (y + 2) % h < 4;
      const float speck = 0.03f * static_cast<float>(ge::core::next(rng));
      p.set(p.l.index(x, y), {bar ? 0.62f + speck : 0.34f + speck, bar ? 0.02f : 0.0f, 0.03f});
    }
  return p;
}

bp::LabPlanes shifted(const bp::LabPlanes& p, int dx, int dy) {
  bp::LabPlanes out(p.l.w, p.l.h);
  for (int y = 0; y < p.l.h; ++y)
    for (int x = 0; x < p.l.w; ++x)
      out.set(out.l.index(x, y),
              p.get(p.l.index(bp::wrap(x + dx, p.l.w), bp::wrap(y + dy, p.l.h))));
  return out;
}

// The most any point of `a` differs from the same point of `b`, which was read `dx`, `dy` texels
// on.
float apart(const bp::Plane& a, const bp::Plane& b, int dx, int dy) {
  float most = 0;
  for (int y = 0; y < a.h; ++y)
    for (int x = 0; x < a.w; ++x)
      most = std::max(
          most,
          std::fabs(a.wrapped(x + dx * bp::kReaderScale, y + dy * bp::kReaderScale) - b.at(x, y)));
  return most;
}

}  // namespace

// Read with the border moved to the middle, every point comes out as it did at the border: the
// border is no place of its own, so nothing shows there when the texture repeats.
TEST(the_border_is_read_as_any_other_place) {
  constexpr int kSizes[][2] = {{64, 64}, {32, 64}, {24, 40}};
  for (const auto& size : kSizes) {
    const int w = size[0], h = size[1];
    const bp::LabPlanes p = picture(w, h);
    const int dx = w / 16 * 8, dy = h / 16 * 8;
    const bp::Reading a = bp::Reader::standard().read(p, bp::Kind::metal);
    const bp::Reading b = bp::Reader::standard().read(shifted(p, dx, dy), bp::Kind::metal);
    CHECK(a.colour.l.w == w * bp::kReaderScale && a.colour.l.h == h * bp::kReaderScale);
    CHECK(apart(a.colour.l, b.colour.l, dx, dy) < 1e-4f);
    CHECK(apart(a.height, b.height, dx, dy) < 1e-3f);
    CHECK(apart(a.light, b.light, dx, dy) < 1e-4f);
    CHECK(apart(a.metal, b.metal, dx, dy) < 1e-4f);
  }
}

TEST(damaged_weights_are_refused) {
  std::string error;
  const std::vector<unsigned char> junk = {'n', 'o', 'p', 'e', 0, 0};
  CHECK(bp::Reader::from(junk, &error) == nullptr);
  CHECK(error.find("GEBR") != std::string::npos);
  std::vector<unsigned char> cut = {'G', 'E', 'B', 'R', 1, 0, 8, 0, 8,  0, 8,  0,
                                    8,   0,   8,   0,   8, 0, 2, 0, 43, 0, 14, 0};
  CHECK(bp::Reader::from(cut, &error) == nullptr);
  CHECK(error.find("export.py") != std::string::npos);
}
