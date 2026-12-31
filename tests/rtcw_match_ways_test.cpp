// What a server may change of how a multiplayer match plays: how bodies run, fall and are driven,
// what is left out, how quickly the revived are up, whose place a stopwatch gives whom, and rounds
// that meet people where they were seen (rtcw_match_past.hpp). Also the fallen turned to a medic.
//
// ge:summary Test of a Return to Castle Wolfenstein match's speed, gravity, revival and antilag
// ge:keywords rtcw match g_speed g_gravity g_knockback g_antilag g_fastres dmflags medic test
// ge:skill shooter testing
#include <cmath>
#include <string>

#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_past.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using Setup = std::function<void(sv::RtcwRulesSettings&)>;

std::string yard(std::string_view of_world = "", std::string_view more = "") {
  std::string map = "{\n\"classname\" \"worldspawn\"\n";
  map.append(of_world).append(R"(}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
)");
  map.append(more);
  return map;
}

struct Ways : RtcwMatchField {
  explicit Ways(const Setup& setup = {}, const std::string& level = yard(),
                std::string_view second = "b")
      : RtcwMatchField(level, "r", second, setup) {}
  void moves(int slot, int32_t at_ms, int8_t forward = 0) {
    gc::RtcwCommand cmd;
    cmd.server_time = at_ms;
    cmd.forward_move = forward;
    sv::rtcw_rules_move(*rules, slot, cmd);
    keep();
  }
  // How far `slot` runs in a second, once it is up to speed.
  float runs(int slot) {
    for (int i = 0; i < 20; ++i) {
      frames(50);
      moves(slot, now, 127);
    }
    const float from = player(slot).origin[0];
    for (int i = 0; i < 20; ++i) {
      frames(50);
      moves(slot, now, 127);
    }
    return std::fabs(player(slot).origin[0] - from);
  }
  int32_t health(int slot) { return player(slot).stats[gc::kRtcwStatHealth]; }
  void fall(int slot) {
    sv::rtcw_match_harm(*rules, {.target = slot, .damage = 120, .cause = gc::kRtcwMpDeathFalling});
    CHECK(player(slot).move_type == gc::kRtcwMoveDead);
  }
};

}  // namespace

TEST(players_run_as_fast_as_the_server_says) {
  Ways usual, slow([](sv::RtcwRulesSettings& s) { s.run_speed = 160; });
  const float full = usual.runs(0), half = slow.runs(0);
  CHECK_MSG(std::fabs(half * 2 - full) < full * 0.05f,
            std::to_string(full) + " and " + std::to_string(half));
}

TEST(players_fall_as_the_map_says_unless_the_server_does) {
  Ways usual, moon({}, yard("\"gravity\" \"200\"\n"));
  Ways own([](sv::RtcwRulesSettings& s) { s.own_gravity = 300; }, yard("\"gravity\" \"200\"\n"));
  for (Ways* w : {&usual, &moon, &own}) w->moves(0, w->now);
  CHECK(usual.player(0).gravity == 800 && moon.player(0).gravity == 200);
  CHECK(own.player(0).gravity == 300);
}

TEST(blows_drive_a_body_as_hard_as_the_server_says) {
  const auto driven = [](int32_t knockback) {
    Ways w([&](sv::RtcwRulesSettings& s) { s.knockback = knockback; });
    w.frames(3100);
    sv::rtcw_match_harm(
        *w.rules, {.target = 0, .way = {1, 0, 0}, .damage = 20, .cause = gc::kRtcwMpDeathFalling});
    return w.player(0).velocity[0];
  };
  CHECK(driven(1000) == 100 && driven(2000) == 200 && driven(0) == 0);
}

TEST(a_fall_hurts_nobody_where_the_match_leaves_it_out) {
  const auto left = [](int32_t flags) {
    Ways w([&](sv::RtcwRulesSettings& s) { s.play_flags = flags; });
    w.frames(3100);
    const int32_t before = w.health(0);
    w.stand(0, 0, 400, 460);
    w.player(0).ground_entity = gc::kRtcwEntityNone;
    for (int i = 0; i < 60; ++i) {
      w.frames(50);
      w.moves(0, w.now);
    }
    return before - w.health(0);
  };
  CHECK(left(0) > 0 && left(sv::kRtcwPlaySoftFalls) == 0);
}

TEST(guns_fire_from_what_is_carried_where_nothing_is_reloaded) {
  Ways w([](sv::RtcwRulesSettings& s) { s.play_flags = sv::kRtcwPlayNoClips; });
  const int32_t gun = w.player(0).weapon;
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(gun);
  const int32_t clip = w.player(0).ammo_clip[row.clip_of], had = w.player(0).ammo[row.ammo_of];
  for (int i = 0; i < 40; ++i) {
    w.frames(50);
    gc::RtcwCommand cmd;
    cmd.server_time = w.now;
    cmd.weapon = uint8_t(gun);
    cmd.buttons = i > 20 ? gc::kRtcwButtonAttack : 0;
    sv::rtcw_rules_move(*w.rules, 0, cmd);
  }
  CHECK(w.player(0).ammo_clip[row.clip_of] == clip && w.player(0).ammo[row.ammo_of] < had);
}

