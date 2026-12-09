// THE MATCHES A MASTER KEEPS (docs/accounts.md § The match report): the reports game servers send
// it (net/report.hpp), the last few kept for the hub, and each account's totals per game and mode.
// Every report is kept and shown, but only one from a server whose key the master's owner trusts
// (`--trusted-servers`) adds to any account's totals: a server can say anything about its own
// matches. Totals are kept per game, mode, map and ping band (the player's average ping in the
// match: under 40, 80, 120 or 200 ms, or more), so a player's are read whole, for one map, for one
// mode, with some modes left out, or at a good ping only (`TotalsFilter`); the game's own columns
// (a weapon's hits, the damage given) are summed by name beside the common ones, but for one whose
// name ends `_max` (the longest streak), which keeps its largest, and one whose name ends `_min`
// (the tightest aim spread), which keeps its smallest known value (a negative one is unknown). A
// report is taken
// once by its server's key and id, so one sent again (its answer lost) counts once. A guest
// (account 0) and a bot add to no totals.
//
// RIVALS. A counted player's rivals in a report (the enemies they traded damage with,
// net/report.hpp) are summed into their totals beside the columns: a rival who was logged in by
// their account, a guest or a bot by the name they played under. `totals_most_damaged` and
// `totals_most_damaged_by` read who an account damaged most, and who damaged it most, over whatever
// the filter summed.
//
// THE LOG. Every report taken is a line appended to `log` (`report <server key> <bytes>`, both in
// hex), and every duo asked for is a `duo` line (ladder.hpp), which the master writes to its file
// and clears; reading the file back gives the same totals and ladders, counted by the trust the
// master has when it reads them.
//
//   matches_trust(m, key)                     a server's key the owner trusts
//   matches_add(m, server, report) -> Taken   new or again, counted or shown only
//   matches_ban(m, account, now_s)            the ban a counted report's flagged player earned
//   matches_line(m, line, error)              one log line read back
//   matches_duo_ask(m, asker, partner, name)  a duo for the two-on-two ladder (ladder.hpp)
//   totals_sum(m, account, filter)            an account's totals over what the filter keeps
//   totals_by_account(m, filter, since_s)     every account's, for the hub's Leaders (since_s > 0:
//                                             summed from the kept reports started since then)
//
// ge:summary The matches a master keeps: reports by server, totals per account, trusted servers
// ge:keywords match-report totals account-totals trusted-servers matches_add reports-log
// ge:keywords ban anti-cheat flagged matches_ban
// ge:keywords player-stats leaders rivals most-damaged most-damaged-by rival-totals
// ge:keywords who-damaged-whom damage-pairs pairs_sum damage_by_player all-players
// ge:skill net
// ge:test tests/account_matches_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "account/ladder.hpp"
#include "net/crypto.hpp"
#include "net/report.hpp"

