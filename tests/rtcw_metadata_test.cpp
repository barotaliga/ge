// What a recording of Return to Castle Wolfenstein says of itself (rtcw_metadata.hpp), read from
// recordings told by hand: a stopwatch's two rounds on one map with their sides, scores, weapons
// and winners; one begun in the middle; a campaign's level.
//
// ge:summary Tests a Wolfenstein recording's metadata: rounds, sides, deaths, winner, campaign
// ge:keywords test rtcw demo-metadata stopwatch round winner class objectives campaign secrets
// ge:skill replay testing
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "json_schema.hpp"
#include "replay/metadata.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_metadata.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_words.hpp"

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace md = ge::replay::metadata;

namespace {

ge::core::JsonNode parsed(const std::string& text) {
  ge::core::JsonNode n;
  std::string error;
  CHECK_MSG(ge::core::parse_json(text, n, error), error);
  return n;
}

// `file` read, and what is written of it held against the standard's schema.
md::Demo read(std::vector<uint8_t> file, std::string_view name) {
  cl::rtcw_demo_end(file);
  md::Demo d;
  std::string error;
  CHECK_MSG(cl::read_demo_metadata(file, name, d, error), error);
  md::Demo named = d;
  named.filename = name;
  std::ifstream in(ge::test::root_path("docs/demo-metadata/demo-metadata.schema.json"));
  static const ge::core::JsonNode schema = parsed({std::istreambuf_iterator<char>(in), {}});
  ge::test::SchemaCheck check(schema, true);
  check.run(parsed(md::write_metadata(named)));
  for (const std::string& f : check.faults) ge::test::fail("written", 0, f);
  return d;
}

const md::MatchPlayer& of(const md::Demo& d, const md::Match& m, std::string_view name) {
  static const md::MatchPlayer kNone;
  for (const md::MatchPlayer& p : md::known(m.players))
    if (const md::Player* who = d.player(p.player); who != nullptr && who->name == name) return p;
  ge::test::fail("nobody called", 0, std::string(name));
  return kNone;
}

const md::Weapon& weapon(const md::MatchPlayer& p, std::string_view name) {
  static const md::Weapon kNone;
  for (const auto& [key, w] : md::known(p.stats).weapons)
    if (key == name) return w;
  return kNone;
}

using Lines = std::vector<std::string>;

// A stopwatch on one map: Hans and Fritz the Axis, Joe an Ally; Hans's client records.
class Match {
 public:
  explicit Match(int32_t clock_began_ms = 10000) {
    auto& s = tape.game.strings;
    s[0] =
        "\\mapname\\mp_beach\\protocol\\60\\g_gametype\\6\\timelimit\\1\\gamename\\wolfmp"
        "\\sv_hostname\\^1Bunker";
    s[3] = "Beach Invasion";
    s[13] = std::to_string(clock_began_ms);
    s[36] = "gamestate\\0\\g_currentRound\\0";
    s[15] = "numobjectives\\1";
    s[24] = "status\\0";
    s[18] = "short_axis_desc\\Hold the wall\\short_allied_desc\\Breach the wall";
    constexpr size_t kPlayers = 576;
    s[kPlayers] = "n\\^3Hans\\t\\1";
    s[kPlayers + 1] = "n\\Fritz\\t\\1";
    s[kPlayers + 2] = "n\\Joe\\t\\2";
    tape.now.player.stats[gc::kRtcwStatPlayerClass] = 3;
    tape.begin();
  }

  void run(double seconds, Lines said = {}) {
    for (int n = 0; n < std::lround(seconds * 20); ++n, said.clear()) tape.tick(said);
  }
  void dies(int32_t dead, int32_t by, int32_t cause) {
    constexpr int32_t kAtAPlace = 40, kDied = 86;
    cn::RtcwEntityState e;
    e.number = 300 + told_++ % 8;
    e.type = kAtAPlace + gc::rtcw_mp_event(kDied);
    e.event_parm = cause;
    e.other_entity = dead;
    e.other_entity2 = by;
    tape.now.entities = {e};
    run(0.3);
    tape.now.entities.clear();
    run(0.2);
  }
  void ends(int32_t winner, int32_t round, Lines said) {
    tape.now.player.move_type = gc::kRtcwMoveIntermission;
    said.push_back("cs 36 \"gamestate\\3\\g_currentRound\\" + std::to_string(round) + "\"");
    said.push_back("cs 16 \"winner\\" + std::to_string(winner) + "\"");
    run(3, said);
    tape.now.player.move_type = 0;
  }

  rtcw_tape::Tape<cn::RtcwMpRecords> tape{60};

