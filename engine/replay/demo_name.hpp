// A RECORDING'S NAME FROM A TEMPLATE (docs/replays.md § A recording's name): every recording a
// game or a server keeps is named by a template the player sets (`demo_name_pov` for one player's
// view, `demo_name_multiview` for every player's; defaults in demo_name_defaults.hpp), its {words}
// filled from the match:
//
//   {date} 2026-11-15   {time} 21-04-09   {year} {month} {day} {hour} {minute} {second}
//   {map} {game} {mode} {server}   {player} the recording's player   {pov} pov-<player> or
//   multiview {team} the player's side   {enemy} the first other side   {teams} every side, joined
//   _vs_ {versus} what a person calls the match: clan9_vs_deathrow (teams, the player's first),
//            nikodemus_vs_ranger (two players, no teams), ffa (three or more), solo (one)
//
// {mode} is the game's own word (duel, tdm, ctf) when it says one, else read off the sides: 4on4,
// 1on1, ffa, solo; "" when nothing tells. A word that comes out empty leaves nothing (the `_`s
// round it fold into one), a word already said by {versus} (ffa, solo) is not said again, and a
// part in [square brackets] is left out whole when any word in it is empty. An unknown {word}
// stays as written. Every value becomes letters, digits, `-` and `.` (anything else `_`), and the
// whole name keeps only what a file name may hold on every platform, capped at kDemoNameMax.
//
//   DemoNameFacts f;  f.unix_s = now;  f.utc_offset_s = local_utc_offset(now);
//   f.map = "e1m2";  f.pov = "nikodemus";  f.teams = true;
//   f.sides = {{"clan9", {"nikodemus", "sid"}}, {"deathrow", {"ranger", "bj"}}};
//   const std::string stem = fill_demo_name(kDemoNamePov, f);   //
//   ..._clan9_vs_deathrow_e1m2_2on2_pov-nikodemus const std::string free = free_demo_name(dir,
//   stem, {".ged"});  // stem, else stem_2, stem_3...
//
// ge:summary A recording's file name from a template of {words} filled from the match
// ge:keywords demo-name recording-name fill_demo_name free_demo_name demo-name-facts versus pov
// ge:keywords multiview demo_name_pov demo_name_multiview template placeholders unique-suffix
// ge:keywords local_utc_offset add_demo_name_cvars demo_clock date-time file-name-cleaning
// ge:keywords mode-word nonn
// ge:skill replay
// ge:test tests/replay_demo_name_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "replay/demo_name_defaults.hpp"

namespace ge::replay {

inline constexpr size_t kDemoNameMax = 120;  // characters, before the extension

struct DemoSide {
  std::string name;                  // the team's, or the player's in a game without teams
  std::vector<std::string> players;  // its players, as the game names them
};

struct DemoNameFacts {
  int64_t unix_s = 0;        // when the recording began (Unix seconds)
  int64_t utc_offset_s = 0;  // the zone the date is told in, seconds east of UTC
  std::string map, game, mode, server;
  std::string pov;              // the recording's player ("": every player's, a multiview)
  bool teams = false;           // the sides are teams (else each side is one player, named by them)
  std::vector<DemoSide> sides;  // the pov's side first when the game knows it
};

// The template filled from `facts`: a file's stem (no folder, no extension), never empty ("demo"
// when nothing is left).
std::string fill_demo_name(std::string_view tmpl, const DemoNameFacts& facts);

// {mode} as `facts` give it: the game's word, else NonN for two teams, 1on1 for two players,
// ffa for three or more, solo for one, "" when nothing tells.
std::string demo_name_mode(const DemoNameFacts& facts);

// {versus} as `facts` give it (uncleaned): clan9_vs_deathrow, a_vs_b, ffa, solo or "".
std::string demo_name_versus(const DemoNameFacts& facts);

// `dir`/`stem` + each extension, the first of stem, stem_2, stem_3... free for every extension in
// `extensions` (a recording that may become a series takes both `.ged` and `.geds`).
std::string free_demo_name(const std::filesystem::path& dir, std::string_view stem,
                           std::initializer_list<std::string_view> extensions);

// A moment as a calendar's words, at a zone's offset.
struct DemoClock {
  int64_t year = 1970;
  int month = 1, day = 1, hour = 0, minute = 0, second = 0;
};
DemoClock demo_clock(int64_t unix_s, int64_t utc_offset_s);

// The two settings, `demo_name_pov` and `demo_name_multiview`, bound to `pov` and `multiview`
// with the defaults and words of demo_name_defaults.hpp, at the tier `flags` (a client's
// console::kArchive, a server's console::kServer). A field that already holds text keeps it as
// the fallback; an empty one takes the default.
void add_demo_name_cvars(console::Cvars& cvars, uint32_t flags, std::string* pov,
                         std::string* multiview);

// The machine's local zone at `unix_s`, seconds east of UTC (0 when the C library cannot say).
int64_t local_utc_offset(int64_t unix_s);

}  // namespace ge::replay
