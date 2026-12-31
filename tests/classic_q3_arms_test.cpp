// Tests: Quake III Arena's weapons as any rules fire them
// (games/shooters_edge/games/q3/defs/q3_arms.hpp) and its trajectories (q3_trajectory.hpp). The
// numbers a fight rests on, each small enough to work out by hand: every weapon's clock and damage
// and what haste makes of the clock; the missiles' speeds, blasts and lives; a shot starts 14 units
// ahead of the eye on whole units; the game's random numbers from a seed; a bullet lands within its
// spread; the shotgun's eleven pellets are the seed's and nothing else's; a rocket is launched at a
// whole rate, 50 ms on its way, and a grenade lofted; a grenade keeps 0.65 of its speed off a wall
// and rests on a floor once slow; an end is cut toward the shooter; and each kind of trajectory at
// a time. And the whole of it bit for bit: every recorded case (q3_arms_cases.hpp: these steps, the
// body's and the item table) against tests/golden/classic_q3_arms.txt, the table the game's own
// compiled code wrote (rewrite it with GE_GOLDEN_WRITE=1 only when the cases change, and check the
// new table against the game's code again: `make golden-q3-arms`, while the working area lasts).
//
// ge:summary Test: Quake III Arena's weapons: rows, muzzle, spreads, missiles, trajectories, golden
// ge:keywords test q3 q3-arms weapon-rows haste muzzle bullet pellets seed launch bounce rest
// ge:keywords snap-towards trajectory gravity sine linear-stop golden recorded-cases
// ge:skill classic shooter testing
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_arms_cases.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace {

using namespace ge::classic;  // NOLINT(google-build-using-namespace)
using ge::shooter::Vec3f;

constexpr const char* kGolden = "tests/golden/classic_q3_arms.txt";

bool is(Vec3f v, float x, float y, float z) { return v.x == x && v.y == y && v.z == z; }
bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }

Q3Trajectory trajectory(int32_t kind, int32_t time, int32_t duration, Vec3f base, Vec3f delta) {
  Q3Trajectory tr{};
  tr.kind = kind;
  tr.time = time;
  tr.duration = duration;
  q3_put(tr.base, base);
  q3_put(tr.delta, delta);
  return tr;
}

TEST(each_weapon_has_its_clock_and_its_damage) {
  CHECK(q3_arm(kQ3Gauntlet).refire_ms == 400 && q3_arm(kQ3Gauntlet).damage == 50);
  CHECK(q3_arm(kQ3Machinegun).refire_ms == 100 && q3_arm(kQ3Machinegun).damage == 7);
  CHECK(q3_arm(kQ3Machinegun).damage_team == 5);  // weaker in team deathmatch
  CHECK(q3_arm(kQ3Shotgun).refire_ms == 1000 && q3_arm(kQ3Shotgun).damage == 10);
  CHECK(q3_arm(kQ3GrenadeLauncher).refire_ms == 800 && q3_arm(kQ3RocketLauncher).refire_ms == 800);
  CHECK(q3_arm(kQ3LightningGun).refire_ms == 50 && q3_arm(kQ3LightningGun).damage == 8);
  CHECK(q3_arm(kQ3Railgun).refire_ms == 1500 && q3_arm(kQ3Railgun).damage == 100);
  CHECK(q3_arm(kQ3PlasmaGun).refire_ms == 100 && q3_arm(kQ3PlasmaGun).damage == 20);
  CHECK(q3_arm(kQ3Bfg).refire_ms == 200 && q3_arm(kQ3Bfg).damage == 100);
  CHECK(q3_arm(kQ3Shotgun).shot == Q3Shot::pellets && q3_arm(kQ3Railgun).shot == Q3Shot::rail);
  CHECK(q3_arm(kQ3Railgun).means == kQ3MeansRailgun && kQ3MeansGrapple == 23);
  // A number that is no weapon has the empty row.
  CHECK(q3_arm(0).refire_ms == 0 && q3_arm(99).shot == Q3Shot::none && q3_arm(-1).damage == 0);
}

