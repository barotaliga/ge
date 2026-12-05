// EVERY MATCH RECORDED BY ITSELF (docs/servers.md § Every match kept): with `sv_autorecord 1` the
// dedicated server starts a recording (record.hpp) at the frame after the match's phase
// (ServerGame::phase) turns to the match, the first its viewers see of it (a map restarted for the
// match shows from there), and finishes it when the phase leaves it, so each match is its own
// replay file from its first frame to its last, with nothing of the warmup or the scores after it.
// A game with no phases is in its match from the start: its one recording runs to the server's
// stop.
//
//   after each server_frame(server):
//     switch (match_record_frame(m, server, error)) {
//       case MatchRecord::started:  open the file;  write record_fresh(m.rec)
//       case MatchRecord::recording:                write record_fresh(m.rec)
//       case MatchRecord::finished: write record_fresh(m.rec); close the file
//     }
//   at the server's stop: match_record_stop(m, server), then write and close as finished
//
// A CLAN FIGHT KEPT TOGETHER (`series_keep`): a match finished with the same line-up as the one
// before it (the same sides, each with the same players: `match_lineup` of the game's match
// report), begun within `kSeriesGapUs` of that one's end, joins it in one demo series
// (engine/replay/series.hpp): the second match turns the two files into `<first>.geds` and every
// later one is added to it, the loose `.ged` files removed once the series holds them. Another
// line-up starts afresh. With `sv_autorecord 2` every match stays a file of its own.
//
// THE FILE'S NAME: while the match is recorded, the map and when it began, in the server's own
// clock's words a person can sort, `<map>-<YYYYMMDD>-<HHMMSS>.ged` (`match_record_name`), under
// the game folder's `demos/`. When it ends the file takes its name from `demo_name_multiview`
// (replay/demo_name.hpp; `match_name_file`), the sides and players read off the match's report
// (`match_name_facts`), `sv_demo_prefix` and `sv_demo_suffix` round it and _2, _3... when the name
// is taken; a series takes its first match's name.
//
// ge:summary Every match recorded by itself: a recording from the match's start to its end
// ge:keywords autorecord sv_autorecord match-record per-match recording phase-events demos
// ge:keywords match_record_frame match_record_name record-each-match series_keep match_lineup
// ge:keywords clan-fight demo-series geds line-up match_name_facts match_name_file
// ge:skill replay net
// ge:test tests/server_autorecord_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "net/report.hpp"
#include "replay/demo_name.hpp"
#include "server/demo_folder.hpp"
#include "server/record.hpp"
#include "server/server.hpp"

namespace ge::server {

enum class MatchRecord : uint8_t { none, started, recording, finished, failed };

struct MatchRecorder {
  int keyframe_seconds = 10;  // each match's recording keyframes this often
  Recording rec;
  bool on = false;
  LobbyPhase last = LobbyPhase::warmup;  // the phase the last frame left
  bool due = false;                      // the phase turned to the match: begin at the next frame
  int64_t started_us = 0;                // the server's clock at the match's start
  uint64_t matches = 0;                  // matches recorded whole so far
};

// After each server frame: a recording begun when the phase turned to the match, the frame added
// while one runs, finished when the phase left it. `failed` with `error` when the game has no
// broadcast (the recorder then stays off until the next match).
MatchRecord match_record_frame(MatchRecorder& m, const Server& s, std::string& error);
// The server stops: a match still recording is finished (true when there was one).
bool match_record_stop(MatchRecorder& m, const Server& s);
// `<map>-<YYYYMMDD>-<HHMMSS>.ged` for a match on `map` begun at `unix_s` (UTC).
std::string match_record_name(const std::string& map, int64_t unix_s);

// What a match's name is made of: its report's mode, map, server and sides (a team game's teams,
// else one side per player), or with no report (`r` null) the map and the start alone. `unix_s`
// is when it began, named in the server's local time.
replay::DemoNameFacts match_name_facts(const net::MatchReport* r, const std::string& map,
                                       int64_t unix_s, const std::string& game,
                                       const std::string& server);
// The finished match's file at `path` renamed to `tmpl` filled from `facts`, the folder's prefix
// and suffix round it and a number added when the name is taken; `path` then names it. False with
// `error` when it cannot be renamed (the file keeps its name).
bool match_name_file(std::string& path, std::string_view tmpl, const DemoFolder& folder,
                     const replay::DemoNameFacts& facts, std::string& error);

// The line-up a match report names: each side's players, sorted, the sides sorted, as text
// ("blue: ann, bob | red: cid, dan"; a match without teams: "ann, bob"); "" with no players.
std::string match_lineup(const net::MatchReport& r);
// The series' title for a line-up's report: its sides' names, or its players', with " vs ".
std::string match_lineup_title(const net::MatchReport& r);

inline constexpr int64_t kSeriesGapUs = int64_t{30} * 60 * 1000000;  // a match's end to the next's

struct SeriesKeeper {
  std::string lineup;  // the last match's ("": none kept)
  std::string title;
  std::string loose;   // its file while it is alone
  std::string series;  // the series' file once there are two ("": none yet)
  int64_t ended_us = 0;
  int entries = 0;
};

// The match just finished, its file at `ged_path`, its line-up `lineup` and its title, ended at
// `now_us`: joined to the last match's series when the line-ups match within the gap, else kept
// as the first of a new one. `said` is the line to print ("" for none); false with `error` when a
// file could not be read or written (the loose files are then left as they were).
bool series_keep(SeriesKeeper& k, const std::string& ged_path, const std::string& lineup,
                 const std::string& title, int64_t now_us, std::string& said, std::string& error);

}  // namespace ge::server
