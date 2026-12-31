// Who is let into a multiplayer match (rtcw_match_gate.hpp) and who is removed: addresses, the
// password, spent lives, the idle, and what the operator orders at the console. Also what goes
// with it: lives a side has of its own, the fallen made to wait, and how many may play.
//
// ge:summary Test of a Return to Castle Wolfenstein match's bans, password, lives and idle players
// ge:keywords rtcw match addip removeip listip password max-lives inactivity forceteam gate test
// ge:skill shooter testing
#include <string>
#include <string_view>
#include <vector>

#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr std::string_view kMap = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "info_player_intermission"
"spawnflags" "1"
"origin" "700 0 300"
}
{
"classname" "info_player_intermission"
"angle" "90"
"origin" "900 0 300"
}
)";

struct Yard : RtcwMatchField {
  explicit Yard(std::string_view second = "b",
                const std::function<void(sv::RtcwRulesSettings&)>& setup = {})
      : RtcwMatchField(kMap, "r", second, setup) {}
  // What the console answers to `words`.
  std::string orders(const std::vector<std::string_view>& words) {
    rules->printed.clear();
    CHECK(sv::rtcw_match_ordered(*rules, words));
    return rules->printed;
  }
  std::string refused(std::string_view address, std::string_view info = "", bool first = true) {
    return sv::rtcw_match_refusal(*rules, address, info, first);
  }
  // `slot`'s client sends a command each frame for `ms`; whether it was sent away.
  bool holds(int slot, int32_t ms, int8_t forward) {
    for (const int32_t until = now + ms; now < until;) {
      frames(50);
      gc::RtcwCommand cmd;
      cmd.server_time = now;
      cmd.forward_move = forward;
      sv::rtcw_rules_move(*rules, slot, cmd);
      keep();
      rules->out.clear();
      if (!rules->drops.empty()) return true;
    }
    return false;
  }
  int32_t lives(int slot) { return player(slot).persistant[sv::kRtcwMpKeptLives]; }
};

constexpr std::string_view kBanned = "You are banned from this server.";

}  // namespace

TEST(an_address_on_the_list_stays_out_until_it_is_taken_off) {
  Yard y;
  CHECK(y.orders({"addip", "10.0.0"}).empty());
  CHECK(y.orders({"addip", "192.168.*.7"}).empty());
  CHECK(y.rules->console.back() == "g_banIPs \"10.0.0.* 192.168.*.7\"");
  CHECK(y.refused("10.0.0.9:27960") == kBanned);
  CHECK(y.refused("192.168.3.7:1") == kBanned && y.refused("192.168.3.8:1").empty());
  CHECK(y.refused("").empty());  // the server's own machine
  CHECK(y.orders({"listip"}) == "\"g_banIPs\" is:\"10.0.0.* 192.168.*.7\"\n");
  CHECK(y.orders({"removeip", "10.0.0.*"}) == "Removed.\n");
  CHECK(y.refused("10.0.0.9:27960").empty());
  CHECK(y.orders({"removeip", "10.0.0.*"}) == "Didn't find 10.0.0.*.\n");
}

TEST(the_list_turned_round_lets_in_nobody_else) {
  Yard y("b", [](sv::RtcwRulesSettings& s) {
    s.bans = "10.0.0.*";
    s.bans_shut_out = false;
  });
  CHECK(y.refused("10.0.0.9:27960").empty() && y.refused("10.0.1.9:27960") == kBanned);
  CHECK(y.refused("").empty());
}

TEST(a_mask_that_does_not_read_changes_nothing) {
  Yard y;
  CHECK(y.orders({"addip"}) == "Usage:  addip <ip-mask>\n");
  CHECK(y.orders({"addip", "10.x.0"}) == "Bad filter address: x.0\n");
  CHECK(y.orders({"addip", "10.300"}) == "Bad filter address: 300\n");
  CHECK(y.rules->set.bans.empty() && y.rules->console.empty());
}

TEST(a_password_is_asked_of_players_from_elsewhere_as_they_come) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.password = "rose"; });
  CHECK(y.refused("10.0.0.9:1", "\\password\\tulip") == "Invalid password");
  CHECK(y.refused("10.0.0.9:1", "\\password\\rose").empty());
  CHECK(y.refused("").empty() && y.refused("10.0.0.9:1", "", false).empty());
  y.rules->set.password = "none";
  CHECK(y.refused("10.0.0.9:1").empty() && !sv::rtcw_match_asks_password(y.rules->set));
}

TEST(whoever_had_the_lives_of_this_round_does_not_come_back_for_more) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.most_lives = 2; });
  sv::rtcw_rules_info(*y.rules, 0, "\\name\\Otto\\cl_guid\\ABC");
  sv::rtcw_match_begin(*y.rules, 0);
  CHECK(y.refused("10.0.0.9:1", "\\cl_guid\\ABC") == "Max Lives Enforcement Temp Ban");
  CHECK(y.refused("10.0.0.9:1", "\\cl_guid\\ABD").empty() && y.refused("10.0.0.9:1").empty());
  CHECK(y.orders({"listmaxlivesip"}) == "0. ABC\n--- End of list\n");
  y.rules->set.lives_once = false;
  CHECK(y.refused("10.0.0.9:1", "\\cl_guid\\ABC").empty());
  y.rules->set.lives_once = true;
  y.restart(kMap);
  CHECK(y.orders({"listmaxlivesip"}) == "0. ABC\n--- End of list\n");  // in this round too
}

