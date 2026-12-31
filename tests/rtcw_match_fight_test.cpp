// A fight in Return to Castle Wolfenstein's multiplayer match on the server (rtcw_match_arms.hpp,
// rtcw_match_harm.hpp): rounds and stabs struck, teammates spared or paid for, heads found, deaths
// scored and the fallen sent to wait.
//
// ge:summary Test: Return to Castle Wolfenstein's multiplayer shots, headshots, deaths and scores
// ge:keywords test rtcw match fight damage friendly-fire headshot backstab gib death score limbo
// ge:skill shooter testing
#include <algorithm>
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
#include "shooters_edge/games/rtcw/server/rtcw_match_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr int32_t kStart = 1000, kStepMs = 50;
constexpr int32_t kByGun = 17, kByRocket = 29;

// Two of the Axis (0, 1) and one of the Allies (2) in the open.
struct Fight {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = kStart;

  Fight() {
    br::BrushWorld world;
    world.models.resize(1);
    const float low[3] = {-1000, -1000, -32}, high[3] = {1000, 1000, 0};
    world.models[0].push_back(br::box_brush(low, high));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.release = gc::RtcwRelease::kMulti;
    r.set.game_type = gc::kRtcwGameObjective;
    r.set.map_name = "field";
    r.set.max_clients = 4;
    std::string all = "{\n\"classname\" \"worldspawn\"\n}\n";
    for (const std::string side : {"red", "blue"})
      for (const char* y : {"-300", "0", "300"})
        all += "{\n\"classname\" \"team_CTF_" + side + "spawn\"\n\"spawnflags\" \"3\"\n" +
               "\"origin\" \"" + (side == "red" ? "-800 " : "800 ") + y + " 24\"\n}\n";
    CHECK_MSG(sv::rtcw_rules_start(r, all, sv::rtcw_brush_collide(*tracer), now, 7), r.fault);
    for (int slot = 0; slot < 3; ++slot) {
      CHECK(sv::rtcw_rules_connect(r, slot, "\\name\\p", true).empty());
      sv::rtcw_rules_begin(r, slot);
      sv::rtcw_rules_typed(r, slot, {"team", slot < 2 ? "r" : "b", "0", "0", "0", "0", "0"});
      ps(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
      stand(slot, float(100 * slot), 0, 0);
    }
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  int32_t& health(int slot) { return ps(slot).stats[gc::kRtcwStatHealth]; }

  void stand(int slot, float x, float y, float yaw) {
    gc::RtcwPlayerState& p = ps(slot);
    p.origin[0] = x;
    p.origin[1] = y;
    p.origin[2] = 24;
    p.view_angles[0] = p.view_angles[2] = 0;
    p.view_angles[1] = yaw;
    p.aim_spread = 0;
    p.ground_entity = gc::kRtcwEntityWorld;
    p.event_sequence = 0;
    sv::rtcw_show_player(*rules, slot, true);
  }

  int32_t strike(int target, int by, int32_t damage, int32_t cause = kByGun) {
    const sv::RtcwEnt& e = rules->game.ents[size_t(target)];
    return sv::rtcw_match_harm(*rules, {.target = target,
                                        .attacker = by,
                                        .way = {1, 0, 0},
                                        .at = e.r.origin + ge::shooter::Vec3f{-18, 0, -10},
                                        .damage = damage,
                                        .cause = cause,
                                        .blast = cause == kByRocket});
  }

  void frames(int32_t ms, int jumper = -1) {
    for (const int32_t end = now + ms; now < end;) {
      now += kStepMs;
      for (int slot = 0; slot < 3; ++slot) {
        gc::RtcwCommand cmd{};
        cmd.server_time = now;
        cmd.up_move = slot == jumper ? 127 : 0;
        sv::rtcw_rules_move(*rules, slot, cmd);
      }
      sv::rtcw_rules_frame(*rules, now);
    }
  }

  bool said(int slot, int32_t event) {
    for (const int32_t e : ps(slot).events)
      if ((e & 0xff) == event) return true;
    return false;
  }
};

}  // namespace

TEST(a_blow_drives_a_body_and_counts_for_the_shooter) {
  Fight f;
  f.health(2) = 100;
  CHECK(f.strike(2, 0, 30) == 30);
  CHECK(f.health(2) == 70);
  CHECK(f.ps(2).velocity[0] == 150);
  CHECK(f.ps(2).move_time == 60);
  CHECK(f.ps(0).persistant[1] == 30);
  CHECK(f.ps(2).persistant[sv::kRtcwKeptAttacker] == 0);
  // One's own side is hurt too, and it is held against the shooter.
  CHECK(f.strike(1, 0, 30) == 30);
  CHECK(f.ps(0).persistant[1] == 0);
}

TEST(nothing_hurts_a_teammate_with_friendly_fire_off_or_a_body_just_given) {
  Fight f;
  f.rules->set.friendly_fire = false;
  CHECK(f.strike(1, 0, 30) == 0);
  CHECK(f.ps(1).velocity[0] == 0);
  CHECK(f.strike(0, 0, 30) == 30);  // but its own hand does
  f.ps(2).powerups[gc::kRtcwPowerInvulnerable] = f.now + 1000;
  CHECK(f.strike(2, 0, 30) == 0);
}

TEST(a_round_from_the_eyes_finds_the_head_and_takes_the_hat) {
  Fight f;
  f.health(2) = 200;
  f.stand(1, 0, 500, 0);
  f.ps(0).weapon = gc::kRtcwMpWeaponSniperrifle;
  sv::rtcw_match_fire(*f.rules, 0);
  CHECK(f.health(2) == 200 - 160);
  CHECK(f.said(2, sv::kRtcwSpEventHatOff));
  CHECK((f.ps(2).entity_flags & sv::kRtcwFlagHatOff) != 0);
  // The scope kicks, and the next move is thrown upward by it.
  gc::RtcwCommand cmd{};
  sv::rtcw_match_recoil(*f.rules, 0, cmd);
  CHECK(f.ps(0).view_angles[0] < -1.9f);
}

TEST(rtcw_a_rounds_own_kick_does_not_spread_that_round) {
  Fight f;
  f.stand(1, 0, 500, 0);
  f.stand(2, 0, -500, 0);
  gc::RtcwPlayerState& ps = f.ps(0);
  ps.weapon = gc::kRtcwMpWeaponLuger;
  // At rest the pistol strays 90 of its 600 at full range; after a kick it would stray more.
  constexpr float kFar = 8192, kAtRest = 600 * 0.15f;
  f.rules->aim_was[0] = 0;
  ps.aim_spread = 255;
  float most = 0;
  for (int n = 0; n < 40; ++n) sv::rtcw_match_fire(*f.rules, 0);
  for (const sv::RtcwEnt& e : f.rules->game.ents) {
    if (!e.r.linked || e.s.type < sv::kRtcwTypeEvents) continue;
    most = std::max(most, std::abs(e.r.origin.y) / std::max(1.0f, e.r.origin.x) * kFar);
  }
  CHECK_MSG(most > 0 && most <= kAtRest + 30, std::to_string(most));
}

TEST(a_round_stops_at_the_first_body) {
  Fight f;
  f.ps(0).weapon = gc::kRtcwMpWeaponSniperrifle;
  f.health(1) = 10;
  const int32_t before = f.health(2);
  sv::rtcw_match_fire(*f.rules, 0);
  CHECK(f.health(1) <= 0);
  CHECK(f.health(2) == before);
}

TEST(a_knife_in_the_back_kills) {
  Fight f;
  f.ps(0).weapon = gc::kRtcwMpWeaponKnife;
  f.health(2) = 100;
  f.stand(1, 0, 500, 0);
  f.stand(2, 40, 0, 180);
  sv::rtcw_match_fire(*f.rules, 0);
  CHECK(f.health(2) >= 86 && f.health(2) <= 90);
  CHECK(f.ps(2).velocity[0] == 0);
  f.stand(2, 40, 0, 0);
  sv::rtcw_match_fire(*f.rules, 0);
  CHECK(f.ps(2).move_type == gc::kRtcwMoveDead);
}

TEST(a_kill_scores_and_the_fallen_waits_once_it_jumps) {
  Fight f;
  f.health(2) = 20;
  f.strike(2, 0, 30);
  CHECK(f.ps(2).move_type == gc::kRtcwMoveDead);
  CHECK(f.ps(0).persistant[sv::kRtcwKeptScore] == 1);
  CHECK(f.rules->match.scores[0] == 1);
  CHECK(f.ps(2).persistant[sv::kRtcwKeptDeaths] == 1);
  CHECK(f.said(2, sv::kRtcwSpEventDeath));
  CHECK(f.said(2, sv::kRtcwMpEventSound));  // it calls for a medic
  CHECK(f.rules->game.ents[2].r.contents == gc::kRtcwCorpse);
  CHECK(f.ps(2).stats[gc::kRtcwStatDeadYaw] == 180);
  f.frames(500, 2);
  CHECK(!sv::rtcw_match_in_limbo(*f.rules, 2));                 // too soon
  CHECK(f.rules->texts[6] == "1" && f.rules->texts[7] == "0");  // each side's score, told to all
  f.frames(500);
  CHECK(!sv::rtcw_match_in_limbo(*f.rules, 2));  // it lies until it asks
  f.frames(100, 2);
  CHECK(sv::rtcw_match_in_limbo(*f.rules, 2));
}

TEST(a_teammate_killed_costs_three_and_may_complain) {
  Fight f;
  f.health(1) = 20;
  f.strike(1, 0, 30);
  CHECK(f.ps(0).persistant[sv::kRtcwKeptScore] == -3);
  bool asked = false;
  for (const sv::RtcwClientText& t : f.rules->out)
    asked = asked || (t.client == 1 && t.text == "complaint 0");
  CHECK(asked);
}

TEST(a_body_shot_on_waits_and_a_blast_takes_it_apart) {
  Fight f;
  f.health(2) = 20;
  f.strike(2, 0, 30);
  f.strike(2, 0, 170);  // rounds never tear it, however many
  CHECK(sv::rtcw_match_in_limbo(*f.rules, 2));
  f.health(1) = 100;
  f.strike(1, 2, 400, kByRocket);
  CHECK(f.said(1, sv::kRtcwSpEventGib));
  CHECK(!f.said(1, sv::kRtcwSpEventDeath));
  CHECK(!sv::rtcw_match_in_limbo(*f.rules, 1));
  f.frames(900);
  CHECK(sv::rtcw_match_in_limbo(*f.rules, 1));
}
