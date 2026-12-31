// Tests: Return to Castle Wolfenstein's characters in company (rtcw_campaign_company.hpp) and
// waiting beside doors (rtcw_campaign_doorway.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's followers, their orders and doorways
// ge:keywords rtcw campaign leader follower order activate doorway ai_marker campaign-frame
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_doorway.hpp"

namespace {

using namespace rtcw_crowd;
using Func = sv::RtcwCastFunc;

// `count` partisans in a row 100 apart, and two places to wait beside the door of `gate`.
std::vector<sv::RtcwSpawnPairs> partisans(int count) {
  std::vector<sv::RtcwSpawnPairs> blocks = {
      {{"classname", "worldspawn"}},
      {{"classname", "info_player_start"}, {"origin", "100 0 0"}},
      {{"classname", "ai_marker"}, {"target", "gate"}, {"origin", "-200 0 0"}},
      {{"classname", "ai_marker"}, {"target", "GATE"}, {"origin", "-300 0 0"}}};
  for (int i = 0; i < count; ++i) {
    std::string name = "p", origin = "0 ";
    name += std::to_string(i + 1);
    origin += std::to_string(100 * i) + " 0";
    blocks.push_back({{"classname", "ai_partisan"}, {"ainame", name}, {"origin", origin}});
  }
  return blocks;
}

void order(Crowd& w, int32_t slot) { sv::rtcw_campaign_used(w.game, w.c, slot, 0); }

int32_t marker_at(const Crowd& w, float x) {
  for (const sv::RtcwSpEntity& e : w.level.entities)
    if (e.class_name == "ai_marker" && e.origin[0] == x) return e.number;
  return -1;
}

constexpr int32_t kDoor = 900;

void door_moves(Crowd& w, bool moves) {
  w.game.ents[kDoor].s.pos.kind = moves ? gc::kRtcwTrLinear : gc::kRtcwTrStationary;
}
void at_door(Crowd& w, int32_t slot, sv::RtcwDoorAhead ahead) {
  ahead.door = kDoor;
  ahead.area = "gate";
  sv::rtcw_campaign_at_door(w.game, w.c, slot, ahead);
}

}  // namespace

TEST(follows_and_stays_as_told) {
  Crowd w(partisans(1), "", {100, 0, 0});
  CHECK(w.c.company[1].leader == -1);
  w.game.anims.sounds.clear();
  order(w, 1);
  CHECK(w.c.company[1].leader == 0 && w.game.anims.sounds.size() == 1);
  order(w, 1);  // not twice in a second
  CHECK(w.c.company[1].leader == 0);
  w.run(100);
  CHECK(w.c.thinks[1].func == Func::kIdle);  // near enough
  w.place(0, {600, 0, 0});
  w.run(100);
  CHECK(w.c.thinks[1].func == Func::kChase && w.c.thinks[1].follow == 0);
  w.place(0, {200, 0, 0});  // there, with something between them
  w.run(50);
  CHECK(w.c.thinks[1].func == Func::kIdle);

  w.run(1000);
  order(w, 1);
  CHECK(w.c.company[1].leader == -1);
  w.run(100);
  CHECK(w.c.thinks[1].func == Func::kChaseIdle && w.c.thinks[1].follow == sv::kRtcwFollowsPlace);
  w.place(1, {0, 300, 0});  // driven off, it goes back
  w.run(50);
  CHECK(w.c.thinks[1].func == Func::kChase);
}

TEST(lets_go_of_a_dead_leader) {
  Crowd w(partisans(1), "", {100, 0, 0});
  order(w, 1);
  w.game.clients[0].stats[gc::kRtcwStatHealth] = 0;
  w.run(50);
  CHECK(w.c.company[1].leader == -1);
}

TEST(no_more_than_three_follow) {
  Crowd w(partisans(4), "", {100, 0, 0});
  w.run(500);  // the last ones join
  for (int32_t s = 1; s <= 4; ++s) order(w, s);
  CHECK(w.c.company[3].leader == 0 && w.c.company[4].leader == -1);
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 0;
  w.run(1100);
  order(w, 4);
  CHECK(w.c.company[4].leader == 0);
}

TEST(a_script_denies_an_order) {
  Crowd w(partisans(2), "p1\n{\nactivate player\n{\ndeny\n}\n}\n", {100, 0, 0});
  order(w, 1);
  order(w, 2);
  CHECK(w.c.company[1].leader == -1 && w.c.company[2].leader == 0);
}

TEST(an_enemy_takes_no_orders) {
  std::vector<sv::RtcwSpawnPairs> blocks = partisans(0);
  blocks.push_back({{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}});
  Crowd w(blocks, "", {-900, 0, 0});
  order(w, 1);
  CHECK(w.c.company[1].leader == -1 && w.c.company[1].asked_at == sv::kRtcwNever);
}

TEST(waits_beside_a_door_until_it_rests) {
  Crowd w(partisans(1), "", {100, 0, 0});
  door_moves(w, true);
  at_door(w, 1, {.user = 0});
  CHECK(w.c.uses.size() == 1 && w.c.uses[0].entity == kDoor && w.c.uses[0].user == 1);
  CHECK(w.c.doorways[1].marker == marker_at(w, -200));
  w.place(1, {-200, 0, 0});
  w.run(500);
  CHECK(w.c.thinks[1].func == Func::kDoorway && w.c.doorways[1].resume == Func::kIdle);
  door_moves(w, false);
  w.run(50);
  CHECK(w.c.thinks[1].func == Func::kIdle);
}

TEST(each_waits_at_a_place_of_its_own) {
  Crowd w(partisans(3), "", {100, 0, 0});
  w.run(500);
  door_moves(w, true);
  at_door(w, 1, {.user = 0});
  w.run(50);
  at_door(w, 2, {.user = 0});  // the first place is taken
  CHECK(w.c.doorways[2].marker == marker_at(w, -300));
  w.run(50);  // the first has no way there, and gives its place up
  CHECK(w.c.thinks[1].func == Func::kIdle && w.c.thinks[2].func == Func::kDoorway);
  at_door(w, 3, {.user = 0});
  CHECK(w.c.doorways[3].marker == marker_at(w, -200));
}

TEST(does_not_wait_for_a_door_that_opens_for_it) {
  Crowd w(partisans(1), "", {100, 0, 0});
  at_door(w, 1, {.ready = true});
  at_door(w, 1, {.user = 1});
  CHECK(w.c.doorways[1].marker == -1 && w.c.uses.size() == 2);
  w.game.clients[1].velocity[0] = -100;  // walking away
  w.game.ents[kDoor].r.origin = {500, 0, 0};
  at_door(w, 1, {.user = 0});
  CHECK(w.c.doorways[1].marker == -1);
  w.game.clients[1].velocity[0] = 100;
  at_door(w, 1, {.ready = true, .left_alone = true});  // it was blocked just now
  CHECK(w.c.doorways[1].marker >= 0);
}
