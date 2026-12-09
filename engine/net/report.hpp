// A FINISHED MATCH'S REPORT (docs/accounts.md § The match report): what a match leaves, the same
// record for every game. A server fills it when a match ends (engine/server's `ServerGame::
// match_report`); the master it reports to adds each logged-in player's part to the account's
// totals, the hub shows it, and a recorded match's replay file closes with it.
//
// The bytes (little endian; a string is a length u8 and its bytes, cut at kReportName; a number is
// a varint, signed ones zigzagged):
//   "geMR" version u8 (1), id u64, game, version, server, address, mode, map, demo_sha256,
//   start_s, duration_ms, ended u8, columns (count u8, each a name), teams (count u8, each name,
//   score, colour u32), players (count u8, each name, team, account u64, bot u8, score, frags,
//   deaths, suicides, team_kills, seconds, ping_min, ping_avg, ping_max, then one number per
//   column, then in version 2 and 3 `flagged`, then in version 3 the rivals: count u8, each the
//   other player's place in the list u8, damage given to them, damage taken from them)
// Version 2 is written only when a player is flagged and version 3 only when a player has rivals,
// so a match without either keeps version 1's bytes.
//
// THE RIVALS: each enemy a player hurt or was hurt by, with the damage each way (team mates and
// oneself are not rivals). From them a reader names who a player damaged most and who damaged them
// most (`report_most_damaged`, `report_most_damaged_by`); a master sums them per account
// (account/matches.hpp), so a logged-in player's rivals are kept across matches.
// A report past its limits (kReportPlayers, kReportTeams, kReportColumns) is refused by the
// writer, never cut: a report that says less than the match is worse than none. The reader refuses
// damage (a short record, a count past its limit, an unknown version) with what and where.
//
//   report_write(report, out, error) -> false when past a limit
//   report_read(bytes, size, out, error) -> false when damaged
//   report_text(report, out, error) / report_from_text(text, out, error)   the bytes as hex, the
//       value of a replay file's `report` meta word (the closing summary, docs/accounts.md)
//
// ge:summary A finished match's report: the match, its teams, its players and the game's columns
// ge:keywords match-report report_write report_read scoreboard frags deaths suicides team-kills
// ge:keywords account-totals game-columns closing-summary rivals most-damaged most-damaged-by
// ge:keywords damage-by-player report_most_damaged report_sort_players
// ge:skill net
// ge:test tests/net_report_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::net {

constexpr size_t kReportName = 64;  // a string's bytes kept (a SHA-256 in hex fits)
constexpr size_t kReportPlayers = 64, kReportTeams = 16, kReportColumns = 96;

enum class MatchEnd : uint8_t {
  limit,    // a frag or time limit, as the rules end a match
  forfeit,  // a side left
  broken    // broken off (the map changed by hand, the server stopped)
};
const char* match_end_name(MatchEnd e);

struct ReportTeam {
  std::string name;
  int64_t score = 0;
  uint32_t colour = 0;  // the game's own colour number
};

// An enemy a player traded damage with, by their place in `MatchReport::players`.
struct ReportRival {
  uint8_t player = 0;
  int64_t given = 0, taken = 0;  // damage dealt to them, and taken from them
  bool operator==(const ReportRival&) const = default;
};

struct ReportPlayer {
  std::string name, team;  // team "" without teams
  uint64_t account = 0;    // 0: a guest
  bool bot = false;
  int64_t score = 0, frags = 0, deaths = 0, suicides = 0, team_kills = 0;
  int64_t seconds = 0;                               // played
  int64_t ping_min = 0, ping_avg = 0, ping_max = 0;  // ms over the time played (0: not known)
  std::vector<int64_t> columns;                      // one per MatchReport::columns, in order
  // The server's anti-cheat verdict when it put this player out (net/guard.hpp's summary, a
  // line); "" for a clean player. A master trusting the server bans the account (accounts.md).
  std::string flagged;
  // The enemies they traded damage with, each once, in the order first met (version 3).
  std::vector<ReportRival> rivals;
};

struct MatchReport {
  uint64_t id = 0;  // the server's: its count of matches reported, mixed with its start
  std::string game, version, server, address, mode, map;
  std::string demo_sha256;  // hex, "" when not recorded
  int64_t start_s = 0;      // Unix seconds
  int64_t duration_ms = 0;
  MatchEnd ended = MatchEnd::limit;
  std::vector<std::string> columns;  // the game's own, named (its hub labels them)
  std::vector<ReportTeam> teams;
  std::vector<ReportPlayer> players;
};

// The rival `p` dealt the most damage to, and the one who dealt the most to `p` (the first of a
// tie), as a place in `r.players`; -1 when none.
int report_most_damaged(const ReportPlayer& p);
int report_most_damaged_by(const ReportPlayer& p);

// The players in the order a report lists them: the best score first, a tie by the fewer deaths,
// then by name, so the order is the same everywhere; each rival renamed to its new place.
void report_sort_players(MatchReport& r);

bool report_write(const MatchReport& r, std::vector<uint8_t>& out, std::string& error);
bool report_read(const uint8_t* data, size_t size, MatchReport& out, std::string& error);
// The bytes as lower-case hex, for a text field (a replay file's trailer meta); false past a limit.
bool report_text(const MatchReport& r, std::string& out, std::string& error);
// The hex read back; false when it is not hex or the bytes are damaged.
bool report_from_text(std::string_view text, MatchReport& out, std::string& error);

}  // namespace ge::net