TEST(a_side_s_own_lives_stand_in_place_of_everyone_s) {
  Yard y("b", [](sv::RtcwRulesSettings& s) {
    s.most_lives = 9;
    s.side_lives = {3, 0};
  });
  CHECK(y.lives(0) == 2 && y.lives(1) == -1);
}

TEST(one_who_does_nothing_is_warned_and_then_removed) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.idle_s = 15; });
  CHECK(!y.holds(0, 4000, 0));
  CHECK(!y.told(0, "Ten seconds until inactivity drop!"));
  CHECK(!y.holds(0, 2000, 0));
  CHECK(y.told(0, "cp \"Ten seconds until inactivity drop!\n\""));
  CHECK(!y.holds(0, 1000, 127));  // it moves: counted afresh
  CHECK(!y.holds(0, 14000, 0));
  CHECK(y.holds(0, 2000, 0));
  CHECK(y.rules->drops[0].client == 0 && y.rules->drops[0].text == "Dropped due to inactivity");
}

TEST(neither_a_watcher_nor_a_player_at_home_is_removed_for_doing_nothing) {
  Yard y("s", [](sv::RtcwRulesSettings& s) { s.idle_s = 3; });
  y.rules->match.players[0].at_home = true;
  CHECK(!y.holds(0, 5000, 0) && !y.holds(1, 5000, 0));
}

TEST(the_operator_moves_a_player_to_the_other_side) {
  Yard y;
  CHECK(y.orders({"forceteam", "Karl", "red"}).empty());
  CHECK(y.rules->seats[1].team == sv::kRtcwTeamAxis);
  CHECK(y.orders({"forceteam", "7", "red"}) == "Bad client slot: 7\n");
  CHECK(y.orders({"forceteam", "Hans", "red"}) == "User Hans is not on the server\n");
}

TEST(the_operator_lists_what_is_in_the_level) {
  Yard y;
  const std::string all = y.orders({"entitylist"});
  CHECK_MSG(all.find("  1: kind 1   player\n") != std::string::npos, all);
}

TEST(the_fallen_wait_for_a_medic_no_longer_than_the_server_says) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.force_limbo_s = 2; });
  sv::rtcw_match_harm(*y.rules, {.target = 0, .attacker = 1, .damage = 110});
  CHECK(!y.holds(0, 2700, 0));
  CHECK(!sv::rtcw_match_in_limbo(*y.rules, 0));
  CHECK(!y.holds(0, 300, 0));
  CHECK(sv::rtcw_match_in_limbo(*y.rules, 0));
}

TEST(with_the_sides_full_whoever_joins_watches) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.most_fighting = 1; });
  CHECK(y.rules->seats[0].team == sv::kRtcwTeamAxis);
  CHECK(y.rules->seats[1].team == sv::kRtcwTeamSpectator);
}

TEST(in_a_full_match_who_asks_for_the_other_side_watches) {
  Yard y;
  y.rules->set.most_fighting = 2;
  y.types(1, {"team", "r"});
  CHECK(y.rules->seats[1].team == sv::kRtcwTeamSpectator);
}

TEST(sides_kept_even_take_nobody_who_would_put_one_two_ahead) {
  Yard y("s", [](sv::RtcwRulesSettings& s) { s.even_sides = true; });
  y.types(1, {"team", "r"});
  CHECK(y.told(1, "The Axis has too many players."));
  CHECK(y.rules->seats[1].team == sv::kRtcwTeamSpectator);
  y.types(1, {"team", "b"});
  CHECK(y.rules->seats[1].team == sv::kRtcwTeamAllies);
}

TEST(a_key_held_down_is_not_idling) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.idle_s = 3; });
  CHECK(!y.holds(0, 6000, 127));
}

TEST(a_watcher_has_bare_hands_and_the_view_that_is_neither_side_s) {
  Yard y("s");
  const gc::RtcwPlayerState& ps = y.player(1);
  CHECK(ps.origin[0] == 900 && ps.origin[2] == 300 && ps.view_angles[1] == 90);
  CHECK(ps.weapon == 0 && ps.weapons[0] == 0 && ps.ammo_clip[3] == 0);
}

TEST(a_death_shows_the_scores_to_the_fallen_and_to_who_watched_it) {
  Yard y("s");
  y.types(1, {"follow", "0"});
  y.frames(50);
  CHECK(y.rules->texts[6] == "0" && y.rules->texts[7] == "0");
  y.heard.clear();
  y.types(0, {"kill"});
  CHECK(y.told(0, "scores 2 ") && y.told(1, "scores 2 "));
  y.frames(50);
  CHECK(y.rules->texts[6] == "-3");
}

TEST(one_who_fights_and_would_follow_hears_how_long_to_wait) {
  Yard y;
  y.frames(9900);
  y.types(1, {"team", "s"});
  y.types(1, {"team", "b", "0", "0", "0", "0", "0"});
  y.frames(3000);
  y.types(1, {"follow", "0"});
  CHECK(y.told(1, "seconds before joining ^3a new team."));
  CHECK(y.rules->seats[1].team == sv::kRtcwTeamAllies);
}

TEST(the_line_for_joining_players_is_told_with_the_level) {
  Yard y("b", [](sv::RtcwRulesSettings& s) { s.motd = "Welcome"; });
  CHECK(y.rules->texts[4] == "Welcome");
}

TEST(one_who_names_no_side_is_told_its_own) {
  Yard y("s");
  y.types(0, {"team"});
  y.types(1, {"team"});
  CHECK(y.told(0, "print \"Red team\n\"") && y.told(1, "print \"Spectator team\n\""));
}