TEST(haste_divides_a_weapons_clock_by_1_3_cut_to_whole_ms) {
  CHECK(q3_refire_ms(kQ3RocketLauncher) == 800);
  CHECK(q3_refire_ms(kQ3RocketLauncher, true) == 615);       // 615.38
  CHECK(q3_refire_ms(kQ3Machinegun, true) == 76);            // 76.9
  CHECK(q3_refire_ms(kQ3Railgun, true) == 1153);             // 1153.8
  CHECK(q3_refire_ms(kQ3LightningGun, true) == 38);          // 38.46
  CHECK(q3_refire_ms(0) == 400 && q3_refire_ms(99) == 400);  // no weapon: the gauntlet's clock
}

TEST(each_missile_has_its_speed_its_blast_and_its_life) {
  const Q3Missile rocket = q3_missile(kQ3RocketLauncher);
  CHECK(rocket.speed == 900 && rocket.damage == 100 && rocket.blast == 100 && rocket.radius == 120);
  CHECK(rocket.life_ms == 15000 && !rocket.falls && !rocket.bounces);
  CHECK(rocket.means == kQ3MeansRocket && rocket.blast_means == kQ3MeansRocketSplash);
  const Q3Missile grenade = q3_missile(kQ3GrenadeLauncher);
  CHECK(grenade.speed == 700 && grenade.damage == 100 && grenade.radius == 150);
  CHECK(grenade.life_ms == 2500 && grenade.falls && grenade.bounces);
  const Q3Missile plasma = q3_missile(kQ3PlasmaGun);
  CHECK(plasma.speed == 2000 && plasma.damage == 20 && plasma.blast == 15 && plasma.radius == 20);
  const Q3Missile bfg = q3_missile(kQ3Bfg);
  CHECK(bfg.speed == 2000 && bfg.damage == 100 && bfg.blast == 100 && bfg.radius == 120);
  CHECK(q3_missile(kQ3Railgun).speed == 0);  // launches none
}

TEST(a_shot_starts_14_ahead_of_the_eye_on_whole_units) {
  // 10.7 + 14 = 24.7, cut toward zero; so is -3.2; the eye is 26 up.
  CHECK(is(q3_muzzle({10.7f, -3.2f, 100}, 26, {1, 0, 0}), 24, -3, 126));
  CHECK(is(q3_muzzle({0, 0, 0}, 12, {0, 0, -1}), 0, 0, -2));  // ducked, straight down
}

TEST(the_games_random_numbers_come_from_the_seed) {
  Q3Rand rand{0};
  CHECK(rand.next() == 1);     // 69069 × 0 + 1
  CHECK(rand.next() == 3534);  // 69070, its low 15 bits
  Q3Rand a{1234}, b{1234};
  for (int i = 0; i < 100; ++i) {
    const float u = a.unit();
    CHECK(u >= 0 && u <= 1 && u == b.unit());
  }
  for (int i = 0; i < 100; ++i) {
    const float s = a.spread();
    CHECK(s >= -1 && s <= 1);
  }
}