 private:
  int told_ = 0;
};

// Two rounds of it, the second for half as long; the wall falls in the first.
md::Demo both_rounds() {
  Match m;
  m.run(5);
  m.dies(2, 0, 17);  // Hans's MP40, Joe
  m.dies(2, 0, 4);
  m.dies(1, 1, gc::kRtcwMpDeathFalling);  // his own number, and nobody's doing
  m.dies(0, 2, gc::kRtcwMpDeathKnife);
  m.tape.now.player.persistant[0] = 2;
  m.run(1, {"cs 24 \"status\\1\""});
  m.run(5);
  m.ends(
      0, 0,
      {"scores 3 2 1 0 2 41 0 0 0 3 -1 1 -1 60 0 0 0 1 -1 2 1 55 0 0 0 0 -1", "cs 6 1", "cs 7 1"});
  const std::string kHalf =
      "cs 0 \"\\mapname\\mp_beach\\protocol\\60\\g_gametype\\6\\timelimit\\0.5\\gamename\\wolfmp"
      "\\sv_hostname\\^1Bunker\"";
  // The same map again, nothing told but the clock; the board of the round before still lies there.
  m.tape.now.player.persistant[0] = 0;
  const std::string again = std::to_string(10000 + m.tape.now.player.command_time - 10000 + 50);
  m.run(12, {"cs 13 " + again, "cs 36 \"gamestate\\0\\g_currentRound\\1\"", "cs 6 0", "cs 7 0",
             "cs 24 \"status\\0\"", kHalf});
  m.dies(0, 2, 18);
  m.ends(
      1, 1,
      {"scores 3 0 1 2 1 55 0 0 0 0 -1 0 0 41 0 0 0 3 -1 1 0 60 0 0 0 1 -1", "cs 6 0", "cs 7 1"});
  return read(m.tape.file, "beach.dm_60");
}

}  // namespace

TEST(a_stopwatchs_two_rounds_are_two_matches_with_their_own_figures) {
  const md::Demo d = both_rounds();
  CHECK(d.game == "rtcw" && md::known(d.recording).type == "dm_60");
  CHECK(md::known(d.recording).view == "player" && !d.mod);
  CHECK(md::known(d.server).name == "Bunker");
  CHECK(md::known(d.players).size() == 3 && !md::known(d.players).at(0).colors);
  const auto& all = md::known(d.matches);
  CHECK_MSG(all.size() == 2, std::to_string(all.size()));
  if (all.size() != 2) return;

  const md::Match& first = all[0];
  CHECK(first.map == "mp_beach" && first.map_title == "Beach Invasion");
  CHECK(first.mode == "objective" && first.mode_name == "Stopwatch");
  CHECK(md::known(first.limits).time_ms == 60000);
  CHECK(!first.cut_start && !first.cut_end && first.end == "limit");
  CHECK(md::known(first.winner).team == "axis");
  CHECK(md::known(first.teams).size() == 2);
  const md::MatchPlayer& hans = of(d, first, "Hans");
  CHECK(hans.team == "axis" && hans.score == 2 && hans.ping_ms == 41 && hans.deaths == 1);
  CHECK(md::known(hans.stats).kills == 2 && weapon(hans, "mp40").kills == 1);
  CHECK(weapon(hans, "grenade").kills == 1 && weapon(hans, "knife").deaths == 1);
  CHECK(hans.role == "lieutenant" && hans.more.empty());
  const md::MatchPlayer& fritz = of(d, first, "Fritz");
  CHECK(fritz.score == -1 && md::known(fritz.stats).world_deaths == 1);
  CHECK(md::known(fritz.stats).suicides == 0 && fritz.role == "medic");
  const md::MatchPlayer& joe = of(d, first, "Joe");
  CHECK(joe.deaths == 2 && !joe.role);  // the other side's class is not told

  const md::Match& second = all[1];
  CHECK(md::known(second.winner).team == "allies");
  CHECK(of(d, second, "Joe").score == 1 && of(d, second, "Hans").score == 0);
  CHECK(weapon(of(d, second, "Joe"), "thompson").kills == 1);
  CHECK(md::known(second.teams).at(0).name == "allies" && md::known(second.teams).at(0).score == 1);
}

TEST(a_stopwatch_tells_its_round_the_time_to_beat_and_what_was_done) {
  const md::Demo d = both_rounds();
  const auto& all = md::known(d.matches);
  CHECK(all.size() == 2);
  if (all.size() != 2) return;
  const md::Round one = md::known(all[0].round), two = md::known(all[1].round);
  CHECK(one.number == 1 && one.of == 2 && !one.beat_ms);
  CHECK(two.number == 2 && two.of == 2 && two.beat_ms == 30000);
  const auto& tasks = md::known(all[0].objectives);
  CHECK(tasks.size() == 1 && tasks[0].name == "Breach the wall" && tasks[0].team == "allies");
  CHECK(tasks[0].done == true && tasks[0].done_ms > all[0].start_ms);
  CHECK(tasks[0].done_ms <= all[0].end_ms);
  CHECK(md::known(all[1].objectives).at(0).done == false);
}

