// THE HUB'S DEMO ARCHIVE (docs/hub.md § The archive): replay files (version 2, `.ged`,
// engine/replay/stream.hpp) kept by the SHA-256 of their bytes under a three-character fan-out
// (`d/abc/abc….ged`), so a demo has one name everywhere, the same demo from two places is kept
// once, and every file is immutable. A demo's row is what its header and trailer say (the hub's
// meta words, below), never what a file name says. The operator's own facts about a demo (when it
// came, its tags) are the one file the archive writes beside them, `archive.tsv`.
//
// THE HUB'S META WORDS: a recorder that wants its demos found writes these keys in the header's
// meta (a key may repeat): `map`, `mode`, `server` (its name), `start` (Unix seconds), `title`,
// `team` (a team's name), `player` ("name" or "name<TAB>team"), `tag`, `variant` (which of the
// game's own games it is of, for a game that plays several: "q2"), `format` (the recording's kind
// inside, the game's word); and in the trailer's final
// meta: `duration_ms`, `score` ("name<TAB>score"), `team_score` ("team<TAB>score"), and `report`
// (the closing summary: the match report's bytes in hex, net/report.hpp), whose id, start and
// server join the demo to the match the hub keeps. Anything else is the game's and kept unread.
//
// RUNS. A game whose runs are kept as input logs (engine/play/inputs.hpp's text, `ge-inputs` on its
// first line: the setup and every step's input, a few kilobytes) has them archived beside the
// demos the same way: by the SHA-256 of their bytes under `r/abc/abc….inputs`, one row each, found
// by the same search and watched with the viewer's `--run`. The row is the game's to read
// (`Archive::run_row`, from `HubSpec::run_row`): an input log carries no meta words, so the game
// names its map, mode and racers, and their times, from the setup and the run played out. A hub
// whose game reads none refuses a run.
//
// Files come in through `archive_add` (bytes) or the inbox: every `.ged` (or `.inputs`) an
// operator's recorder drops in `<dir>/inbox/` is taken by `archive_ingest`. Search is the Demos
// page's: by mode, map, player (any part of a name, any case), team, tag, server and age, newest
// first, 15 a page. Retention drops the oldest untagged demos past a size or an age. The index
// lives in memory and is rebuilt from the files when the hub starts (docs/hub.md § Decisions).
//
// ge:summary The hub's demo archive: replay files by SHA-256, rows from their meta, search, inbox
// ge:keywords hub archive demo demos sha256 fan-out search player map mode tag retention inbox
// ge:keywords replay-v2 meta-words index page run runs input-log run_row row_path
// ge:skill net
// ge:test tests/hub_archive_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hub/api.hpp"

