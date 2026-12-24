// engine/bake/dome.hpp: every way lies in one piece, the pieces fill the round and light level
// ground by the shares they say, and they go round from +x toward +z.
//
// ge:summary Test: the sky's 20 pieces: which a way lies in, how much of the round each fills
// ge:keywords test bake dome sky-dome dome_piece dome_solid dome_level_share
// ge:skill testing render
#include "bake/dome.hpp"

#include <cmath>

#include "check.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"

namespace b = ge::bake;
namespace libm = ge::core::libm;

namespace {
bool near(double got, double want, double off) { return std::fabs(got - want) <= off; }
constexpr double kPi = 3.141592653589793;
}  // namespace

TEST(the_pieces_go_round_from_x_toward_z) {
  for (int ring = 0; ring < b::kDomeRings; ring++) {
    const double y = (b::kDomeSines[ring] + b::kDomeSines[ring + 1]) / 2,
                 flat = std::sqrt(1 - y * y);
    for (int k = 0; k < b::kDomeAround; k++) {
      for (const double off : {-29.0, 0.0, 29.0}) {
        const double a = (60 * k + off) * kPi / 180;
        const double d[3] = {flat * libm::cos(a), y, flat * libm::sin(a)};
        CHECK(b::dome_piece(d) == ring * b::kDomeAround + k);
      }
    }
  }
  const double up[3] = {0, 1, 0}, down[3] = {0, -1, 0};
  CHECK(b::dome_piece(up) == b::kDomeUnder - 1);
  CHECK(b::dome_piece(down) == b::kDomeUnder);
}

TEST(the_pieces_fill_the_round) {
  double solid = 0, level = 0;
  for (int p = 0; p < b::kDomePieces; p++) {
    solid += b::dome_solid(p);
    level += b::dome_level_share(p);
  }
  CHECK(near(solid, 4 * kPi, 1e-12));
  CHECK(near(level, 1, 1e-12));
}

// Ways strewn evenly over the round fall in each piece by its share of it, and light level ground
// by the share the piece says.
TEST(a_pieces_shares_are_what_even_ways_find) {
  ge::core::Rng rng(141);
  constexpr int kWays = 200000;
  double count[b::kDomePieces] = {}, lit[b::kDomePieces] = {};
  for (int i = 0; i < kWays; i++) {
    const double y = ge::core::next(rng) * 2 - 1, a = ge::core::next(rng) * 2 * kPi,
                 flat = std::sqrt(1 - y * y);
    const double d[3] = {flat * libm::cos(a), y, flat * libm::sin(a)};
    const int p = b::dome_piece(d);
    count[p] += 1.0 / kWays;
    lit[p] += (y > 0 ? 4 * y : 0) / kWays;
  }
  for (int p = 0; p < b::kDomePieces; p++) {
    CHECK(near(count[p], b::dome_solid(p) / (4 * kPi), 0.004));
    CHECK(near(lit[p], b::dome_level_share(p), 0.006));
  }
}
