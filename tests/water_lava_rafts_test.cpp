// engine/water/lava_rafts.hpp: the crust stays a crust over minutes (its cover, its rafts apart, no
// raft past the most), it moves and turns over (rafts are born, sink and go), a body pushes the
// rafts it walks through and breaks one it treads on, a blow opens a hole that closes again, the
// glow level swings round 1, and one seed is one lake to the bit
// (tests/golden/water_lava_rafts.txt).
//
// ge:summary Test: lava's rafts: the cover held, the turnover, a push, a blow, the level, the bits
// ge:keywords test lava rafts crust touch_lava break-raft lava_level bubbles drops golden
// ge:skill water testing
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "water/lava_rafts.hpp"
#include "water_golden.hpp"

namespace {

namespace gw = ge::water;

void run(gw::LavaLake& lake, double seconds) {
  const int steps = static_cast<int>(std::lround(seconds / gw::kRaftStep));
  for (int k = 0; k < steps; ++k) {
    gw::step_lava(lake);
    lake.stamps.clear();
  }
}

double gap(const gw::LavaLake& lake, double x, double z) {
  double open = 9;
  for (const gw::Raft& r : lake.rafts)
    open = std::min(open, std::hypot(gw::tile_gap(r.x, x), gw::tile_gap(r.z, z)) - r.r);
  return open;
}

}  // namespace

TEST(a_crust_stays_a_crust_and_turns_over) {
  gw::LavaLake lake = gw::make_lava({});
  const uint32_t first = lake.next_id;
  for (int minute = 0; minute < 3; ++minute) {
    run(lake, 60);
    CHECK(lake.covered > 0.45 && lake.covered < 0.75);
    CHECK(lake.rafts.size() > 200 && lake.rafts.size() <= static_cast<size_t>(gw::kRaftsMost));
  }
  // Rafts were born and rafts sank: few of the first are left.
  CHECK(lake.next_id > first + 200);
  size_t old = 0;
  double fastest = 0, mean = 0;
  for (const gw::Raft& r : lake.rafts) {
    old += r.id < first ? 1 : 0;
    fastest = std::max(fastest, std::hypot(r.vx, r.vz));
    mean += std::hypot(r.vx, r.vz) / static_cast<double>(lake.rafts.size());
    CHECK(r.x >= 0 && r.x < gw::kRaftTile && r.z >= 0 && r.z < gw::kRaftTile);
  }
  CHECK(old < lake.rafts.size() / 4);
  CHECK(mean > 0.03);  // it moves
  CHECK(fastest < 4);  // and nothing is flung across it on its own
}

TEST(a_blow_opens_a_hole_that_closes) {
  gw::LavaLake lake = gw::make_lava({});
  // In the middle of its largest raft.
  const auto big = std::ranges::max_element(lake.rafts, {}, &gw::Raft::r);
  const double x = big->x, z = big->z;
  CHECK(gap(lake, x, z) < 0);
  const size_t aloft = lake.drops.size();
  gw::touch_lava(lake, {.x = x, .z = z, .radius = 0.8, .hit = true});
  // Fine drops, each with a finer one beside it that leaves no mark.
  CHECK(lake.drops.size() == aloft + 18);
  size_t marks = 0;
  for (size_t i = aloft; i < lake.drops.size(); ++i) {
    CHECK(lake.drops[i].size > 0.003 && lake.drops[i].size <= 0.03);
    marks += lake.drops[i].splat > 0 ? 1 : 0;
  }
  CHECK(marks == 9);
  run(lake, 0.6);
  const double open = gap(lake, x, z);
  CHECK_MSG(open > 0.1, "the hole is " + std::to_string(open) + " m wide; see touch_lava");
  // Its crust comes back over it within a couple of minutes.
  bool closed = false;
  for (int k = 0; k < 240 && !closed; ++k) {
    run(lake, 0.5);
    closed = gap(lake, x, z) < 0;
  }
  CHECK(closed);
}

TEST(a_body_pushes_the_rafts_it_wades_through) {
  gw::LavaLake still = gw::make_lava({}), waded = gw::make_lava({});
  for (int k = 0; k < 60; ++k) {
    const double x = 20 + 1.5 * k * gw::kRaftStep;
    gw::touch_lava(waded, {.x = x, .z = 20, .vx = 1.5, .radius = 0.35});
    gw::step_lava(waded);
    gw::step_lava(still);
  }
  // Beside its way the rafts are not where they were; far from it they still are.
  double near = 0, far = 0;
  for (const gw::Raft& r : waded.rafts) {
    for (const gw::Raft& s : still.rafts) {
      if (s.id != r.id) continue;
      const double moved = std::hypot(gw::tile_gap(r.x, s.x), gw::tile_gap(r.z, s.z));
      const double off = std::hypot(gw::tile_gap(s.x, 21.5), gw::tile_gap(s.z, 20));
      if (off < 2.5) near = std::max(near, moved);
      if (off > 15) far = std::max(far, moved);
    }
  }
  CHECK(near > 0.15);
  CHECK(far < 0.05);
}

TEST(the_level_swings_round_one) {
  gw::LavaLake lake = gw::make_lava({});
  double sum = 0, lo = 9, hi = 0, jump = 0, last = gw::lava_level(lake, 12, 30, 4);
  int n = 0;
  for (int k = 0; k < 120 * 30; ++k, ++n) {
    gw::step_lava(lake);
    lake.stamps.clear();
    const double v = gw::lava_level(lake, 12, 30, 4);
    sum += v;
    lo = std::min(lo, v);
    hi = std::max(hi, v);
    jump = std::max(jump, std::fabs(v - last));
    last = v;
  }
  CHECK_MSG(std::fabs(sum / n - 1) < 0.25, "its mean is " + std::to_string(sum / n));
  CHECK_MSG(hi - lo > 0.2, "it only swings " + std::to_string(hi - lo));
  CHECK(jump < 0.5);
}

TEST(one_seed_is_one_lake_to_the_bit) {
  std::vector<std::vector<uint64_t>> rows;
  for (const double plate : {1.6, 2.8}) {
    gw::LavaLake lake = gw::make_lava({.plate = plate, .seed = 7});
    run(lake, 5);
    gw::touch_lava(lake, {.x = 10, .z = 10, .radius = 1, .hit = true});
    run(lake, 5);
    uint64_t sum = 0xcbf29ce484222325;
    for (const gw::Raft& r : lake.rafts)
      for (const double v : {r.x, r.z, r.angle, r.r, r.sink})
        sum = (sum ^ std::bit_cast<uint64_t>(v)) * 0x100000001b3;
    rows.push_back({lake.rafts.size(), sum, std::bit_cast<uint64_t>(lake.rafts[0].x),
                    std::bit_cast<uint64_t>(lake.covered),
                    std::bit_cast<uint64_t>(gw::lava_level(lake, 10, 10, 3))});
  }
  ge::test::hold_golden("tests/golden/water_lava_rafts.txt",
                        "per plate: rafts, their digest, a raft's x, the cover, a level "
                        "(water_lava_rafts_test)",
                        rows);
}