TEST(a_bullet_lands_within_its_spread_of_the_aim) {
  const ge::shooter::ViewAxes aim{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
  Q3Rand rand{77};
  bool off_centre = false;
  for (int i = 0; i < 200; ++i) {
    const Vec3f end = q3_bullet_end({0, 0, 0}, aim, kQ3BulletSpread, rand);
    CHECK(end.x == kQ3LineReach);
    // 200 × 16 at the line's end, each way.
    CHECK(std::fabs(end.y) <= 3200 && std::fabs(end.z) <= 3200);
    off_centre = off_centre || end.y != 0 || end.z != 0;
  }
  CHECK(off_centre);
  Q3Rand none{77};
  CHECK(is(q3_bullet_end({5, 6, 7}, aim, 0, none), kQ3LineReach + 5, 6, 7));  // no spread: the aim
}

TEST(the_shotguns_eleven_pellets_are_the_seeds) {
  const Vec3f aim = q3_shot_event_aim({1, 0, 0});
  CHECK(is(aim, 4096, 0, 0));
  const auto ends = q3_pellet_ends({0, 0, 0}, aim, 42);
  CHECK(ends.size() == 11);
  CHECK(ends == q3_pellet_ends({0, 0, 0}, aim, 42));  // the server's hits are the client's marks
  CHECK(ends != q3_pellet_ends({0, 0, 0}, aim, 43));
  for (const Vec3f& end : ends) {
    CHECK(near(end.x, kQ3LineReach, 1));
    // 700 × 16 at the line's end, each way.
    CHECK(std::fabs(end.y) <= 11200 && std::fabs(end.z) <= 11200);
  }
  // The aim is carried as whole units of a long vector, so it turns a little with nothing else.
  CHECK(is(q3_shot_event_aim({0.70710677f, 0.70710677f, 0}), 2896, 2896, 0));
}

TEST(a_rocket_is_launched_at_a_whole_rate_50_ms_on_its_way) {
  const Q3Trajectory tr = q3_launch(kQ3RocketLauncher, {10, 20, 30}, {1, 0, 0}, 1000);
  CHECK(tr.kind == kQ3TrLinear && tr.time == 950 && tr.duration == 0);
  CHECK(is(q3_vec(tr.base), 10, 20, 30) && is(q3_vec(tr.delta), 900, 0, 0));
  CHECK(is(q3_at(tr, 1000), 55, 20, 30));  // 45 units out as it appears
  // An aim of any length is taken by its direction; the rate is cut to whole units.
  const Q3Trajectory skew = q3_launch(kQ3RocketLauncher, {0, 0, 0}, {3, 4, 0}, 0);
  CHECK(is(q3_vec(skew.delta), 540, 720, 0));
  CHECK(q3_launch(kQ3PlasmaGun, {0, 0, 0}, {0, 1, 0}, 0).delta[1] == 2000);
  CHECK(q3_launch(kQ3Railgun, {1, 2, 3}, {0, 1, 0}, 500).kind == kQ3TrStationary);
}

TEST(a_grenade_is_lofted_and_falls) {
  // The aim's z raised by 0.2: (1, 0, 0.2) / 1.0198 × 700 = (686.4, 0, 137.3), cut.
  const Q3Trajectory tr = q3_launch(kQ3GrenadeLauncher, {0, 0, 0}, {1, 0, 0}, 1000);
  CHECK(tr.kind == kQ3TrGravity && tr.time == 950);
  CHECK(is(q3_vec(tr.delta), 686, 0, 137));
  // A second on: 686 along, 137 − 400 up.
  CHECK(near(q3_at(tr, 1950).x, 686) && near(q3_at(tr, 1950).z, -263));
  CHECK(near(q3_rate_at(tr, 1950).z, 137 - 800));
}

TEST(a_grenade_keeps_0_65_of_its_speed_off_a_wall_and_rests_on_a_floor_once_slow) {
  const Vec3f floor{0, 0, 1};
  // Hit at the moment it was launched, so its rate is its launch rate.
  const Q3Trajectory fast = trajectory(kQ3TrGravity, 1000, 0, {0, 0, 50}, {100, 0, -200});
  const Q3Trajectory up = q3_bounce(fast, 1000, 1010, {5, 0, 0.125f}, floor, true);
  CHECK(up.kind == kQ3TrGravity && up.time == 1010);
  CHECK(is(q3_vec(up.delta), 65, 0, 130));   // turned in the floor, × 0.65
  CHECK(is(q3_vec(up.base), 5, 0, 1.125f));  // a unit off the floor
  const Q3Trajectory slow = trajectory(kQ3TrGravity, 1000, 0, {0, 0, 50}, {10, 0, -20});
  const Q3Trajectory rest = q3_bounce(slow, 1000, 1010, {5, 0, 0.125f}, floor, true);
  CHECK(rest.kind == kQ3TrStationary && rest.time == 0);
  CHECK(is(q3_vec(rest.base), 5, 0, 0.125f) && is(q3_vec(rest.delta), 0, 0, 0));
  // A wall is nothing to rest on, however slow.
  CHECK(q3_bounce(slow, 1000, 1010, {5, 0, 9}, {1, 0, 0}, true).kind == kQ3TrGravity);
  // What keeps all its speed only turns.
  const Q3Trajectory whole = q3_bounce(fast, 1000, 1010, {5, 0, 0.125f}, floor, false);
  CHECK(is(q3_vec(whole.delta), 100, 0, 200));
  // The moment within the frame: 40% of the way from 1000 to 1050.
  CHECK(q3_hit_ms(1000, 1050, 0.4f) == 1020);
}

TEST(an_end_is_cut_to_whole_units_toward_the_shooter) {
  // x: the shooter is below, down to 10. y: the shooter is above −10.5, up to −9 (cut toward
  // zero, plus one). z: already whole, and still a unit toward the shooter above.
  CHECK(is(q3_snap_towards({10.5f, -10.5f, 3.0f}, {0, 0, 5}), 10, -9, 4));
  CHECK(is(q3_snap_towards({10.5f, -10.5f, 3.0f}, {20, -20, 3}), 11, -10, 3));
}

TEST(a_trajectory_is_a_place_and_a_rate_at_a_time) {
  const Vec3f base{1, 2, 3}, delta{100, 0, 400};
  CHECK(is(q3_at(trajectory(kQ3TrStationary, 0, 0, base, delta), 5000), 1, 2, 3));
  CHECK(is(q3_rate_at(trajectory(kQ3TrInterpolate, 0, 0, base, delta), 5000), 0, 0, 0));
  const Q3Trajectory line = trajectory(kQ3TrLinear, 1000, 0, base, delta);
  CHECK(is(q3_at(line, 1500), 51, 2, 203) && is(q3_rate_at(line, 1500), 100, 0, 400));
  // Gravity: 800 units a second squared, so after a second 400 up has all been lost.
  const Q3Trajectory fall = trajectory(kQ3TrGravity, 1000, 0, {0, 0, 0}, delta);
  CHECK(near(q3_at(fall, 2000).x, 100) && near(q3_at(fall, 2000).z, 0));
  CHECK(near(q3_rate_at(fall, 2000).z, -400) && q3_rate_at(fall, 2000).x == 100);
  // A linear stop runs for its duration, then rests there; before its start it rests at base.
  const Q3Trajectory stop = trajectory(kQ3TrLinearStop, 1000, 2000, {0, 0, 0}, {10, 0, 0});
  CHECK(near(q3_at(stop, 2000).x, 10) && near(q3_at(stop, 9000).x, 20) && q3_at(stop, 0).x == 0);
  CHECK(q3_rate_at(stop, 2000).x == 10 && q3_rate_at(stop, 3001).x == 0);
  // A sine swings its delta each way, one turn a duration: the top at a quarter turn.
  const Q3Trajectory swing = trajectory(kQ3TrSine, 0, 1000, {0, 0, 0}, {0, 0, 10});
  CHECK(near(q3_at(swing, 250).z, 10) && near(q3_at(swing, 750).z, -10));
  CHECK(near(q3_at(swing, 500).z, 0) && near(q3_rate_at(swing, 0).z, 5));
}

TEST(every_recorded_case_holds_golden) {
  const std::vector<std::string> lines = q3_arms_recording();
  if (std::getenv("GE_GOLDEN_WRITE") != nullptr) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# Quake III Arena's weapons and items over the recorded cases "
           "(games/shooters_edge/games/q3/defs/q3_arms_cases):\n"
           "# the kind, its number, the answer, the answer's whole numbers, its floats in hex, an\n"
           "# item row's strings, and the hash of the player state the case left.\n";
    for (const std::string& l : lines) out << l << "\n";
    return;
  }
  std::ifstream in(ge::test::root_path(kGolden));
  CHECK_MSG(in.good(), std::string("no ") + kGolden);
  std::vector<std::string> golden;
  for (std::string l; std::getline(in, l);)
    if (!l.empty() && l[0] != '#') golden.push_back(l);
  CHECK_MSG(golden.size() == lines.size(),
            "lines: " + std::to_string(lines.size()) + " golden: " + std::to_string(golden.size()));
  int shown = 0;
  for (size_t i = 0; i < lines.size() && i < golden.size() && shown < 5; ++i) {
    if (lines[i] == golden[i]) continue;
    ++shown;
    CHECK_MSG(false, "line " + std::to_string(i + 1) + "\n  ours   " + lines[i] + "\n  golden " +
                         golden[i]);
  }
}

}  // namespace
