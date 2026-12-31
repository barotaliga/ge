// Return to Castle Wolfenstein's multiplayer sides on the server (games/rtcw/server/rtcw_match.hpp,
// rtcw_match_spots.hpp): a side joined, the spots a player is given, waves that bring the fallen
// back, whom they watch meanwhile, the bodies left lying, and a medic's healing.
//
// ge:summary Test: Return to Castle Wolfenstein's team joining, spawn spots, limbo and waves
// ge:keywords test rtcw match team-select limbo respawn-wave follow corpse medic spawn-target
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"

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
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr int32_t kStart = 1000, kStepMs = 50, kWaveMs = 4000;

std::string thing(std::string_view name, int x, int y, std::string_view more = {}) {
  return "{\n\"classname\" \"" + std::string(name) + "\"\n\"origin\" \"" + std::to_string(x) + " " +
         std::to_string(y) + " 24\"\n" + std::string(more) + "}\n";
}

// A field with the Axis at its west end and the Allies at its east, an objective near each. The
// Axis hold a second place half way across, listed before the one they never lose.
struct Field {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = kStart;

  Field() {
    br::BrushWorld world;
    world.models.resize(1);
    const float ground[2][3] = {{-2000, -2000, -32}, {2000, 2000, 0}};
    world.models[0].push_back(br::box_brush(ground[0], ground[1]));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.release = gc::RtcwRelease::kMulti;
    r.set.game_type = gc::kRtcwGameObjective;
    r.set.map_name = "field";
    r.set.max_clients = 8;
    r.set.wave_ms = {kWaveMs, kWaveMs};
    const std::string held = "\"spawnflags\" \"2\"\n", lasting = "\"spawnflags\" \"3\"\n";
    const std::string all =
        "{\n\"classname\" \"worldspawn\"\n}\n" + thing("info_player_intermission", 0, 1000) +
        thing("team_CTF_redplayer", -1500, 500, "\"spawnflags\" \"4\"\n") +
        thing("team_CTF_redplayer", -1500, 0, "\"target\" \"flag\"\n") +
        thing("team_CTF_redspawn", 0, 0, held) + thing("team_CTF_redspawn", -1500, 0, lasting) +
        thing("team_CTF_redspawn", 1400, 0) + thing("team_CTF_blueplayer", 1500, 0) +
        thing("team_CTF_bluespawn", 1500, 0, lasting) +
        thing("team_CTF_bluespawn", 1500, 200, lasting) +
        thing("info_notnull", -1500, 900, "\"targetname\" \"flag\"\n") +
        thing("team_WOLF_objective", -1600, 0, "\"description\" \"West Gate\"\n") +
        thing("team_WOLF_objective", 1600, 0, "\"description\" \"East Gate\"\n");
    CHECK_MSG(sv::rtcw_rules_start(r, all, sv::rtcw_brush_collide(*tracer), now, 7), r.fault);
  }

  void come(int slot, std::string_view name) {
    CHECK(sv::rtcw_rules_connect(*rules, slot, "\\name\\" + std::string(name), true).empty());
    sv::rtcw_rules_begin(*rules, slot);
  }

  void type(int slot, const std::vector<std::string_view>& words) {
    sv::rtcw_rules_typed(*rules, slot, words);
  }

  void press(int slot, int32_t buttons) {
    gc::RtcwCommand cmd{};
    cmd.server_time = now;
    cmd.buttons = uint8_t(buttons);
    sv::rtcw_rules_move(*rules, slot, cmd);
  }

  // Frames until `ms`, every player's own command run in each.
  void until(int32_t ms) {
    while (now < ms) {
      now += kStepMs;
      for (int i = 0; i < 8; ++i)
        if (rules->seats[size_t(i)].state == sv::RtcwSeatState::kPlaying) press(i, 0);
      sv::rtcw_rules_frame(*rules, now);
    }
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  sv::RtcwEnt& ent(int slot) { return rules->game.ents[size_t(slot)]; }
  bool waits(int slot) { return sv::rtcw_match_in_limbo(*rules, slot); }
  bool at(int slot, float x, float y) {
    return std::fabs(ps(slot).origin[0] - x) < 2 && std::fabs(ps(slot).origin[1] - y) < 2;
  }
  bool told(int client, std::string_view part) {
    for (const sv::RtcwClientText& t : rules->out)
      if (t.client == client && t.text.find(part) != std::string::npos) return true;
    return false;
  }
};

}  // namespace

