// A multiplayer server's settings (rtcw_match_settings.hpp): the rules play by them, some from the
// next map on, and the players hear of a change.
//
// ge:summary Test of Return to Castle Wolfenstein's multiplayer server settings
// ge:keywords rtcw multiplayer settings cvars latch changed-to server-info g_gametype g_warmup test
// ge:skill console testing
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cvar.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_settings.hpp"

namespace {

namespace con = ge::console;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

struct Desk {
  sv::RtcwRulesSettings set;
  con::Cvars v{true};
  std::vector<std::string> told;
  std::vector<sv::RtcwClientText> out;

  void type(std::string_view name, std::string_view value) {
    v.set(name, value, con::Source::local, true);
  }
  void start() { sv::rtcw_match_settings_start(v, told); }
  size_t lines() {
    out.clear();
    sv::rtcw_match_settings_tell(v, told, out);
    return out.size();
  }
};

}  // namespace

TEST(a_server_plays_by_the_games_defaults_and_by_what_was_typed_before) {
  Desk d;
  d.type("g_warmup", "7");
  sv::rtcw_match_settings_add(d.v, d.set);
  d.start();
  CHECK(d.set.warmup_s == 7);
  CHECK(d.set.game_type == gc::kRtcwGameObjective && d.set.skill == 3);
  CHECK(d.set.wave_ms[0] == 30000 && d.set.wave_ms[1] == 30000);
  CHECK(d.set.friendly_fire && !d.set.hold_sides && d.set.votes_allowed == 255);
  CHECK(d.set.medic_charge_ms == 45000 && d.set.next_map.empty());
}

TEST(what_a_level_is_built_on_waits_for_the_next_one) {
  Desk d;
  sv::rtcw_match_settings_add(d.v, d.set);
  d.start();
  d.type("g_gametype", "7");
  d.type("g_redlimbotime", "12000");
  d.type("g_userTimeLimit", "4");
  CHECK(d.set.game_type == gc::kRtcwGameObjective && d.set.wave_ms[0] == 30000);
  CHECK(d.set.own_time_limit == 4);
  d.start();
  CHECK(d.set.game_type == gc::kRtcwGameCheckpoint && d.set.wave_ms[0] == 12000);
  // A kind of match the game does not have, and a skill, are the usual ones.
  d.type("g_gametype", "2");
  d.type("g_gameskill", "9");
  d.start();
  CHECK(d.set.game_type == gc::kRtcwGameObjective && d.set.skill == 3);
}

TEST(the_players_hear_what_changed_once) {
  Desk d;
  sv::rtcw_match_settings_add(d.v, d.set);
  d.start();
  CHECK(d.lines() == 0);
  d.type("g_friendlyFire", "0");
  d.type("g_voteFlags", "0");  // theirs to find out
  CHECK(d.lines() == 1);
  CHECK(d.out[0].client == -1 &&
        d.out[0].text == "print \"Server: g_friendlyFire changed to 0\n\"");
  CHECK(d.lines() == 0);
}

TEST(a_browser_is_shown_how_the_match_is_played) {
  Desk d;
  sv::rtcw_match_settings_add(d.v, d.set);
  d.start();
  d.type("timelimit", "15");
  std::string info;
  sv::rtcw_match_settings_show(d.v, info);
  CHECK_MSG(info.find("\\timelimit\\15") != std::string::npos, info);
  CHECK(info.find("\\g_redlimbotime\\30000") != std::string::npos);
  // The players' own games draw the breath by this word.
  CHECK(info.find("\\g_enableBreath\\1") != std::string::npos);
  // Lag compensation by the name every game's server has it under, at any of their levels.
  d.type("sv_antilag", "2");
  info.clear();
  sv::rtcw_match_settings_show(d.v, info);
  CHECK(d.set.aims_at_seen && info.find("\\g_antilag\\1") != std::string::npos);
}
