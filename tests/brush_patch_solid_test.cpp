// Tests: a curved patch as a solid (genres/brush/patch_solid.hpp). A flat patch is one facet of
// four borders, its bevels and its back; an arch is cut where it curves more than 16 units from
// the chord and every facet's borders close round it; a tube whose first and last columns meet
// wraps; a patch past a limit or holding a point that is not a number is refused with the reason;
// and an arch's planes and facets hold golden (tests/golden/brush_patch_solid.txt; rewrite it
// with GE_GOLDEN_WRITE=1 when the solid deliberately changes).
//
// ge:summary Test: a patch's solid: a flat facet, an arch's facets, a wrapped tube, refusals
// ge:keywords test brush patch solid facet border bevel wrap subdivide refuse golden
// ge:skill brush testing
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "brush/patch_solid.hpp"
#include "check.hpp"
#include "golden.hpp"

namespace {

namespace br = ge::brush;

constexpr const char* kGolden = "tests/golden/brush_patch_solid.txt";

// A sheet of `w` × `h` points over x 0..(w−1)·64 and y 0..(h−1)·64 at z 0.
std::vector<float> flat(int w, int h) {
  std::vector<float> p;
  for (int j = 0; j < h; ++j) {
    for (int i = 0; i < w; ++i) p.insert(p.end(), {float(i) * 64, float(j) * 64, 0});
  }
  return p;
}

// An arch along y: across x it rises from z 0 at ±`half` through a control point at `rise`.
std::vector<float> arch(float half, float rise) {
  std::vector<float> p;
  for (int j = 0; j < 3; ++j) {
    const float y = float(j) * 100;
    p.insert(p.end(), {-half, y, 0, 0, y, rise, half, y, 0});
  }
  return p;
}

// A tube round the z axis: eight pieces of a square's corners and edge middles, closed.
std::vector<float> tube() {
  const float ring[9][2] = {{64, 0},    {64, 64}, {0, 64},   {-64, 64}, {-64, 0},
                            {-64, -64}, {0, -64}, {64, -64}, {64, 0}};
  std::vector<float> p;
  for (int j = 0; j < 3; ++j) {
    for (const auto& r : ring) p.insert(p.end(), {r[0], r[1], float(j) * 64});
  }
  return p;
}

float length(const float n[3]) { return std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); }

TEST(a_flat_patch_is_one_facet_with_four_borders_bevels_and_a_back) {
  br::PatchSolid s;
  std::string why;
  CHECK_MSG(br::build_patch_solid(flat(3, 3), 3, 3, &s, &why), why);
  CHECK(s.facets.size() == 1);
  if (s.facets.size() != 1) return;
  const br::PatchFacet& f = s.facets[0];
  const br::PatchPlane& p = s.planes[size_t(f.plane)];
  CHECK(p.n[0] == 0 && p.n[1] == 0 && (p.n[2] == 1 || p.n[2] == -1) && p.d == 0);
  // Four edges, the box's bevels on the axes the sheet does not already close, and its back last.
  CHECK(f.borders >= 5 && f.borders <= br::kMaxFacetBorders);
  CHECK(f.border[f.borders - 1] == f.plane);
  // The bounds are the points' grown by 1.
  CHECK(s.lo[0] == -1 && s.lo[1] == -1 && s.lo[2] == -1);
  CHECK(s.hi[0] == 129 && s.hi[1] == 129 && s.hi[2] == 1);
}

