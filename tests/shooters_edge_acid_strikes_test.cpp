// games/shooters_edge/client/effects/acid_strikes.hpp: a frame's blasts, held bolts, rails and
// rounds are strikes on a slime; a rail's coil, a bolt's streak, a map's laser, a bolt let go, an
// old blast and a round into lava are none; a shot keeps its key while it is drawn.
//
// ge:summary Tests for a frame's effects read as strikes on a slime
// ge:keywords test acid_strikes strike blast rail bolt round slime
// ge:skill shooter water testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/effects/acid_strikes.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

namespace {

namespace cl = shooters_edge::client;

std::vector<cl::LiquidStrike> read(const cl::FxFrame& fx, double t) {
  std::vector<cl::LiquidStrike> out;
  cl::acid_strikes(fx, t, out);
  return out;
}

}  // namespace

TEST(the_drawn_extras_of_a_shot_are_no_strikes) {
  cl::FxFrame fx;
  for (int i = 0; i < 5; ++i) {
    cl::HeldBeam b;
    b.entity = i;
    b.shot.born_s = 1;
    b.shot.end_s = -1;
    if (i == 1) b.trail_radius_m = 0.1f;
    if (i == 2) b.laser = true;
    if (i == 3) b.across = true;
    if (i == 4) b.shot.end_s = 1.05;
    fx.beams.push_back(b);
  }
  cl::TrailLine wisp;  // a pellet's way, a held barrel's smoke
  wisp.look = ge::render::strand_look("strand.pellet");
  fx.trail_lines.push_back(wisp);
  const auto out = read(fx, 1.1);
  CHECK_MSG(out.size() == 1, std::to_string(out.size()));
  CHECK(out[0].held == 1 && out[0].key == 0);
}

TEST(a_rail_keeps_its_key_and_a_blast_grows_old) {
  cl::FxFrame fx;
  cl::HeldBeam rail;
  rail.q2_trail = true;
  rail.shot.born_s = 1;
  fx.beams.push_back(rail);
  cl::BodyBlow blast, round;
  blast.kind = ge::ragdoll::Blow::blast;
  blast.t = round.t = 1;
  fx.blows = {blast, round};
  const auto first = read(fx, 1), next = read(fx, 1.05);
  CHECK(first.size() == 2 && next.size() == 2);
  CHECK(first[0].blast && !first[1].blast && first[0].push > first[1].push);
  CHECK(first[0].key == next[0].key && first[1].key == next[1].key && first[1].held == 0);
  CHECK(read(fx, 2).empty());
}

TEST(the_modern_rail_strikes_once_along_its_line) {
  cl::FxFrame fx;
  cl::TrailLine rail;
  rail.look = ge::render::strand_look("strand.rail");
  rail.from[0] = 1, rail.to[0] = 9;
  fx.trail_lines.push_back(rail);
  const auto out = read(fx, 1);
  CHECK(out.size() == 1);
  if (out.size() != 1) return;
  CHECK(!out[0].blast && out[0].key != 0 && out[0].held == 0);
  CHECK(out[0].from[0] == 1 && out[0].to[0] == 9 && out[0].matter == ge::water::Matter::energy);
}

TEST(rounds_strike_slime_and_not_lava) {
  cl::FxFrame fx;
  fx.liquid_hits = {{.at = {1, 2, 3}, .slime = true},
                    {.at = {1, 2, 3}, .slime = true},
                    {.at = {4, 2, 3}, .lava = true},
                    {.at = {5, 2, 3}}};
  const auto out = read(fx, 1);
  CHECK(out.size() == 2 && out[0].key != out[1].key);
  CHECK(out[0].from[1] > 2 && out[0].to[1] < 2 && out[0].matter == ge::water::Matter::metal);
}
