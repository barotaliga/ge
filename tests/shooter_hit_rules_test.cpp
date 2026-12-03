// Tests: the hit sets (genres/shooter/hit_rules.hpp): each game's blast reaches, counts, looks and
// pushes as that game's own rules do, the sets are found by id and number, and the same blast on
// the same body differs set by set where the games do.
//
// ge:summary Tests: the three games' hit sets answer a blast as each game's own rules do
// ge:keywords test hit-rules blast_points blast_sight blow_push hit_set q1 q2 q3
// ge:skill shooter testing
// ge:test tests/shooter_hit_rules_test.cpp
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/q2/defs/q2_arms.hpp"
#include "shooters_edge/q3/defs/q3_body.hpp"

namespace {

namespace sh = ge::shooter;
namespace cl = ge::classic;

// A player standing at `place` in a box 32 wide and 56 tall, its feet 24 under its place.
sh::HitBody player(sh::Vec3f place) {
  return sh::hit_body(place, place + sh::Vec3f{-16, -16, -24}, place + sh::Vec3f{16, 16, 32});
}

TEST(a_set_is_found_by_its_games_id_and_by_its_number) {
  CHECK(sh::hit_set("q1") == &sh::kQ1Hits && sh::hit_set("q3") == &sh::kQ3Hits);
  CHECK(sh::hit_set("doom") == nullptr && sh::hit_by_number(0) == nullptr);
  for (int n = 1; n <= 3; ++n) CHECK(sh::hit_number(sh::hit_by_number(n)) == n);
  CHECK(sh::hit_number(nullptr) == 0);
}

TEST(quake_iii_arenas_set_counts_as_its_own_rules_do_at_every_distance) {
  const sh::Vec3f at{0, 0, 0};
  for (int step = 0; step < 58; ++step) {
    const float x = float(step) * 3.5f;
    const sh::HitBody b = player({x, 7, 10});
    const float away = cl::q3_blast_distance(at, b.low, b.high);
    const int32_t theirs = cl::q3_blast_points(100, 120, away);
    CHECK(sh::blast_points(sh::kQ3Hits, at, 100, 120, b) == float(theirs));
  }
  // Exactly at the rim is out; inside the box is the whole blast.
  CHECK(sh::blast_points(sh::kQ3Hits, {136, 0, 0}, 100, 120, player({0, 0, 0})) == -1);
  CHECK(sh::blast_points(sh::kQ3Hits, {3, 3, 3}, 100, 120, player({0, 0, 0})) == 100);
  const sh::Vec3f way = sh::blast_push_way(sh::kQ3Hits, {10, 0, 0}, player({50, 0, 8}));
  CHECK(way == cl::q3_blast_dir({10, 0, 0}, {50, 0, 8}));
  CHECK(sh::blow_push(sh::kQ3Hits, 100, false) == cl::kQ3PushScale * 100 / cl::kQ3PushMass);
  CHECK(sh::blow_push(sh::kQ3Hits, 900, true) == 1000);  // 200 points counted at most
}

TEST(quakes_and_quake_iis_sets_take_half_the_distance_to_the_middle_off) {
  const sh::HitBody b = player({100, 0, 0});  // its middle 4 over its place
  const float middle = sh::length(sh::Vec3f{100, 0, 4});
  CHECK(sh::blast_points(sh::kQ1Hits, {}, 120, 0, b) == 120 - 0.5f * middle);
  CHECK(sh::blast_points(sh::kQ2Hits, {}, 120, 120, b) == 120 - 0.5f * middle);
  // Quake's blast has no radius of its own: its damage and 40 more, to the box's middle.
  CHECK(sh::blast_radius(sh::kQ1Hits, 120, 0) == 160 && sh::blast_radius(sh::kQ2Hits, 120, 0) == 0);
  CHECK(sh::blast_points(sh::kQ1Hits, {}, 120, 0, player({161, 0, -4})) == -1);
  CHECK(sh::blast_points(sh::kQ1Hits, {}, 120, 0, player({159, 0, -4})) > 0);
  // Quake II's reaches by the box's nearest point, so a body whose middle is past the radius
  // still takes what is left.
  const sh::HitBody far = player({130, 0, -4});
  CHECK(sh::blast_points(sh::kQ2Hits, {}, 120, 120, far) == 120 - 0.5f * 130);
  CHECK(sh::blast_points(sh::kQ2Hits, {}, 120, 120, player({137, 0, -4})) == -1);
  // Nothing left is no blow.
  CHECK(sh::blast_points(sh::kQ2Hits, {}, 20, 120, player({60, 0, -4})) == -1);
  // The push: Quake's 8 a point, Quake II's by a player's mass, more on oneself.
  CHECK(sh::blow_push(sh::kQ1Hits, 50, false) == 400);
  CHECK(sh::blow_push(sh::kQ2Hits, 50, false) == cl::q2_push(50, cl::kQ2PlayerMass, false));
  CHECK(sh::blow_push(sh::kQ2Hits, 50, true) == cl::q2_push(50, cl::kQ2PlayerMass, true));
  CHECK(sh::blast_push_way(sh::kQ2Hits, {10, 0, 0}, b) == (sh::Vec3f{90, 0, 0}));
}

TEST(the_sight_lines_end_at_the_place_or_the_boxs_middle_and_round_it) {
  const sh::HitBody b = player({100, 50, 0});
  const auto q2 = sh::blast_sight(sh::kQ2Hits, b);
  CHECK(q2[0] == b.place && q2[1] == (sh::Vec3f{115, 65, 0}) && q2[4] == (sh::Vec3f{85, 35, 0}));
  const auto q3 = sh::blast_sight(sh::kQ3Hits, b);
  CHECK(q3[0] == (sh::Vec3f{100, 50, 4}) && q3[2] == (sh::Vec3f{115, 35, 4}));
}

TEST(the_same_rocket_on_the_same_player_lands_differently_set_by_set) {
  // A rocket of 100 with a radius of 120 going off 80 units to a player's side.
  const sh::HitBody b = player({80, 0, 0});
  const float q1 = sh::blast_points(sh::kQ1Hits, {}, 100, 120, b);
  const float q2 = sh::blast_points(sh::kQ2Hits, {}, 100, 120, b);
  const float q3 = sh::blast_points(sh::kQ3Hits, {}, 100, 120, b);
  CHECK(q1 == q2 && q1 > 59 && q1 < 61);  // half of 80 off
  CHECK(q3 == 46);                        // 64 units to the box, of 120
  CHECK(sh::blow_push(sh::kQ1Hits, q1, false) > sh::blow_push(sh::kQ3Hits, q3, false));
  CHECK(sh::blow_push(sh::kQ3Hits, q3, false) > sh::blow_push(sh::kQ2Hits, q2, false));
}

}  // namespace