TEST(a_recording_begun_in_the_middle_counts_nothing_as_whole) {
  Match m(-60000);
  m.run(12);
  m.dies(2, 0, 17);
  m.run(1);
  const md::Demo d = read(m.tape.file, "late.dm_60");
  const auto& all = md::known(d.matches);
  CHECK(all.size() == 1);
  if (all.size() != 1) return;
  CHECK(all[0].cut_start == true && all[0].cut_end == true && !all[0].winner && !all[0].end);
  CHECK(!of(d, all[0], "Joe").deaths && !of(d, all[0], "Joe").score);
}

TEST(a_wait_for_players_is_no_match) {
  Match m;
  m.tape.game.strings[36] = "gamestate\\4";
  m.tape.file.clear();
  m.tape.begin();
  m.run(20);
  CHECK(md::known(read(m.tape.file, "wait.dm_60").matches).empty());
}

TEST(a_campaigns_level_has_its_skill_its_tally_and_no_scores) {
  rtcw_tape::Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[0] += "\\g_gameskill\\2";
  t.game.strings[3] = "Village";
  t.game.strings[23] = "s=,0,1,5,2,3,1,4,5,9,1";
  t.game.strings[544] = "n\\Blazkowicz\\t\\0";
  t.begin();
  for (int n = 0; n < 300; ++n) t.tick();
  t.now.player.stats[gc::kRtcwStatHealth] = 0;
  t.tick();
  t.game.strings[0] = "\\mapname\\crypt1\\protocol\\49\\g_gameskill\\2";
  t.now.player.stats[gc::kRtcwStatHealth] = 100;
  t.begin();
  for (int n = 0; n < 300; ++n) t.tick();

  const md::Demo d = read(t.file, "village.dm_49");
  CHECK(md::known(d.recording).type == "dm_49" && !d.server);
  CHECK(md::known(d.players).size() == 1 && md::known(d.players).at(0).name == "Blazkowicz");
  const auto& all = md::known(d.matches);
  CHECK_MSG(all.size() == 2, std::to_string(all.size()));
  if (all.size() != 2) return;
  CHECK(all[0].map == "village1" && all[0].mode == "single" && all[0].end == "completed");
  const md::Level level = md::known(all[0].level);
  CHECK(level.skill == 2 && level.secrets == 1 && level.secrets_total == 4 && !level.monsters);
  CHECK(level.objectives == 2 && level.objectives_total && level.more.empty());
  CHECK(level.treasure_total == 9);
  CHECK(!all[0].teams && !of(d, all[0], "Blazkowicz").score);
  CHECK(of(d, all[0], "Blazkowicz").deaths == 1);
}

TEST(an_objective_is_the_task_of_the_side_that_began_without_it) {
  namespace net = shooters_edge::net;
  const net::RtcwTask gate{
      .brief = {"Destroy the gate", "Guard the gate"}, .began = 1, .holder = 1};
  const md::Objective axis = net::rtcw_objective_told(gate, 0);  // the defenders' own task
  CHECK(axis.name == "Destroy the gate" && axis.team == "axis" && axis.done == false);
  net::RtcwTask bunker{.brief = {"Hold the bunker", "Take the bunker"}, .began = -1, .holder = 0};
  CHECK(net::rtcw_objective_told(bunker, 0).team == "allies");
  CHECK(net::rtcw_objective_told(bunker, 0).done == false);
  bunker.holder = 1;
  bunker.changed_ms = 7000;
  CHECK(net::rtcw_objective_told(bunker, 0).done_ms == 7000);
  // A flag anyone may take, and one that nobody has.
  const net::RtcwTask flag{.brief = {"Take the hill", "Take the hill"}, .began = -1, .holder = 0};
  CHECK(net::rtcw_objective_told(flag, 0).team == "axis" &&
        net::rtcw_objective_told(flag, 0).done == true);
  const net::RtcwTask free{.brief = {"Hill A", "Hill A"}, .began = 0, .holder = -1};
  CHECK(!net::rtcw_objective_told(free, -1).team &&
        net::rtcw_objective_told(free, -1).done == false);
  // Of a round already going only the name is sure.
  const net::RtcwTask late{.brief = {"Hold the wall", "Breach the wall"}, .began = {}, .holder = 1};
  const md::Objective told = net::rtcw_objective_told(late, 0);
  CHECK(told.name == "Breach the wall" && !told.team && !told.done);
}

TEST(a_recording_says_when_it_began) {
  Match m;
  ge::classic::mark_game_state_start(m.tape.file, 0, "//start 2026-12-30T22:37:33Z\n");
  m.run(12);
  CHECK(read(m.tape.file, "dated.dm_60").start == "2026-12-30T22:37:33Z");
}

TEST(a_cause_of_death_is_a_weapon_or_none) {
  CHECK(shooters_edge::net::rtcw_metadata_weapon(17) == "mp40" &&
        shooters_edge::net::rtcw_metadata_weapon(44) == "dynamite");
  CHECK(shooters_edge::net::rtcw_metadata_weapon(gc::kRtcwMpDeathAirstrike) == "support_fire");
  CHECK(shooters_edge::net::rtcw_metadata_weapon(gc::kRtcwMpDeathWater).empty());
}