TEST(a_side_is_joined_as_a_class_and_everyone_is_told) {
  Field f;
  f.come(0, "Anna");
  CHECK(f.ps(0).move_type == gc::kRtcwMoveSpectator && f.ps(0).weapon == 0);
  f.type(0, {"team", "r", "1", "3", "0", "0", "2"});
  CHECK(f.rules->seats[0].team == sv::kRtcwTeamAxis);
  CHECK(f.at(0, -1500, 0));  // not from the place that is no start
  CHECK(f.told(-1, "Anna^7 [lon]joined the Axis team."));
  // It faces what its spot points at, a medic with its side's gun and its own help to health.
  CHECK(std::fabs(f.ps(0).view_angles[1] - 90) < 0.1f);
  CHECK(f.ps(0).stats[gc::kRtcwStatPlayerClass] == gc::kRtcwMpMedic);
  CHECK(f.ps(0).weapon == gc::kRtcwMpWeaponMp40);
  CHECK(f.ps(0).stats[gc::kRtcwStatHealth] == 110);
  CHECK(f.rules->texts[576].find("multi_axis/redmedic2") != std::string::npos);
  CHECK(f.ent(0).r.linked);
  // Anything that names no side puts one on the smaller.
  f.come(1, "Bill");
  f.type(1, {"team", "any"});
  CHECK(f.rules->seats[1].team == sv::kRtcwTeamAllies);
  CHECK(f.at(1, 1500, 0));
}

TEST(nobody_changes_side_twice_within_half_a_minute) {
  Field f;
  f.come(0, "Anna");
  f.type(0, {"team", "r"});
  f.until(kStart + 5000);
  f.type(0, {"team", "b"});  // just come: as often as it likes
  CHECK(f.rules->seats[0].team == sv::kRtcwTeamAllies);
  f.until(kStart + 12000);
  f.type(0, {"team", "r"});
  CHECK(f.rules->seats[0].team == sv::kRtcwTeamAllies);
  CHECK(f.told(0, "You must wait 23 seconds"));
  f.until(kStart + 36000);
  f.type(0, {"team", "r"});
  CHECK(f.rules->seats[0].team == sv::kRtcwTeamAxis);
}

TEST(the_fallen_watch_a_friend_and_come_back_with_the_wave) {
  Field f;
  f.come(0, "Anna");
  f.come(1, "Bill");
  f.come(2, "Carl");
  f.type(0, {"team", "r", "0", "3"});
  f.type(1, {"team", "b"});
  f.type(2, {"team", "r"});
  f.until(kStart + 200);
  CHECK(f.rules->texts[832].find("West Gate") != std::string::npos);
  f.type(0, {"team", "r", "2"});  // the same side: an engineer from the next life
  f.type(0, {"kill"});
  CHECK(f.waits(0));
  CHECK(!f.ent(0).r.linked);
  CHECK(f.ps(0).persistant[8] == 1);
  // The body lies there, its spot is free, and Anna sees through Carl, not Bill.
  CHECK(f.ent(64).r.linked && f.ent(64).s.type == 36);
  f.until(kStart + 400);
  CHECK(f.waits(0) && f.ps(0).client == 2);
  CHECK(f.ps(0).persistant[8] == f.ps(2).persistant[8]);
  CHECK(f.ps(0).stats[gc::kRtcwStatPlayerClass] == gc::kRtcwMpSoldier);
  // The level's clock passes 4000: back, at the nearest held place to the gate it attacks.
  f.until(3950);
  CHECK(f.waits(0));
  f.until(4000);
  CHECK(!f.waits(0) && f.ps(0).client == 0);
  CHECK(f.at(0, 0, 0));
  CHECK(f.ps(0).stats[gc::kRtcwStatPlayerClass] == gc::kRtcwMpEngineer);
  CHECK(f.ps(0).persistant[8] == 1 && f.ps(0).persistant[4] == 2);
  CHECK(f.ps(0).stats[gc::kRtcwStatHealth] == 100);
  // Its body sinks after five seconds and is gone.
  const float lay = f.ent(64).s.pos.base[2];
  f.until(kStart + 5000);
  CHECK(f.ent(64).s.pos.base[2] == lay);
  f.until(kStart + 6500);
  CHECK(f.ent(64).s.pos.base[2] < lay - 10);
  f.until(kStart + 7000);
  CHECK(!f.ent(64).r.linked);
}

TEST(a_player_asks_which_objective_to_come_back_by) {
  Field f;
  f.come(0, "Anna");
  f.type(0, {"team", "r"});
  f.type(0, {"setspawnpt", "1"});
  f.type(0, {"kill"});
  f.until(4000);
  CHECK(f.at(0, -1500, 0));
}

TEST(a_defender_comes_back_at_the_gate_it_guards) {
  Field f;
  f.rules->texts[15] = "\\defender\\0";
  f.come(0, "Anna");
  f.type(0, {"team", "r"});
  f.type(0, {"kill"});
  f.until(4000);
  CHECK(f.at(0, -1500, 0));
}

