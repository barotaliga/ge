// What a multiplayer player of Return to Castle Wolfenstein throws and launches
// (rtcw_match_missiles.hpp): how it leaves the hand, how it bursts, whom it shakes, and dynamite
// nobody arms.
//
// ge:summary Test: Return to Castle Wolfenstein's multiplayer grenades, rockets and dynamite
// ge:keywords test rtcw match grenade dynamite panzerfaust throw rocket shake blast
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

// A soldier of the Axis alone on a wide floor.
struct Range {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;

  Range() {
    br::BrushWorld world;
    world.models.emplace_back();
    const float corner[3] = {-3000, -3000, -64}, far[3] = {3000, 3000, 0};
    world.models.front().push_back(br::box_brush(corner, far));
    std::string fault;
    std::vector<uint8_t> file;
    CHECK_MSG(br::write_brush_world(world, &file, &fault, br::Family::v46), fault);
    CHECK_MSG(br::read_bsp(file, &map, &fault), fault);
    tracer = std::make_unique<br::BrushTracer>(map);
    rules->set.release = gc::RtcwRelease::kMulti;
    rules->set.game_type = gc::kRtcwGameObjective;
    rules->set.max_clients = 2;
    const std::string_view kText =
        "{\n\"classname\" \"worldspawn\"\n}\n{\n\"classname\" \"team_CTF_redspawn\"\n"
        "\"spawnflags\" \"3\"\n\"origin\" \"0 0 24\"\n}\n";
    CHECK(
        sv::rtcw_rules_start(*rules, std::string(kText), sv::rtcw_brush_collide(*tracer), now, 3));
    CHECK(sv::rtcw_rules_connect(*rules, 0, "\\name\\Otto", true).empty());
    sv::rtcw_rules_begin(*rules, 0);
    sv::rtcw_rules_typed(*rules, 0, {"team", "r", "0", "0", "0", "0", "0"});
    me().powerups[gc::kRtcwPowerInvulnerable] = 0;
  }

  gc::RtcwPlayerState& me() { return rules->game.clients[0]; }
  bool launch(int32_t weapon, float pitch) {
    me().weapon = weapon;
    me().view_angles[0] = pitch;
    me().view_angles[1] = 0;
    rules->out.clear();
    return sv::rtcw_match_launch(*rules, 0);
  }
  const sv::RtcwEnt& flying() const {
    return rules->game.ents[size_t(rules->missiles.back().entity)];
  }
  float speed() const {
    const float(&d)[3] = flying().s.pos.delta;
    return std::hypot(d[0], d[1], d[2]);
  }
  void frames(int32_t ms) {
    for (const int32_t until = now + ms; now < until;) sv::rtcw_rules_frame(*rules, now += 50);
  }
  bool told(std::string_view start) const {
    for (const sv::RtcwClientText& t : rules->out)
      if (t.client == 0 && t.text.starts_with(start)) return true;
    return false;
  }
};

}  // namespace

TEST(a_grenade_goes_harder_the_higher_it_is_thrown) {
  Range f;
  CHECK(f.launch(gc::kRtcwMpWeaponGrenadeLauncher, 0));
  CHECK(std::fabs(f.speed() - 900 * 0.5f * 1.3f) < 3);
  CHECK(f.flying().s.pos.delta[2] > 200);  // lofted off a level aim
  CHECK(f.flying().s.pos.base[1] == -20);
  CHECK(f.launch(gc::kRtcwMpWeaponGrenadePineapple, -50));
  CHECK(std::fabs(f.speed() - 900) < 3);
  CHECK(!f.launch(gc::kRtcwMpWeaponKnife, 0));
}

TEST(a_grenade_burns_on_what_was_left_in_the_hand_and_shakes_who_is_near) {
  Range f;
  f.me().stats[gc::kRtcwStatHealth] = 100;
  f.me().grenade_time_left = 1000;
  f.launch(gc::kRtcwMpWeaponGrenadeLauncher, 0);
  CHECK(f.me().grenade_time_left == 0);
  f.frames(900);
  CHECK(!f.told("shake"));
  f.frames(150);
  CHECK(f.told("shake 0."));
}

TEST(a_live_grenade_slips_out_of_a_dying_hand) {
  Range f;
  const auto dies_with = [&](int32_t weapon) {
    f.me().weapon = weapon;
    f.me().grenade_time_left = 800;
    sv::rtcw_match_drop_live(*f.rules, 0);
  };
  dies_with(gc::kRtcwMpWeaponDynamite);
  dies_with(gc::kRtcwMpWeaponKnife);
  CHECK(f.rules->missiles.empty());
  dies_with(gc::kRtcwMpWeaponGrenadeLauncher);
  CHECK(f.rules->missiles.size() == 1 && f.rules->missiles[0].bursts_ms == f.now + 800);
  const float body = f.rules->game.ents[0].r.origin.z;
  CHECK(f.flying().s.pos.base[2] == body + 40 && f.speed() < 280);
  CHECK(f.me().grenade_time_left == 0);
}

// The one whose burst kills him is still at work while the other falls: no room was left for it.
TEST(a_live_grenade_falls_as_another_bursts) {
  Range f;
  f.me().stats[gc::kRtcwStatHealth] = 1;
  for (const float pitch : {80.0f, -80.0f}) f.launch(gc::kRtcwMpWeaponGrenadeLauncher, pitch);
  f.rules->missiles.shrink_to_fit();
  f.rules->missiles[0].bursts_ms = f.now;
  f.me().grenade_time_left = 3000;
  f.frames(50);
  CHECK(f.me().stats[gc::kRtcwStatHealth] <= 0);
  CHECK(f.rules->missiles.size() == 3);
  CHECK(f.rules->missiles[0].burst_at >= 0 && f.rules->missiles[2].burst_at < 0);
}

TEST(a_rocket_flies_straight_and_kicks) {
  Range f;
  f.launch(gc::kRtcwMpWeaponPanzerfaust, 0);
  CHECK(std::fabs(f.speed() - 2500) < 1);
  CHECK(f.flying().s.pos.base[1] == -10);
  CHECK(f.me().velocity[0] == -64);
  CHECK(f.me().class_weapon_time == f.now);
}

TEST(ones_own_blast_lifts_one_little) {
  Range f;
  const auto blow = [&](int32_t cause) {
    f.me().stats[gc::kRtcwStatHealth] = 400;
    f.me().velocity[2] = 0;
    sv::rtcw_harm(*f.rules, {.target = 0,
                             .attacker = 0,
                             .way = {0, 0, 1},
                             .damage = 40,
                             .cause = cause,
                             .blast = true});
    return f.me().velocity[2];
  };
  CHECK(blow(gc::kRtcwDeathRocketSplash) == 50);
  CHECK(blow(gc::kRtcwMpDeathTriggerHurt) == 200);
}

TEST(dynamite_nobody_arms_sinks_away) {
  Range f;
  f.launch(gc::kRtcwMpWeaponDynamite, 40);
  CHECK(f.told("cp \"Dynamite is set"));
  CHECK(f.flying().s.team == sv::kRtcwTeamAxis + 4);
  f.frames(14000);
  CHECK(f.rules->missiles.size() == 1);
  const float lay = f.flying().s.pos.base[2];
  f.frames(2000);
  CHECK(f.flying().s.pos.base[2] < lay - 5);
  f.frames(1000);
  CHECK(f.rules->missiles.empty());
  CHECK(f.me().stats[gc::kRtcwStatHealth] >= 100);
  CHECK(!f.told("shake"));
}