TEST(an_arch_is_cut_into_facets_whose_borders_close_round_them) {
  br::PatchSolid s;
  std::string why;
  CHECK_MSG(br::build_patch_solid(arch(128, 256), 3, 3, &s, &why), why);
  // The curve leaves its chord by far more than 16 units, so it is halved more than once.
  CHECK(s.facets.size() >= 4);
  for (const br::PatchPlane& p : s.planes) {
    CHECK(std::fabs(length(p.n) - 1) < 1e-4f);
    CHECK(p.signbits == ((p.n[0] < 0 ? 1 : 0) | (p.n[1] < 0 ? 2 : 0) | (p.n[2] < 0 ? 4 : 0)));
  }
  for (const br::PatchFacet& f : s.facets) {
    CHECK(f.plane >= 0 && size_t(f.plane) < s.planes.size());
    CHECK(f.borders >= 4 && f.borders <= br::kMaxFacetBorders);
    CHECK(f.border[f.borders - 1] == f.plane);
    for (int k = 0; k < f.borders; ++k)
      CHECK(f.border[k] >= 0 && size_t(f.border[k]) < s.planes.size());
  }
  // A gentler arch stays within 16 units of fewer chords: fewer facets.
  br::PatchSolid low;
  CHECK_MSG(br::build_patch_solid(arch(128, 48), 3, 3, &low, &why), why);
  CHECK(low.facets.size() < s.facets.size() && !low.facets.empty());
  // The same points give the same solid.
  br::PatchSolid again;
  CHECK(br::build_patch_solid(arch(128, 256), 3, 3, &again, &why));
  CHECK(again.planes.size() == s.planes.size() && again.facets.size() == s.facets.size());
}

TEST(a_tube_whose_ends_meet_wraps) {
  br::PatchSolid s;
  std::string why;
  CHECK_MSG(br::build_patch_solid(tube(), 9, 3, &s, &why), why);
  CHECK(s.facets.size() >= 8);
  CHECK(s.lo[0] <= -64 && s.hi[0] >= 64 && s.lo[2] == -1 && s.hi[2] == 129);
}

TEST(a_patch_past_a_limit_or_not_a_number_is_refused) {
  br::PatchSolid s;
  std::string why;
  CHECK(!br::build_patch_solid(flat(4, 3), 4, 3, &s, &why));
  CHECK(why.find("4 × 3") != std::string::npos);
  CHECK(!br::build_patch_solid(flat(3, 3), 3, 5, &s, &why));
  std::vector<float> bad = flat(3, 3);
  bad[4] = std::numeric_limits<float>::quiet_NaN();
  why.clear();
  CHECK(!br::build_patch_solid(bad, 3, 3, &s, &why));
  CHECK(!why.empty());
  CHECK(!br::build_patch_solid(flat(131, 3), 131, 3, &s, &why));
}

TEST(an_archs_planes_and_facets_hold_golden) {
  br::PatchSolid s;
  std::string why;
  CHECK_MSG(br::build_patch_solid(arch(96, 144), 3, 3, &s, &why), why);
  const auto bits = [](float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return uint64_t(u);
  };
  std::vector<std::vector<uint64_t>> rows;
  rows.reserve(s.planes.size() + s.facets.size());
  for (const br::PatchPlane& p : s.planes)
    rows.push_back({bits(p.n[0]), bits(p.n[1]), bits(p.n[2]), bits(p.d), p.signbits});
  for (const br::PatchFacet& f : s.facets) {
    std::vector<uint64_t> row = {uint64_t(f.plane), uint64_t(f.borders)};
    for (int k = 0; k < f.borders; ++k)
      row.push_back(uint64_t(f.border[k]) * 2 + (f.inward[k] ? 1 : 0));
    rows.push_back(row);
  }
  std::string table =
      "# planes: normal-xyz distance signbits; then facets: plane borders "
      "border*2+inward... (brush_patch_solid_test)\n";
  for (const auto& row : rows) {
    for (size_t k = 0; k < row.size(); ++k) {
      char word[24];
      std::snprintf(word, sizeof word, k < 4 && row.size() == 5 ? "%08llx" : "%llx",
                    static_cast<unsigned long long>(row[k]));
      table += (k ? " " : "") + std::string(word);
    }
    table += "\n";
  }
  const char* write = std::getenv("GE_GOLDEN_WRITE");
  if (write && *write) {
    std::ofstream(ge::test::root_path(kGolden)) << table;
    std::printf("  wrote %s\n", kGolden);
    return;
  }
  const auto golden = ge::test::golden_rows(kGolden);
  CHECK(golden.size() == rows.size());
  for (size_t r = 0; r < golden.size() && r < rows.size(); ++r) CHECK(golden[r] == rows[r]);
}

}  // namespace
