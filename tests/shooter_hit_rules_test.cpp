// Tests: the hit sets (genres/shooter/hit_rules.hpp): each game's blast reaches, counts, looks and
// pushes as that game's own rules do, the sets are found by id and number, and the same blast on
// the same body differs set by set where the games do. A direct hit: each set's box and how near
// a line stops to it, Quake's held to a line through a box hull.
//
// ge:summary Tests: the three games' hit sets answer a blast and a shot as each game's rules do
// ge:keywords test hit-rules blast_points blast_sight blow_push hit_set q1 q2 q3 shot_box
// ge:keywords shot_meets skin direct-hit
// ge:skill shooter testing
// ge:test tests/shooter_hit_rules_test.cpp
#include <string>

#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"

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

TEST(a_shot_meets_each_sets_own_box) {
  const sh::Vec3f place{100, 50, 24};
  // Standing: Quake's and Quake II's 32 wide, Quake III Arena's 30, all 24 under to 32 over.
  for (const sh::HitRules* set : {&sh::kQ1Hits, &sh::kQ2Hits, &sh::kQ3Hits}) {
    const float half = set == &sh::kQ3Hits ? 15.0f : 16.0f;
    const sh::HitBox b = sh::shot_box(*set, place, false, 32);
    CHECK(b.low == (sh::Vec3f{100 - half, 50 - half, 0}));
    CHECK(b.high == (sh::Vec3f{100 + half, 50 + half, 56}));
  }
  // Ducked: Quake II's top 4 over the place, Quake III Arena's 16; Quake's set knows no duck
  // and keeps the body's own top.
  CHECK(sh::shot_box(sh::kQ2Hits, place, true, 16).high.z == 28);
  CHECK(sh::shot_box(sh::kQ3Hits, place, true, 4).high.z == 40);
  CHECK(sh::shot_box(sh::kQ1Hits, place, true, 4).high.z == 28);
  CHECK(sh::shot_box(sh::kQ1Hits, place, true, 16).high.z == 40);
}

TEST(a_line_stops_each_sets_skin_short_of_the_side_it_meets) {
  const sh::Vec3f place{0, 0, 24};
  const sh::Vec3f from{-200, 0, 30}, to{200, 0, 30};
  const auto stops_at = [&](const sh::HitRules& set, sh::Vec3f a, sh::Vec3f b) {
    const sh::ShotMeet met = sh::shot_meets(set, a, b, sh::shot_box(set, place, false, 32));
    CHECK(met.hit() && met.normal == (sh::Vec3f{-1, 0, 0}));
    return (a + (b - a) * met.fraction).x;
  };
  CHECK(stops_at(sh::kQ1Hits, from, to) == -16.03125f);
  CHECK(stops_at(sh::kQ2Hits, from, to) == -16.03125f);
  CHECK(stops_at(sh::kQ3Hits, from, to) == -15.125f);
  // Half a unit inside Quake's box's side is half a unit outside Quake III Arena's.
  const sh::Vec3f beside{-200, 15.5f, 30}, past{200, 15.5f, 30};
  CHECK(stops_at(sh::kQ1Hits, beside, past) == -16.03125f);
  CHECK(!sh::shot_meets(sh::kQ3Hits, beside, past, sh::shot_box(sh::kQ3Hits, place, false, 32))
             .hit());
  // A line that ends a sixteenth short of the side: Quake III Arena's set meets it (within its
  // eighth) where it starts; the others miss.
  const sh::Vec3f near{-15.0625f - 1, 0, 30}, nearer{-15.0625f, 0, 30};
  const sh::ShotMeet q3 =
      sh::shot_meets(sh::kQ3Hits, near, nearer, sh::shot_box(sh::kQ3Hits, place, false, 32));
  CHECK(q3.hit() && q3.fraction > 0.93f && q3.fraction < 0.94f);
  const sh::Vec3f short_of{-16.0625f, 0, 30};
  CHECK(!sh::shot_meets(sh::kQ1Hits, from, short_of, sh::shot_box(sh::kQ1Hits, place, false, 32))
             .hit());
  // From inside the box: met at once. Along a side, never through it: a miss.
  CHECK(sh::shot_meets(sh::kQ2Hits, place, to, sh::shot_box(sh::kQ2Hits, place, false, 32))
            .fraction == 0);
  const sh::Vec3f over{-200, 0, 57}, over_end{200, 0, 57};
  CHECK(!sh::shot_meets(sh::kQ1Hits, over, over_end, sh::shot_box(sh::kQ1Hits, place, false, 32))
             .hit());
}

TEST(quakes_set_meets_a_body_where_a_line_through_its_box_hull_does) {
  // Quake's own trace against a body is a line through the six planes of its box, stopped 1/32
  // back: the set's box and stop are held to it over a fan of lines, hits and misses alike.
  const sh::Vec3f place{0, 0, 24};
  const sh::HitBox box = sh::shot_box(sh::kQ1Hits, place, false, 32);
  const sh::BoxHull body = sh::make_box_hull(box.low, box.high);
  int hits = 0, misses = 0;
  for (int across = -40; across <= 40; ++across)
    for (int up = -8; up <= 8; ++up) {
      const sh::Vec3f from{-300, float(across) * 0.9f, 30 + float(up) * 6.1f};
      const sh::Vec3f to{300, float(across) * 0.7f, 28 - float(up) * 0.7f};
      const sh::HullTrace theirs = sh::trace_hull_original(body.hull(), from, to);
      const sh::ShotMeet ours = sh::shot_meets(sh::kQ1Hits, from, to, box);
      CHECK(ours.hit() == (theirs.fraction < 1));
      if (!ours.hit()) {
        ++misses;
        continue;
      }
      ++hits;
      const sh::Vec3f end = from + (to - from) * ours.fraction;
      CHECK(sh::length(end - theirs.endpos) < 0.01f);
      CHECK(ours.normal == theirs.plane.normal);
    }
  CHECK_MSG(hits > 300 && misses > 300, std::to_string(hits) + " " + std::to_string(misses));
}

}  // namespace