namespace ge::account {

constexpr size_t kMatchesKept = 256;  // the last reports a master keeps for the hub
// The ping bands' upper bounds, ms (the last band is everything past the last bound).
inline constexpr int kPingBands[] = {40, 80, 120, 200};
constexpr int kPingBandCount = 5;
int ping_band(int64_t ping_ms);

// A rival at the master: their account, or 0 and the name a guest or a bot played under.
struct RivalKey {
  uint64_t account = 0;
  std::string name;  // "" for an account
  auto operator<=>(const RivalKey&) const = default;
};
struct RivalTotals {
  int64_t given = 0, taken = 0;  // damage dealt to them, and taken from them
  bool operator==(const RivalTotals&) const = default;
};

// Who dealt damage to whom in one game, mode and map: the game, mode, map, dealer, victim.
using PairKey = std::tuple<std::string, std::string, std::string, RivalKey, RivalKey>;
using DamagePairs = std::map<std::pair<RivalKey, RivalKey>, int64_t>;  // dealer, victim

// A player's damage over the pairs summed: given and taken, and who they damaged most and who
// damaged them most (`most_n` 0: nobody).
struct PlayerDamage {
  int64_t given = 0, taken = 0;
  RivalKey most, most_by;
  int64_t most_n = 0, most_by_n = 0;
};

// An account's part of the matches it played in one game, mode and map.
struct Totals {
  int64_t matches = 0, wins = 0;  // a win: the best score, or on the best team
  int64_t score = 0, frags = 0, deaths = 0, suicides = 0, team_kills = 0;
  int64_t seconds = 0;
  std::map<std::string, int64_t> columns;  // the game's own, summed by name
  std::map<RivalKey, RivalTotals> rivals;  // the enemies damage was traded with, summed
  bool operator==(const Totals&) const = default;
};

// Which of an account's totals to sum: "" keeps every game or map; `modes` empty keeps every mode
// but those in `without`; `ping_under` (ms, one of kPingBands) keeps the matches played at an
// average ping under it (0: any).
struct TotalsFilter {
  std::string game{}, map{};
  std::vector<std::string> modes{}, without{};
  int ping_under = 0;
};

// The account, the game, the mode, the map and the ping band.
using TotalsKey = std::tuple<uint64_t, std::string, std::string, std::string, int>;

struct KeptMatch {
  net::Key server{};
  bool counted = false;  // from a trusted server
  net::MatchReport report;
};

// A BAN: a counted report (from a trusted server) said its anti-cheat put this account's player
// out (ReportPlayer::flagged). It runs `ban_s` from the match's end; a later one runs from its
// own. Bans are worked out from the reports, so reading the log back gives the same bans.
struct Ban {
  int64_t until_s = 0;            // Unix seconds
  std::string game, server, why;  // the report's game and server name, and the verdict
  uint64_t report = 0;            // the report's id
};

constexpr int64_t kBanDays = 14;

struct Matches {
  std::set<net::Key> trusted;
  int64_t ban_s = kBanDays * 24 * 3600;          // how long a ban runs (the master's setting)
  std::unordered_map<uint64_t, Ban> bans;        // by account: the one that ends last
  std::set<std::pair<net::Key, uint64_t>> seen;  // every report taken, by server and id
  std::deque<KeptMatch> kept;                    // the last kMatchesKept, newest last
  std::map<TotalsKey, Totals> totals;
  std::map<PairKey, int64_t> pairs;  // every player's damage to every other (counted reports)
  uint64_t taken = 0, counted = 0, again = 0;
  Ladder ladder;    // the ranked ladders the counted reports rate (ladder.hpp)
  std::string log;  // the lines since the master last wrote them
};

enum class Taken : uint8_t {
  counted,  // new, from a trusted server: added to the accounts' totals
  shown,    // new, from a server the owner has not listed: kept, added to no totals
  again     // taken before (the server sent it again)
};

void matches_trust(Matches& m, const net::Key& server);
Taken matches_add(Matches& m, const net::Key& server, const net::MatchReport& r);
// The ban on `account` still running at `now_s`, or null.
const Ban* matches_ban(const Matches& m, uint64_t account, int64_t now_s);
// A duo asked for (ladder.hpp), its line appended to `log`.
DuoAnswer matches_duo_ask(Matches& m, uint64_t asker, uint64_t partner, std::string_view name);
// A line of the log read back (a report or a duo); false with `error` naming what does not read.
bool matches_line(Matches& m, const std::string& line, std::string& error);
// A demo joined to the match it closes with (its trailer's report: id, start, server's name): the
// kept match's `demo_sha256` set, so its page links the demo. False when no kept match is it.
bool matches_link_demo(Matches& m, uint64_t id, int64_t start_s, std::string_view server,
                       std::string_view sha);
// Every game, mode and map the filter keeps, summed (`matches` 0: none).
Totals totals_sum(const Matches& m, uint64_t account, const TotalsFilter& f);
// Whether the filter keeps a key's game, mode, map and ping band.
bool totals_keeps(const TotalsFilter& f, const TotalsKey& key);
// `t` added to `to` (a `_max` column keeps the larger, a `_min` one the smaller known).
void totals_add(Totals& to, const Totals& t);
// The rival the totals dealt the most damage to, and the one who dealt the most to them (the
// first of a tie by key); false when none.
bool totals_most_damaged(const Totals& t, RivalKey& who, int64_t& damage);
bool totals_most_damaged_by(const Totals& t, RivalKey& who, int64_t& damage);
// The damage each pair traded under the filter's game, modes and map. `since_s` as for
// `totals_by_account`.
DamagePairs pairs_sum(const Matches& m, const TotalsFilter& f, int64_t since_s);
// Each player's damage given and taken, and their two most, over `pairs`.
std::map<RivalKey, PlayerDamage> damage_by_player(const DamagePairs& pairs);
// Every account's totals the filter keeps. `since_s` 0: all the master holds; else only the
// counted reports still kept (the last kMatchesKept) that started at or after it, Unix seconds.
std::map<uint64_t, Totals> totals_by_account(const Matches& m, const TotalsFilter& f,
                                             int64_t since_s);

}  // namespace ge::account
