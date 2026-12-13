// A dead body shot apart (games/shooters_edge/app/corpse_burst.hpp): the raw damage each blow
// counts, a blast's falling off with distance, the burst's speed by that damage, and the pieces:
// how many, one head, none alike, the same for the same seed, barely moving after a pellet and
// thrown after a rocket, away from the blast.
//
// ge:summary Tests a dead body shot apart: blow damage, blast falloff, burst speed, the pieces
// ge:keywords test corpse-burst v_ragdoll_gibs shootable-corpse blow-damage pieces
// ge:skill shooter
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/app/corpse_burst.hpp"

namespace {

namespace fx = shooters_edge::effects;

// A body lying on its back along x, a metre and three quarters long, still.
struct Body {
  std::vector<double> at, vel;
  Body() {
    for (int i = 0; i < 8; ++i) {
      at.insert(at.end(), {i * 0.25, 0.1 + (i == 7 ? 0.05 : 0.0), 0.0});
      vel.insert(vel.end(), {0.0, 0.0, 0.0});
    }
  }
};

fx::CorpseBurst burst_of(const Body& b, double damage) {
  fx::CorpseBurst c;
  c.at = b.at;
  c.vel = b.vel;
  c.damage = damage;
  c.dir[0] = 0;
  c.dir[1] = 0;
  c.dir[2] = 1;
  return c;
}

double speed_of(const fx::BurstPiece& p) {
  return std::sqrt(p.vel[0] * p.vel[0] + p.vel[1] * p.vel[1] + p.vel[2] * p.vel[2]);
}

double mean_speed(const std::vector<fx::BurstPiece>& ps) {
  double s = 0;
  for (const fx::BurstPiece& p : ps) s += speed_of(p);
  return ps.empty() ? 0 : s / static_cast<double>(ps.size());
}

}  // namespace

TEST(each_blow_counts_its_raw_damage_and_a_blast_falls_off_with_distance) {
  CHECK(fx::blow_damage(fx::BloodBy::pellet, 6) == 24);
  CHECK(fx::blow_damage(fx::BloodBy::pellet, 0) == fx::kPelletDamage);
  CHECK(fx::blow_damage(fx::BloodBy::nail, 1) == 9);
  CHECK(fx::blow_damage(fx::BloodBy::blade, 1) == 20);
  CHECK(fx::blow_damage(fx::BloodBy::arc, 1) == 30);
  CHECK(fx::blast_damage_at(0) == 120);
  CHECK(fx::blast_damage_at(2) == 80);
  CHECK(fx::blast_damage_at(10) == 0);
  CHECK(fx::blast_damage_at(-1) == 120);
}

TEST(the_burst_speed_grows_with_damage_between_its_bounds) {
  CHECK(fx::burst_speed(0) == fx::kBurstLeastMs);
  CHECK(std::fabs(fx::burst_speed(100) - 7.5) < 1e-12);
  CHECK(fx::burst_speed(500) == fx::kBurstMostMs);
  CHECK(fx::burst_speed(9) < fx::burst_speed(120));
}

TEST(a_burst_throws_a_few_pieces_and_one_head_none_alike_the_same_for_a_seed) {
  const Body body;
  std::vector<fx::BurstPiece> a, b;
  fx::corpse_burst(burst_of(body, 40), 7, a);
  fx::corpse_burst(burst_of(body, 40), 7, b);
  CHECK(a.size() >= static_cast<size_t>(fx::kBurstGibs + 1));
  CHECK(a.size() <= static_cast<size_t>(fx::kBurstGibs + 3));
  int heads = 0;
  for (const fx::BurstPiece& p : a) {
    heads += p.head ? 1 : 0;
    CHECK(p.scale >= fx::kBurstScaleLo && p.scale <= fx::kBurstScaleHi);
    CHECK(p.variant <= 2);
  }
  CHECK(heads == 1);
  CHECK(a.size() == b.size());
  for (size_t i = 0; i < a.size() && i < b.size(); ++i)
    CHECK(a[i].vel[0] == b[i].vel[0] && a[i].vel[1] == b[i].vel[1] && a[i].scale == b[i].scale);
  for (size_t i = 0; i < a.size(); ++i)
    for (size_t j = i + 1; j < a.size(); ++j)
      CHECK(a[i].vel[0] != a[j].vel[0] || a[i].scale != a[j].scale);
  // No points, no pieces.
  fx::CorpseBurst none;
  fx::corpse_burst(none, 7, a);
  CHECK(a.empty());
}

TEST(a_pellet_tips_the_pieces_out_and_a_rocket_throws_them_away_from_its_heart) {
  const Body body;
  std::vector<fx::BurstPiece> weak, strong;
  fx::corpse_burst(burst_of(body, fx::blow_damage(fx::BloodBy::pellet, 1)), 3, weak);
  fx::CorpseBurst rocket = burst_of(body, fx::kBlastDamage);
  rocket.blast = true;
  rocket.centre[0] = 0.9;  // under the body's middle, a little to its -z side
  rocket.centre[1] = 0;
  rocket.centre[2] = -0.5;
  fx::corpse_burst(rocket, 3, strong);
  CHECK(mean_speed(weak) < 1);
  CHECK(mean_speed(strong) > 5);
  // Most of the rocket's pieces go away from its heart, and up.
  int away = 0, up = 0;
  for (const fx::BurstPiece& p : strong) {
    const double off[3] = {p.at[0] - rocket.centre[0], p.at[1] - rocket.centre[1],
                           p.at[2] - rocket.centre[2]};
    away += off[0] * p.vel[0] + off[1] * p.vel[1] + off[2] * p.vel[2] > 0 ? 1 : 0;
    up += p.vel[1] > 0 ? 1 : 0;
  }
  CHECK(away * 4 >= static_cast<int>(strong.size()) * 3);
  CHECK(up * 2 > static_cast<int>(strong.size()));
}
