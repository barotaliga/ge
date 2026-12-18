// A MATCH'S NAME for its recording (`easyrecord`, the automatic recording of a match joined): the
// engine's template `demo_name_pov` (engine/replay/demo_name.hpp:
// `{date}_{versus}_{map}_pov-{player}`, 1998-08-07_clan9_vs_deathrow_e1m2_pov-niko) filled from the
// match's facts: the sides (the teams, or each player without teamplay), you, the map, the game
// folder and the kind's word as `{mode}`.
//
// - **The kind**, the first that fits: no players: empty; game folder `qw` and the server info's
//   `race` naming the map: race; one player: solo; a Team Fortress game: tf duel with two players,
//   unknown with fewer than two teams, else tf clan war; a game folder holding `arena`: arena;
//   deathmatch 0: coop; two players: duel when teamplay is 0 or they are on two teams, else
//   unknown; teamplay 0 or no team over one player: ffa; more than two teams: multiteam, fewer:
//   unknown; two teams: their bigger one's size 2 is 2on2, 3 is 3on3, 4 is 4on4, else tdm. Teams
//   are the players' team words (an empty one a team, but never the bigger).
// - **Cleaning**: each name is folded to plain letters and every character a file name cannot hold
//   (below space, space, `\ / ? * : < > " |`) becomes `_`, a run of them one `_`; then the whole
//   name the same way except that spaces stay and `/` makes folders (a `\` turns into `/`, a
//   leading `/` goes).
// - **The file**: `<name>.<ext>`, or `<name>_2`, `<name>_3`... the first whose name is free in each
//   extension asked about.
//
// ge:summary A match's recording name: its kind and its facts in the engine's demo_name_pov
// ge:keywords match-name easyrecord matchname matchtype duel 2on2 4on4
// ge:keywords tdm ffa coop race arena auto-record file-number demo_name_pov demo-name-template
// ge:skill shooter replay
// ge:test tests/shooters_edge_match_name_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"

namespace ge::replay {
struct DemoNameFacts;  // replay/demo_name.hpp
}

namespace shooters_edge::client {

struct NamedPlayer {
  std::string name, team;
  bool spectator = false;
};

struct MatchFacts {
  std::vector<NamedPlayer> players;  // in slot order, spectators among them
  int me = -1;                       // your slot (-1: unknown)
  bool spectating = false;
  bool race = false;      // the server info's `race` names the map
  bool fortress = false;  // a Team Fortress game
  std::string map, gamedir;
  int teamplay = 0, timelimit = 0, fraglimit = 0, deathmatch = 1;
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;  // local, at the start
};

// The kind's word, as `$matchtype` says it: "" (empty), race, solo, tfduel, tfclanwar, arena,
// coop, duel, ffa, multiteam, 2on2, 3on3, 4on4, tdm or unknown.
std::string match_type(const MatchFacts& f);
// A name's characters made fit for a file (above): `path` keeps spaces and folders.
std::string clean_match_text(std::string_view text, bool path);
// The facts as the engine's template reads them: the sides are the teams (or each player with
// teamplay 0), the pov is you, the mode the kind's word.
ge::replay::DemoNameFacts demo_name_facts(const MatchFacts& f);
// The match's whole name: `demo_name_pov` (`setting_of` the setting's value) filled.
std::string match_name(const MatchFacts& f,
                       const std::function<std::string(const std::string& setting)>& setting_of);
// `<name>`, else `<name>_2`, `<name>_3`..., the first free in `folder` for every one of `exts` (""
// when even `<name>_999` is taken).
std::string free_match_file(const std::filesystem::path& folder, const std::string& name,
                            const std::vector<std::string>& exts);
// `<stem>` and a number of `digits` digits, the first free in `folder` for every one of `exts`
// (demo0000 for "demo" and 4; "" when every number is taken).
std::string free_numbered_file(const std::filesystem::path& folder, const std::string& stem,
                               int digits, const std::vector<std::string>& exts);

// The engine's templates (`demo_name_pov`, `demo_name_multiview`) and the automatic recording's
// settings (`match_auto_record`, `match_auto_minlength`, `match_auto_spectating`), in the classic
// layer.
void add_match_cvars(ge::console::Console& con);

}  // namespace shooters_edge::client
