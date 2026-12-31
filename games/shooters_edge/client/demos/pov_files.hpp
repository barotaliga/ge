// EVERY PLAYER'S OWN RECORDING, AS FILES (`sv_demo_pov 1`): what the Quake II and Quake III Arena
// servers share once a player's recording is whole (games/q2/net/q2_pov_record.hpp,
// games/q3/net/q3_pov_record.hpp). One file a connection in the demo folder's `pov` folder, named
// by the server's `demo_name_pov` as QuakeWorld's are (replay/demo_name.hpp; `_2`, `_3` after a
// name already taken), packed for the demo master as it closes (demo_done.hpp). With no folder the
// files are kept in `finished` (tests, labs).
//
//   pov_plain(name)                            a player's name with its coloured letters plain
//   pov_add_side(facts, player, team)          a player put on his side of the name's facts
//   pov_left(left, player, team, now_s)        a player whose recording ended, kept for the others'
//   pov_add_left(facts, left, since_s, now_s)  those who left with him, put on their sides
//   pov_stem(f, facts)                         a file's name without its extension
//   pov_files_write(f, slot, stem, ext, bytes) a finished recording written and queued
//   pov_files_take(f, path)                    the next packed file for the demo master
//
// ge:summary Every player's own recording as files: names, the pov folder, the demo master's queue
// ge:keywords sv_demo_pov pov client-recording every-player per-player file-name demo-master
// ge:skill replay shooter
// ge:test tests/shooters_edge_q2_pov_record_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "replay/demo_name.hpp"
#include "shooters_edge/client/demos/demo_done.hpp"

namespace shooters_edge::client {

struct PovFinished {
  std::string name;  // the file's name, extension included
  int slot = -1;
  std::vector<uint8_t> bytes;
};

// A MATCH'S PLAYERS LEAVE ONE BY ONE, the server's stop or a finished duel alike, so the last
// file to end would name nobody but its own player ("solo"). A player gone at most this long ago
// still counts for the files that end after his.
inline constexpr int64_t kPovTogetherS = 30;

struct PovLeft {
  std::string player, team;
  int64_t unix_s = 0;
};

struct PovFiles {
  std::string dir;            // the demo folder's pov folder; empty: kept in `finished`
  std::string name_template;  // demo_name_pov ("": its default)
  std::vector<PovFinished> finished;
  std::vector<std::string> errors;  // lines for the server console, taken by the game
  std::vector<PovLeft> left;
  DemoDone done;
  int64_t files = 0, bytes = 0;
};

// A player's name as plain letters: the coloured half read as the plain one, the rest kept for
// the template's own cleaning.
std::string pov_plain(const std::string& name);

// `player` on the side `team` names (with teams), else on a side of his own; a side met before
// takes him.
void pov_add_side(ge::replay::DemoNameFacts& facts, const std::string& player,
                  const std::string& team);

// `player` of `team` left at `now_s` (the server's date): kept for `kPovTogetherS`.
void pov_left(std::vector<PovLeft>& left, const std::string& player, const std::string& team,
              int64_t now_s);

// Everyone in `left` who was still there after `since_s` (when the recording began) and went at
// most `kPovTogetherS` before `now_s`, on his side of `facts`; one named there already is left out.
void pov_add_left(ge::replay::DemoNameFacts& facts, const std::vector<PovLeft>& left,
                  int64_t since_s, int64_t now_s);

// The file's name without its extension: `f.name_template` (else demo_name_pov's default) filled
// from `facts`.
std::string pov_stem(const PovFiles& f, const ge::replay::DemoNameFacts& facts);

// A finished recording: on disk under `stem` + `ext` (a free name), packed and queued for the
// demo master; or kept in `finished` with no folder.
void pov_files_write(PovFiles& f, int slot, const std::string& stem, const std::string& ext,
                     std::vector<uint8_t> bytes);

// The next packed file for the demo master (false: none).
bool pov_files_take(PovFiles& f, std::string& path);

}  // namespace shooters_edge::client
