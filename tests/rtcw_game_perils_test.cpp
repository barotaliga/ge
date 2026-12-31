// Return to Castle Wolfenstein's perils on the server (games/rtcw/server/rtcw_game_perils.hpp): a
// client's flames set a character alight only after enough of them, and it burns until it falls;
// the player burns a while; lightning passes the armoured by; a long fall, water over the head and
// lava harm.
//
// ge:summary Test: Return to Castle Wolfenstein's fire, lightning, falls, drowning and lava
// ge:keywords test rtcw burning cld tesla fall-damage drowning lava
// ge:skill shooter testing
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using C = gc::RtcwCastCharacter;

// A floor and a wall across x 400, the player at the middle looking at it.
struct Yard {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();

  Yard() {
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
    r.set.map_name = "yard";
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

  // A character of `who` standing at `x`, ahead of the player.
  void stand(int slot, float x, C who) {
    sv::RtcwGameRules& r = *rules;
    ps(slot) = gc::rtcw_spawn_state({x, 0, 24.125f});
    ps(slot).client = slot;
    sv::RtcwEnt& e = ent(slot);
    e.s.type = gc::kRtcwTypePlayer;
    e.r.origin = {x, 0, 24.125f};
    for (int i = 0; i < 3; ++i) e.s.pos.base[i] = e.s.origin[i] = e.r.origin[i];
    e.r.mins = {-gc::kRtcwBoxHalf, -gc::kRtcwBoxHalf, gc::kRtcwBoxLow};
    e.r.maxs = {gc::kRtcwBoxHalf, gc::kRtcwBoxHalf, gc::kRtcwBoxHigh};
    e.r.contents = gc::kRtcwBody;
    e.r.sv_flags = sv::kRtcwSvCast;
    ge::gen3::space_link(r.space, e);
    sv::RtcwCampaignCast cast;
    cast.slot = slot;
    cast.setup.character = who;
    r.campaign.cast_in[size_t(slot)] = int32_t(r.campaign.casts.size());
    r.campaign.casts.push_back(cast);
  }
};

bool told(Yard& y, const std::vector<std::string_view>& words) {
  return sv::rtcw_peril_told(*y.rules, words);
}

// Frames of 50 ms until `done` or `most` have run; how many ran.
template <class Done>
int run(Yard& y, int most, const Done& done) {
  int n = 0;
  while (n < most && !done()) {
    sv::rtcw_perils_frame(*y.rules);
    y.rules->game.level_time += 50;
    ++n;
  }
  return n;
}

TEST(rtcw_flames_catch_a_character_and_burn_it_down) {
  Yard y;
  y.stand(1, 200, C::kSoldier);
  const int32_t whole = y.health(1);
  // Ten licks at once leave it just short of catching.
  for (int i = 0; i < 10; ++i) CHECK(told(y, {"cld", "1", "0", "5"}));
  run(y, 5, [] { return false; });
  CHECK(y.health(1) == whole);
  CHECK(y.ent(1).s.fire_end == 0);
  for (int i = 0; i < 2; ++i) CHECK(told(y, {"cld", "1", "0", "5"}));
  CHECK(y.ent(1).s.fire_end > y.rules->game.level_time);
  run(y, 1, [] { return false; });
  CHECK(y.health(1) == whole - 2);
  run(y, 400, [&] { return y.health(1) <= 0; });
  CHECK(y.health(1) <= 0);
  run(y, 1, [] { return false; });
  CHECK(y.ent(1).s.fire_end <= y.rules->game.level_time + 4000);
}

TEST(rtcw_flames_let_the_flame_proof_be) {
  Yard y;
  y.stand(1, 200, C::kVenom);
  y.rules->campaign.casts.back().setup.flags |= gc::kRtcwCastFlameProof;
  for (int i = 0; i < 40; ++i) CHECK(told(y, {"cld", "1", "0", "5"}));
  CHECK(y.ent(1).s.fire_end == 0);
}

TEST(rtcw_flames_on_the_player_die_down) {
  Yard y;
  y.stand(1, 200, C::kVenom);
  CHECK(told(y, {"cld", "0", "1", "5"}));
  CHECK(y.ps(0).fire_start == y.rules->game.level_time);
  const int32_t whole = y.health(0);
  run(y, 80, [] { return false; });
  CHECK(y.health(0) < whole);
  CHECK(y.health(0) >= whole - 20);
}

TEST(rtcw_lightning_harms_all_but_the_armoured) {
  Yard y;
  y.stand(1, 200, C::kSoldier);
  y.stand(2, 300, C::kLoper);
  const int32_t soldier = y.health(1), loper = y.health(2);
  y.rules->game.level_time = 1010;
  CHECK(told(y, {"cld", "1", "0", "4"}));
  CHECK(told(y, {"cld", "2", "0", "4"}));
  CHECK(y.health(1) == soldier - 8);
  CHECK(y.health(2) == loper);
  CHECK(y.ps(1).velocity[0] > 30 && y.ps(1).velocity[0] < 50);
  // At its own moment it is thrown, and up.
  y.rules->game.level_time = 1150;
  CHECK(told(y, {"cld", "1", "0", "4"}));
  CHECK(y.ps(1).velocity[0] > 300);
  CHECK(y.ps(1).velocity[2] > 80);
}

TEST(rtcw_the_tesla_drives_its_firer_back) {
  Yard y;
  y.ps(0).weapon = gc::kRtcwWeaponTesla;
  y.ps(0).view_angles[0] = 80;
  y.ps(0).ground_entity = gc::kRtcwEntityWorld;
  const auto shoot = [&] {
    y.ps(0).velocity[0] = 0;
    const int32_t before = y.ps(0).event_sequence;
    gc::rtcw_add_event(y.ps(0), gc::kRtcwSpEventFire);
    sv::rtcw_fire_events(*y.rules, 0, before);
    return y.ps(0).velocity[0];
  };
  CHECK(shoot() == -100);
  y.ps(0).ground_entity = gc::kRtcwEntityNone;
  CHECK(shoot() == -32);
}

TEST(rtcw_words_of_harm_that_name_nothing_are_let_be) {
  Yard y;
  const int32_t whole = y.health(0);
  CHECK(!told(y, {"cld", "0", "1022"}));
  CHECK(!told(y, {"cld", "7", "0", "1"}));
  CHECK(!told(y, {"cld", "-1", "0", "1"}));
  CHECK(!told(y, {"cld", "0", "5000", "1"}));
  CHECK(!told(y, {"cld", "0", "0", "9"}));
  CHECK(y.health(0) == whole);
  CHECK(told(y, {"cld", "0", "1022", "1"}));
  CHECK(y.health(0) < whole && y.health(0) >= whole - 5);
}

TEST(rtcw_a_long_fall_harms_and_stuns) {
  Yard y;
  const int32_t whole = y.health(0);
  const int32_t since = y.ps(0).event_sequence;
  y.ps(0).velocity[0] = 100;
  gc::rtcw_add_event(y.ps(0), 22, 0);  // a fall that harms 25
  sv::rtcw_peril_moved(*y.rules, 0, 0, 0, since);
  CHECK(y.health(0) == whole - 25);
  CHECK(y.ps(0).velocity[0] == 0);
  CHECK(y.ps(0).move_time == 250);
  const int32_t again = y.ps(0).event_sequence;
  gc::rtcw_add_event(y.ps(0), 19, 0);
  sv::rtcw_peril_moved(*y.rules, 0, 0, 0, again);
  CHECK(y.health(0) <= 0);
}

TEST(rtcw_water_drowns_past_armour_and_lava_scalds) {
  Yard y;
  y.ps(0).stats[gc::kRtcwStatArmor] = 100;
  sv::rtcw_perils_frame(*y.rules);
  const int32_t whole = y.health(0);
  const int32_t since = y.ps(0).event_sequence;
  sv::rtcw_peril_moved(*y.rules, 0, 3, gc::kRtcwWater, since);
  // 12 seconds of air, then 4 and 6.
  run(y, 240, [] { return false; });
  CHECK(y.health(0) == whole);
  run(y, 3, [] { return false; });
  CHECK(y.health(0) == whole - 4);
  run(y, 20, [] { return false; });
  CHECK(y.health(0) == whole - 10);
  CHECK(y.ps(0).stats[gc::kRtcwStatArmor] == 100);

  y.ps(0).stats[gc::kRtcwStatArmor] = 0;
  sv::rtcw_peril_moved(*y.rules, 0, 1, gc::kRtcwLava, y.ps(0).event_sequence);
  y.rules->game.level_time += 1000;
  sv::rtcw_perils_frame(*y.rules);
  CHECK(y.health(0) == whole - 40);
}

}  // namespace