namespace ge::hub {

constexpr int kDemosPerPage = 15;
constexpr int kMostPerPage = 500;  // `?per=` a program reading the whole archive asks (a TV node)

struct DemoPlayer {
  std::string name, team;
  int32_t score = 0;
  bool scored = false;  // the trailer gave a score
};

struct DemoTeam {
  std::string name;
  int32_t score = 0;
  bool scored = false;
};

// A picture inside the recording (demo_pictures.hpp), by its place there.
struct DemoPicture {
  int64_t time_ms = 0;
  int width = 0, height = 0;
  bool result = false;  // the closing scores; else a moment of the match
  std::string text;
};

struct DemoRow {
  std::string sha;  // 64 lower-case hex characters
  std::string game;
  int32_t game_version = 0;
  std::string map, mode, server, title;
  std::string variant, format;  // the header's `variant` and `format` ("" none)
  int64_t start_s = 0;          // the header's `start`; the time it came when the header has none
  int64_t duration_ms = -1;     // -1: no trailer (a live stream cut short)
  int64_t size = 0;
  int64_t added_s = 0;
  std::vector<DemoPlayer> players;
  std::vector<DemoTeam> teams;
  std::vector<std::string> tags;  // the header's and the operator's
  bool radar = false;             // the file has a radar track: the hub can draw its map
  bool run = false;  // a run's input log (`r/…/.inputs`), watched with the viewer's `--run`
  // The trailer's closing summary (`report`, net/report.hpp): the match's id, start and server,
  // which join the demo to the hub's match (account/matches.hpp). report_id 0: none.
  uint64_t report_id = 0;
  int64_t report_start_s = 0;
  std::string report_server;
  std::vector<DemoPicture> pictures;
};

struct ArchiveStats {
  uint64_t added = 0, duplicates = 0, refused = 0, pruned = 0;
};

// A game's reader of a run's input log: the row's map, mode, title, players and their scores
// (`score` as the game's HubSpec counts it), and `duration_ms`. False with the reason in `error`
// (another game's log, a damaged one).
using RunReader =
    std::function<bool(std::span<const uint8_t> log, DemoRow& out, std::string& error)>;

// The first word of an input log's text, which tells a run from a replay file.
inline constexpr std::string_view kRunMagic = "ge-inputs ";

struct Archive {
  std::string dir;    // "" when the hub keeps no archive
  RunReader run_row;  // unset: runs are refused (kept across `archive_open`)
  // The rows the search shows (config.hpp's `hub_games`): unset all. Kept across `archive_open`;
  // a row it passes by is still kept, found by its hash and shown again when the set changes.
  std::function<bool(const DemoRow&)> shown;
  // Which of a hub's several games plays a row (`HubSpec::demo_game`), told with it as `plays`:
  // unset, or "", when there is nothing to tell. Kept across `archive_open`.
  std::function<std::string(const DemoRow&)> plays;
  std::vector<DemoRow> rows;  // newest first (start, then the hash)
  int64_t bytes = 0;
  ArchiveStats stats;
};

// The archive in `dir` opened (made when missing), its rows read from the files under `d/`.
// False with the reason in `error` (the directory cannot be made or read).
bool archive_open(Archive& a, const std::string& dir, std::string& error);

// What `archive_add` did.
enum class AddResult : uint8_t { added, duplicate, refused };

// One replay file's bytes kept: hashed, read, written under `d/` and indexed. A file that is not a
// version 2 replay is refused with the reason in `error`; one already kept is a duplicate (its
// operator tags merged). `row` (when given) is its row.
AddResult archive_add(Archive& a, std::span<const uint8_t> bytes, int64_t now_s,
                      const std::vector<std::string>& tags, std::string& error,
                      DemoRow* row = nullptr);

// Every `.ged` and `.inputs` in `<dir>/inbox/` added and removed from there (a refused one is moved
// to
// `<dir>/inbox/refused/`). The number taken.
int archive_ingest(Archive& a, int64_t now_s, std::vector<std::string>& errors);

// The oldest untagged demos dropped while the archive is over `max_bytes` (0: no cap) or older
// than `max_age_s` (0: no limit). The number dropped.
int archive_prune(Archive& a, int64_t max_bytes, int64_t max_age_s, int64_t now_s);

// The row for a hash, or null.
const DemoRow* archive_find(const Archive& a, std::string_view sha);
// A demo's file under the archive, relative to its directory: "d/abc/abc….ged".
std::string archive_path(std::string_view sha);
// A row's file under the archive: a demo's as above, a run's "r/abc/abc….inputs".
std::string row_path(const DemoRow& r);
// A row read from a replay file's bytes alone (no hash, no times); false with `error`.
bool demo_row(std::span<const uint8_t> bytes, DemoRow& out, std::string& error);

struct DemoQuery {
  std::string mode, map, player, team, tag, server, plays;
  bool scores = false;  // the list tells each match's result
  int days = 0;         // 0: any age
  int page = 1;
  int per = kDemosPerPage;  // rows a page: the Demos page's 15, up to kMostPerPage for a reader
};

struct DemoPage {
  std::vector<const DemoRow*> rows;
  int total = 0, page = 1, pages = 1;
};

DemoQuery demo_query(std::string_view target);  // from a request's query string
DemoPage archive_search(const Archive& a, const DemoQuery& q, int64_t now_s);

// THE ARCHIVE'S PATHS (archive_api.cpp): `/v1/demos` (the search as JSON: rows, total, page,
// pages; the scores when asked for), `/v1/demos/{sha256}` (one demo's summary),
// `/d/{abc}/{sha256}.ged` (the file, cached a year), `/r/{abc}/{sha256}.inputs` (a run's) and
// `/d/{abc}/{sha256}.json` (its summary), `/d/{abc}/{sha256}-{n}.jpg` (a picture inside it,
// demo_pictures.hpp). True when `target` is one of them, with the answer in
// `out`; a hub with no archive (`a` null) answers them 404 with the flag to pass.
bool archive_answer(const Archive* a, std::string_view target, int64_t now_s, Answer& out);
std::string demo_json(const DemoRow& r, const std::string& plays = "");

}  // namespace ge::hub
