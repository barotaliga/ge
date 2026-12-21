// THE WARM-UP SHOW (bot/brain/warmup.hpp) on a made map: a bare player goes for his items first,
// then runs laps; with the launcher he goes to a rocket jump's takeoff and then its landing; a foe
// or the match's start takes the way back at once; hops are flown facing back, the flight unturned.
//
// ge:summary Tests: the warm-up show: arming first, laps, the map's rocket jump, back hops, and the
// ge:summary way let go when a foe comes or the match is on
// ge:keywords test warmup warm-up show laps rocket-jump back-hop standby objective
// ge:skill bots testing
#include <cmath>

#include "bot/brain/fighter.hpp"
#include "bot/brain/warmup.hpp"
#include "check.hpp"

namespace br = sebot::brain;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// Four nodes: the start, a floor 1000 off, a takeoff 200 off and its ledge 160 up.
struct Stage {
  sb::NavGraph g;
  sb::Fighter f;
  br::WarmupShow w;

  Stage() {
    const sh::Vec3f at[] = {{0, 0, 0}, {1000, 0, 0}, {200, 0, 0}, {300, 0, 160}};
    for (int32_t n = 0; n < 4; n++) {
      sb::NavNode node;
      node.origin = at[n];
      node.first_link = n;
      node.links = 1;
      g.nodes.push_back(node);
      sb::NavLink l;
      l.to = (n + 1) % 4;
      l.kind = n == 2 ? sb::NavKind::rocket : sb::NavKind::walk;
      g.links.push_back(l);
    }
    f.bot.pilot.pilot.g = &g;
    f.mode = sb::FightMode::roam;
    f.reach.reset(g.nodes.size());
    for (int32_t n = 0; n < 4; n++) f.reach.reach(n, n, n == 0 ? -1 : n - 1);
    f.reach_at = 0;
  }
};

}  // namespace

TEST(a_bare_player_arms_first_then_runs_a_lap_and_lets_go_when_the_match_is_on) {
  Stage s;
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, true, 10);
  CHECK(s.f.objective == -1);  // no launcher: his items first
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, true, 40);
  CHECK(s.f.objective == 1);  // long enough: the one floor far enough for a lap
  br::warmup_plan(s.w, s.f, {990, 0, 0}, 100, true, 44);
  CHECK(s.w.laps == 1);
  CHECK(s.f.objective != 1);  // there: another
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, true, 46);
  CHECK(s.f.objective >= 0);
  s.f.mode = sb::FightMode::fight;
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, true, 47);
  CHECK(s.f.objective == -1);
  s.f.mode = sb::FightMode::roam;
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, true, 48);
  CHECK(s.f.objective >= 0);
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, false, 49);
  CHECK(s.f.objective == -1);
  s.f.objective = 3;  // someone else's: not the show's to clear
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, false, 50);
  CHECK(s.f.objective == 3);
}

TEST(with_the_launcher_he_goes_to_the_takeoff_then_the_landing) {
  Stage s;
  s.f.bot.pilot.pilot.set.jumper.rockets = true;
  br::warmup_plan(s.w, s.f, {0, 0, 0}, 100, true, 10);
  CHECK(s.f.objective == 2);
  br::warmup_plan(s.w, s.f, {195, 0, 0}, 100, true, 12);
  CHECK(s.f.objective == 3);
  br::warmup_plan(s.w, s.f, {300, 0, 160}, 60, true, 14);
  CHECK(s.f.objective == -1);  // hurt by the blast: his health first
}

TEST(some_hops_are_flown_facing_back_on_the_same_way) {
  Stage s;
  s.w.on = true;
  sb::Pilot& p = s.f.bot.pilot.pilot;
  float most = 0;
  for (int hop = 0; hop < 40; hop++) {
    for (int k = 0; k < 60; k++) {
      p.mode = k < 50 ? sb::PilotMode::hop : sb::PilotMode::walk;
      sh::MoveCmd c;
      c.forward = 320;
      c.angles = {0, 30, 0};
      br::warmup_command(s.w, s.f, {0, 0, 0}, false, 100, hop, 13, c);
      const float turned = std::fabs(std::remainder(c.angles.y - 30, 360.0f));
      most = std::max(most, turned);
      // The wish in the world: still along 30 degrees.
      const float yaw = c.angles.y * 3.14159265f / 180;
      const float x = std::cos(yaw) * c.forward + std::sin(yaw) * c.side;
      const float y = std::sin(yaw) * c.forward - std::cos(yaw) * c.side;
      CHECK(std::fabs(std::remainder(std::atan2(y, x) * 180 / 3.14159265f - 30, 360.0f)) < 2);
    }
  }
  CHECK(most > 179);
  CHECK(s.w.back_hops > 4 && s.w.back_hops < 25);
  // A shot has his own view.
  s.w.swing = 180;
  sh::MoveCmd c;
  c.angles = {0, 30, 0};
  c.buttons = sh::kButtonAttack;
  br::warmup_command(s.w, s.f, {0, 0, 0}, false, 100, 99, 13, c);
  CHECK(c.angles.y == 30);
}