TEST(moves_cut_into_steps_end_on_a_whole_step) {
  Ways w([](sv::RtcwRulesSettings& s) {
    s.cuts_moves = true;
    s.step_ms = 8;
  });
  w.moves(0, w.now + 3);
  CHECK(w.player(0).command_time % 8 == 0 && w.player(0).command_time >= w.now + 3);
  w.rules->set.cuts_moves = false;
  w.moves(0, w.now + 21);
  CHECK(w.player(0).command_time == w.now + 21);
}

TEST(the_revived_are_up_at_once_where_the_server_has_them_quick) {
  const auto revived = [](int32_t quick) {
    Ways w([&](sv::RtcwRulesSettings& s) {
      s.quick_revival = quick;
      s.quick_guard_ms = 700;
    });
    w.frames(3100);
    w.fall(0);
    sv::rtcw_match_revive(*w.rules, 0);
    const gc::RtcwPlayerState& ps = w.player(0);
    return std::array{ps.move_time, ps.powerups[gc::kRtcwPowerInvulnerable] - w.now};
  };
  CHECK(revived(0) == (std::array{2100, 3000}));
  CHECK(revived(1)[0] == 0 && revived(1)[1] == 700);
  CHECK(revived(2)[0] == 0 && revived(2)[1] == 3000);
}

TEST(a_round_meets_a_runner_where_the_shooter_saw_him) {
  const auto hit = [](bool seen, int32_t ago_ms) {
    Ways w([&](sv::RtcwRulesSettings& s) { s.aims_at_seen = seen; });
    w.frames(3100);
    w.stand(0, 0, 400);
    w.stand(1, 600, 400);
    w.frames(50);
    // A run to the side, 40 units a frame, long past the line of fire.
    for (int i = 1; i <= 4; ++i) {
      w.stand(1, 600, 400 + 40.0f * float(i));
      w.frames(50);
    }
    w.moves(0, w.now - ago_ms);
    const sv::RtcwTrace met =
        sv::rtcw_match_round_met(*w.rules, 0, {0, 400, 40}, {2000, 400, 40}, 0);
    CHECK(w.rules->game.ents[1].r.origin.y == 560);  // he is back where he runs
    return met.entity == 1;
  };
  CHECK(!hit(false, 200) && hit(true, 200) && !hit(true, 0));
  CHECK(hit(true, 190));  // between two frames, 8 units off
  CHECK(!hit(true, 75));
}

TEST(nobody_is_hit_behind_what_he_has_since_reached) {
  Ways w([](sv::RtcwRulesSettings& s) { s.aims_at_seen = true; });
  w.frames(3100);
  w.stand(0, 0, 400);
  w.stand(1, 2000, 400, 24);
  w.frames(50);
  w.stand(1, 2000, 400, 544);  // up on the ledge, out of sight from below
  w.frames(50);
  w.moves(0, w.now - 50);
  const sh::Vec3f eye{1900, 400, 40}, end{2900, 400, 40};
  CHECK(sv::rtcw_match_round_met(*w.rules, 0, eye, end, 0).entity != 1);
}

TEST(the_fallen_turn_to_the_nearest_medic_of_their_side) {
  Ways w({}, yard(), "r");
  w.frames(3100);
  w.stand(0, 0, 400);
  w.stand(1, 0, 900);
  w.fall(0);
  w.moves(0, w.now);
  CHECK(w.player(0).view_locked == 0);  // no medic
  w.rules->match.players[1].play_as = gc::kRtcwMpMedic;
  w.moves(0, w.now + 10);
  CHECK(w.player(0).view_locked == 7 && w.player(0).view_locked_entity == 1);
  CHECK(w.player(0).stats[gc::kRtcwStatDeadYaw] == 90);
  w.stand(1, 0, 1500);
  w.moves(0, w.now + 20);
  CHECK(w.player(0).view_locked == 0);
}

TEST(a_stopwatch_s_sides_change_places_at_every_round_if_the_server_says) {
  const auto side_after = [](bool always) {
    Ways w([&](sv::RtcwRulesSettings& s) {
      s.game_type = gc::kRtcwGameStopwatch;
      s.swaps_always = always;
      s.time_limit = 0.05;
    });
    for (int round = 0; round < 2; ++round) {
      for (int i = 0; i < 800 && !w.rules->match.round.over; ++i) w.frames(50);
      CHECK(w.rules->match.round.over);
      w.restart(yard());
    }
    return w.rules->seats[0].team;
  };
  CHECK(side_after(false) == sv::kRtcwTeamAllies);
  CHECK(side_after(true) == sv::kRtcwTeamAxis);
}

TEST(the_map_gives_points_to_whoever_sets_them_off) {
  Ways w({}, yard("", R"({
"classname" "target_score"
"targetname" "prize"
"count" "7"
}
)"));
  sv::rtcw_use_named(*w.rules, "prize", -1, 0);
  CHECK(w.score(0) == 7);
}
