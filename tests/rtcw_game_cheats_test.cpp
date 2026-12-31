// What a player may type to make single player easier (games/rtcw/server/rtcw_game_cheats.hpp).
//
// ge:summary Tests: Return to Castle Wolfenstein's cheats: leave, marks, flight, things given
// ge:keywords test rtcw cheat god notarget noclip nofatigue give kill
// ge:skill shooter testing
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "rtcw_test_figure.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using C = gc::RtcwCastCharacter;

// A floor and a wall across x 400, the player at the middle looking at it.
struct Range {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();

  Range() {
    br::BrushWorld world;
    world.models.resize(1);
    const float ground[2][3] = {{-600, -600, -32}, {600, 600, 0}};
    const float wall[2][3] = {{400, -600, 0}, {432, 600, 512}};
    world.models[0].push_back(br::box_brush(ground[0], ground[1]));
    world.models[0].push_back(br::box_brush(wall[0], wall[1]));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.map_name = "range";
    r.set.max_clients = 8;
    CHECK_MSG(sv::rtcw_rules_start(r,
                                   "{\n\"classname\" \"worldspawn\"\n}\n"
                                   "{\n\"classname\" \"info_player_start\"\n"
                                   "\"origin\" \"0 0 24\"\n}\n",
                                   sv::rtcw_brush_collide(*tracer), 1000, 7),
              r.fault);
    CHECK(sv::rtcw_rules_connect(r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(r, 0);
    r.campaign.gathering = false;  // the level is under way
    // Down from where it appears, onto the floor.
    ps(0).origin[2] = 24.125f;
    sv::rtcw_rules_frame(r, 1000);
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  sv::RtcwEnt& ent(int slot) { return rules->game.ents[size_t(slot)]; }
  int32_t health(int slot) { return ps(slot).stats[gc::kRtcwStatHealth]; }

  // `words` typed by the player: what it is told.
  std::string type(const std::vector<std::string_view>& words) {
    rules->out.clear();
    sv::rtcw_rules_typed(*rules, 0, words);
    return rules->out.empty() ? "" : rules->out[0].text;
  }
};

}  // namespace

TEST(cheats_need_the_servers_leave) {
  Range t;
  for (const std::string_view word : {"god", "noclip", "notarget", "nofatigue", "give"})
    CHECK_MSG(t.type({word}) == "print \"Cheats are not enabled on this server.\n\"",
              std::string(word));
  CHECK(!t.rules->campaign.marks[0].unharmed);
}

TEST(nothing_hurts_a_god_and_the_dead_are_given_nothing) {
  Range t;
  t.rules->set.cheats = true;
  // Typed twice, in any case: on, then off again, and only then does a blow take health.
  const std::pair<std::string_view, std::string_view> kTyped[] = {{"god", "ON"}, {"GOD", "OFF"}};
  for (const auto& [word, state] : kTyped) {
    const std::string told = t.type({word});
    CHECK_MSG(told.find("godmode " + std::string(state)) != std::string::npos, told);
    const int32_t taken = sv::rtcw_harm(*t.rules, {.target = 0, .damage = 50});
    CHECK(state == "ON" ? taken == 0 : taken > 0);
  }
  CHECK(t.type({"kill"}).starts_with("mu_play"));
  const int32_t gone = t.health(0);
  CHECK(gone <= 0 && t.type({"give", "health"}).find("must be alive") != std::string::npos);
  CHECK(t.health(0) == gone);
}

TEST(flight_unseen_and_untiring_go_on_and_off) {
  Range t;
  t.rules->set.cheats = true;
  CHECK(t.type({"noclip"}) == "print \"noclip ON\n\"");
  CHECK(t.ps(0).move_type == gc::kRtcwMoveNoclip);
  CHECK(sv::rtcw_harm(*t.rules, {.target = 0, .damage = 50}) == 0);
  t.type({"noclip"});
  CHECK(t.ps(0).move_type == gc::kRtcwMoveNormal);
  t.type({"notarget"});
  CHECK(t.rules->campaign.marks[0].not_target);
  t.type({"nofatigue"});
  t.ps(0).sprint_time = 0;
  gc::RtcwCommand cmd;
  cmd.server_time = t.ps(0).command_time + 50;
  sv::rtcw_rules_move(*t.rules, 0, cmd);
  CHECK(t.ps(0).sprint_time >= 19000);
}

TEST(things_are_given_all_by_kind_and_by_name) {
  Range t;
  t.rules->set.cheats = true;
  gc::RtcwPlayerState& ps = t.ps(0);
  t.type({"give", "health", "30"});
  CHECK(ps.stats[gc::kRtcwStatHealth] == 130);
  t.type({"give", "all"});
  CHECK(ps.stats[gc::kRtcwStatHealth] == 100 && ps.stats[gc::kRtcwStatArmor] == 100);
  CHECK((ps.weapons[0] >> gc::kRtcwWeaponDynamite & 1) == 1);
  CHECK((ps.weapons[0] >> gc::kRtcwWeaponMonsterAttack1 & 1) == 0);
  CHECK(ps.ammo_clip[gc::kRtcwWeaponMp40] == 32 &&
        ps.ammo[gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40)] > 0);
  CHECK(ps.holdable[gc::kRtcwHoldBook3] == 10);
  CHECK(ps.stats[gc::kRtcwStatKeys] == 1 << gc::kRtcwKeyBinocs);
  ps.stats[gc::kRtcwStatArmor] = 0;
  t.type({"give", "Flak", "Jacket"});
  CHECK(ps.stats[gc::kRtcwStatArmor] > 0);
}

TEST(a_player_is_told_and_given_his_place) {
  Range t;
  CHECK(t.type({"where"}) == "print \"(0 0 24)\n\"");
  CHECK(t.type({"setviewpos", "100", "50", "24", "90"}).find("not enabled") != std::string::npos);
  t.rules->set.cheats = true;
  CHECK(t.type({"setviewpos", "100"}).find("usage") != std::string::npos);
  t.type({"setviewpos", "100", "50", "24", "90"});
  CHECK(t.ent(0).r.origin.x == 100 && t.ent(0).r.origin.z == 25 && t.ps(0).view_angles[1] == 90);
  t.type({"entitycount"});
  CHECK(t.rules->console.size() == 2);
  CHECK(t.type({"dance"}) == "print \"unknown cmd dance\n\"");
}
