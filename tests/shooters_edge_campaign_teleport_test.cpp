// Tests: teleporters in our campaign rules
// (games/shooters_edge/games/q1/server/rules_campaign_bosses.cpp and rules_common_map_movers.cpp),
// on the campaign host. A named teleporter keeps what waits in it until it is used, then sends even
// a monster standing still; a monster arrives with the speed it left with. What stands at the exit
// dies; a monster that comes out on a player bursts itself and the player lives; two monsters sent
// to one place at once kill each other; the exit holds for 0.2 s. All as observed in Quake (e1m6's
// flyers, e1m7's pairs).
//
// ge:summary Tests: monsters sent through teleporters in our campaign, and who dies at the exit
// ge:keywords test campaign teleport telefrag trigger_teleport monster-closet teleport_arrived
// ge:skill quakec shooter testing
#include <string>

#include "check.hpp"
#include "shooters_edge_campaign_fixture.hpp"

using namespace campfix;

namespace {

bool closet_bounds(void*, const std::string&, sh::Vec3f& mins, sh::Vec3f& maxs) {
  mins = {-160, 140, -20};
  maxs = {-40, 260, 60};
  return true;
}

std::string soldier(const std::string& at) {
  return "{\n\"classname\" \"monster_army\"\n\"origin\" \"" + at + "\"\n}\n";
}

// The closet, named, its exit at `at`. A barrel far off has the brush model file loaded.
std::string closet(const std::string& at) {
  return R"({
"classname" "misc_explobox"
"origin" "300 -300 0"
}
{
"classname" "trigger_teleport"
"model" "maps/b_explob.bsp"
"target" "out"
"targetname" "ambush"
}
{
"classname" "info_teleport_destination"
"targetname" "out"
"origin" ")" +
         at + "\"\n}\n";
}

void run(Game& g, int frames) {
  for (int i = 0; i < frames; i++) CHECK_MSG(g.frame(0), g.error);
}

float health(Game& g, int e) { return g.field(e, g.f().health); }

}  // namespace

TEST(a_named_teleporter_keeps_its_monster_until_it_is_used) {
  Game g(soldier("-100 200 24") + closet("200 -200 -3"), {}, &closet_bounds);
  const int m = g.find("monster_army");
  run(g, kFrames);
  CHECK(g.ed(m).origin.y > 150);  // it waits
  CHECK(g.call("teleport_use", {}, g.find("trigger_teleport")));
  run(g, 14);
  CHECK(g.ed(m).origin.x > 180 && g.ed(m).origin.x < 220);
  CHECK(g.ed(m).origin.y < -180);
  CHECK(health(g, m) == 30);
  CHECK_MSG(g.s().q.faults == 0, g.s().q.last_fault);
}

TEST(what_stands_at_the_exit_dies_under_the_monster_that_arrives) {
  Game g(soldier("-100 200 24") + soldier("200 -200 24") + closet("200 -200 -3"), {},
         &closet_bounds);
  const int waits = g.find("monster_army");
  const int stands = g.find("monster_army", waits);
  run(g, kFrames / 2);
  CHECK(g.call("teleport_use", {}, g.find("trigger_teleport")));
  run(g, 14);
  CHECK(health(g, stands) <= 0);
  CHECK(health(g, waits) == 30);
}

TEST(a_monster_that_arrives_on_a_player_bursts_and_the_player_lives) {
  Game g(soldier("-100 200 24") + closet("-416 0 -3"), {}, &closet_bounds);
  const int m = g.find("monster_army");
  run(g, kFrames / 2);
  CHECK(g.call("teleport_use", {}, g.find("trigger_teleport")));
  run(g, 14);
  CHECK(health(g, m) <= 0);
  CHECK(health(g, 1) == 100);
}

TEST(two_monsters_sent_to_one_place_at_once_kill_each_other) {
  Game g(soldier("-130 200 24") + soldier("-70 200 24") + closet("200 -200 -3"), {},
         &closet_bounds);
  const int a = g.find("monster_army");
  const int b = g.find("monster_army", a);
  run(g, kFrames / 2);
  CHECK(health(g, a) == 30 && health(g, b) == 30);
  CHECK(g.call("teleport_use", {}, g.find("trigger_teleport")));
  run(g, 14);
  CHECK(health(g, a) <= 0);
  CHECK(health(g, b) <= 0);
  CHECK(g.global("killed_monsters") == 2);
}