TEST(one_out_of_lives_waits_for_good) {
  Field f;
  f.rules->set.most_lives = 2;
  f.come(0, "Anna");
  f.type(0, {"team", "r"});
  f.type(0, {"kill"});
  f.until(4000);
  CHECK(!f.waits(0));
  CHECK(f.ps(0).persistant[9] == 0);
  f.type(0, {"kill"});
  f.until(12100);
  CHECK(f.waits(0));
}

TEST(one_who_joins_late_waits_for_the_wave) {
  Field f;
  f.come(0, "Anna");
  f.until(kStart + 61000);
  f.type(0, {"team", "b"});
  CHECK(f.waits(0));
  CHECK(!f.ent(0).r.linked && !f.ent(64).r.linked);
  // With no friend to look through it hangs there, and its commands go on being counted.
  f.until(62500);
  CHECK(f.waits(0) && f.ps(0).move_type == gc::kRtcwMoveSpectator);
  CHECK(f.ps(0).command_time == f.now);
  f.until(64000);
  CHECK(!f.waits(0) && f.ps(0).stats[gc::kRtcwStatHealth] == 100);
}

TEST(a_watcher_follows_with_attack_and_lets_go_with_activate) {
  Field f;
  f.come(0, "Anna");
  f.come(1, "Bill");
  f.type(1, {"team", "b"});
  f.until(kStart + 100);
  f.press(0, gc::kRtcwButtonAttack);
  f.until(kStart + 200);
  CHECK(f.ps(0).client == 1 && f.at(0, 1500, 0));
  CHECK(!f.waits(0) && !f.ent(0).r.linked);
  f.press(0, gc::kRtcwButtonActivate);
  CHECK(f.ps(0).client == 0 && f.at(0, 1500, 0));
  CHECK(f.ps(0).move_type == gc::kRtcwMoveSpectator);
  // The one it follows leaves: back above the field.
  f.press(0, 0);
  f.press(0, gc::kRtcwButtonAttack);
  f.until(kStart + 300);
  CHECK(f.ps(0).client == 1);
  sv::rtcw_rules_gone(*f.rules, 1);
  f.until(kStart + 400);
  CHECK(f.ps(0).client == 0 && f.at(0, 0, 1000));
}

TEST(a_watcher_stays_with_one_who_falls) {
  Field f;
  f.come(0, "Anna");
  f.come(1, "Bill");
  f.come(2, "Cleo");
  f.type(1, {"team", "b"});
  f.type(2, {"team", "r"});
  f.until(kStart + 100);
  f.type(0, {"follow", "1"});
  f.until(kStart + 200);
  CHECK(f.ps(0).client == 1);
  f.type(1, {"kill"});
  f.until(kStart + 300);
  CHECK(f.waits(1));
  CHECK(f.ps(0).client == 1);
  // It is no fallen fighter itself: the wave brings the other one back, and it looks on.
  f.until(kStart + 400);
  CHECK(!f.waits(0));
  f.until(4100);
  CHECK(!f.waits(1) && f.ps(1).client == 1);
  CHECK(f.ps(0).client == 1 && !f.ent(0).r.linked);
  CHECK(f.at(0, f.ps(1).origin[0], f.ps(1).origin[1]));
  // The classes it is told are those the one it watches is told: Bill's, not Cleo's.
  f.rules->seats[1].ping = f.rules->seats[2].ping = 40;
  f.rules->match.players[1].play_as = gc::kRtcwMpMedic;
  f.rules->match.players[2].play_as = gc::kRtcwMpMedic;
  f.rules->out.clear();
  f.type(0, {"score"});
  CHECK_MSG(f.told(0, " 1 -1 0 0 0") && f.told(0, " 2 0 40 0 0 0 0 -1"), f.rules->out.front().text);
}

TEST(a_medic_mends_and_anyone_else_wears_down_to_full_health) {
  Field f;
  f.come(0, "Anna");
  f.come(1, "Bill");
  f.type(0, {"team", "r", "1"});
  f.type(1, {"team", "b"});
  f.until(kStart + 100);
  f.ps(0).stats[gc::kRtcwStatHealth] = 100;
  f.ps(1).stats[gc::kRtcwStatHealth] = 105;
  f.until(kStart + 2100);
  CHECK(f.ps(0).stats[gc::kRtcwStatHealth] == 106);
  CHECK(f.ps(1).stats[gc::kRtcwStatHealth] == 103);
  f.until(kStart + 20000);
  CHECK(f.ps(0).stats[gc::kRtcwStatHealth] == 123);  // 110, and an eighth past it
  CHECK(f.ps(1).stats[gc::kRtcwStatHealth] == 100);
}
