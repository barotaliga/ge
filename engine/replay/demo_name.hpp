// A DEMO'S FILE NAME FROM A TEMPLATE (docs/replays.md § A demo's name): what a recording is of
// (when, the map, the sides and who it is seen by) filled into the player's or the server's own
// pattern, so a folder of demos sorts and reads at a glance:
//
//   demo_name_pov        {date}_{versus}_{map}_{mode}_pov-{player}
//                        1998-08-07_clan9_vs_deathrow_e1m2_4on4_pov-niko
//   demo_name_multiview  {date}_{versus}_{map}_{mode}_multiview
//                        1998-08-07_clan9_vs_deathrow_e1m2_4on4_multiview
//
// The words: {date} YYYY-MM-DD, {time} HH-MM-SS, {year} {month} {day} {hour} {minute} {second}
// (local time: the facts' own offset from UTC), {map} {game} {server}, {mode} (the game's word,
// else the sides' sizes: 4on4, 1on1, or ffa for three or more without teams), {player} the one
// the demo is seen by, {team} that player's side, {enemy} the first other side, {teams} every
// side joined by _vs_, {versus} (a team game: the sides, the player's first; two players without
// teams: me_vs_them; three or more: ffa; one: solo), {pov} pov-<player> or multiview. A part in
// [square brackets] is dropped whole when a word in it is empty; an unknown {word} stays as it is.
// Each value is cleaned to letters, digits, '-' and '.' (anything else '_'), runs of '_' folded,
// the name capped at kDemoNameMost characters; free_demo_name adds _2, _3... when one is taken.
//
// ge:summary A demo's file name from a template: date, map, sides, player; cleaned and made unique
// ge:keywords demo-name demo_name_pov demo_name_multiview fill_demo_name free_demo_name
// ge:keywords demo-file-name recording-name pov multiview versus template placeholders
// ge:keywords add_demo_name_cvars demo_name_part
// ge:skill replay
// ge:test tests/replay_demo_name_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "replay/demo_name_defaults.hpp"

namespace ge::replay {

inline constexpr size_t kDemoNameMost = 120;  // a name's most characters, before its extension

// One side of a match: a team and its players, or (a game without teams) one player.
struct DemoSide {
  std::string name;
  std::vector<std::string> players;
};

// What a recording is of.
struct DemoNameFacts {
  int64_t unix_s = 0;        // when it began
  int32_t utc_offset_s = 0;  // the local clock's offset from UTC then (local_utc_offset)
  std::string map, game, server;
  std::string mode;             // the game's mode word ("": read off the sides, 4on4, 1on1, ffa)
  std::string pov;              // the player it is seen by ("": every player, a multiview demo)
  bool teams = false;           // the sides are teams (else one side per player)
  std::vector<DemoSide> sides;  // in any order: the pov's side goes first by itself
};

// `tmpl` filled from `facts`, cleaned and capped ("demo" when nothing is left).
std::string fill_demo_name(std::string_view tmpl, const DemoNameFacts& facts);

// One value as a file name's part: letters, digits, '-' and '.' kept, anything else '_', runs of
// '_' folded, '_' '-' '.' trimmed off both ends.
std::string demo_name_part(std::string_view value);

// `stem` when no `dir`/`stem`+ext exists for any of `extensions`, else `stem_2`, `stem_3`...
std::string free_demo_name(const std::filesystem::path& dir, std::string_view stem,
                           std::span<const std::string_view> extensions);

// The local clock's offset from UTC at `unix_s`, in seconds (0 when it cannot be read).
int32_t local_utc_offset(int64_t unix_s);

// The two settings (`demo_name_pov`, `demo_name_multiview`) with `flags` (a player's kArchive, a
// server's kServer), each written to its field when one is given.
void add_demo_name_cvars(console::Cvars& cvars, uint32_t flags, std::string* pov = nullptr,
                         std::string* multiview = nullptr);

}  // namespace ge::replay
