// A MATCH TOLD ON PAPER: the log file statistics tools read, one line for each thing that happens.
// The match begins and ends, someone comes, enters, changes his name or side, leaves, dies by whom
// and how, takes an item or speaks. A line starts with the match's own clock, minutes and seconds
// ("  3:07 "), then its word and a colon.
//
// The lines are here, so a tool written for one game reads every other's; what a player, an item
// or a means of death is CALLED is each game's. A game's rules keep one `MatchLogText` and add to
// it only while it is `on`; the file is kits/gen3/match_log.hpp's (`keep_match_log`), added to
// across matches. A game on a console of cvars binds the file's settings there under its own
// spelling (`g_log`, `g_logsync`); one with a server's rules table takes `kMatchLogRules`
// (`sv_matchlog`, off until set). A game that wants no log takes neither.
//
// ge:summary The match log's lines every classic game shares, and its settings for a server
// ge:keywords match-log stats-log games-log sv_matchlog sv_matchlog_sync log-line kill-line
// ge:keywords client-connect client-begin say-line item-line match-clock match-log-text
// ge:skill classic net
// ge:test tests/classic_match_log_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "gen3/match_log.hpp"
#include "server/server.hpp"

namespace ge::classic {

struct MatchLogText {
  bool on = false;
  std::string text;  // the whole log, every line with its clock
};

// `line` with the clock of `at_ms` into the match before it and a line end after.
void log_line(std::string& text, int64_t at_ms, std::string_view line);
inline void log_line(MatchLogText& log, int64_t at_ms, std::string_view line) {
  if (log.on) log_line(log.text, at_ms, line);
}

// THE LINES. A player is his slot and his name; `kLogWorld` is the slot of a death nobody dealt.
inline constexpr int32_t kLogWorld = 1022;
inline constexpr std::string_view kLogRule =
    "------------------------------------------------------------";
std::string log_begins(std::string_view server_info);  // InitGame: \key\value...
std::string log_ends();                                // ShutdownGame:
std::string log_warmup();                              // Warmup:
std::string log_over(std::string_view why);            // Exit: Timelimit hit.
std::string log_score(int32_t score, int32_t ping, int32_t slot, std::string_view name);
std::string log_side_scores(int32_t red, int32_t blue);

std::string log_comes(int32_t slot);                         // ClientConnect: 2
std::string log_enters(int32_t slot);                        // ClientBegin: 2
std::string log_leaves(int32_t slot);                        // ClientDisconnect: 2
std::string log_known(int32_t slot, std::string_view info);  // his name, side and looks, as told
std::string log_item(int32_t slot, std::string_view item);   // Item: 2 weapon_railgun

// `killer` killed `victim` by `means`, a number and a word of the game's own.
struct LoggedKill {
  int32_t killer = kLogWorld, victim = 0, means = 0;
  std::string_view killer_name{}, victim_name{}, means_name{};
};
std::string log_kill(const LoggedKill& k);

// A line said to everyone, to a side, or by one to another (`word` tell, vtell).
std::string log_say(std::string_view name, std::string_view words);
std::string log_say_side(std::string_view name, std::string_view words);
std::string log_say_to(std::string_view word, std::string_view name, std::string_view to,
                       std::string_view words);

// THE SETTINGS OF A SERVER WITH A RULES TABLE.
inline constexpr ge::server::GameRule kMatchLogRules[] = {
    {"sv_matchlog", "The file each match is written to as it goes, for statistics.", nullptr,
     "empty: none (the default); a file name in the game's folder, added to match after match: who "
     "came, left, killed whom, took what and said what, with the match's clock"},
    {"sv_matchlog_sync", "Whether each line of the match log reaches the disk at once.", nullptr,
     "0: when the system writes it (the default); 1: at once"},
};

// Those two read into `log`'s name and sync (both off when unset); false with `error` when the
// name is no plain file name (a folder in it, or a leading dot) or the switch is neither.
bool match_log_settings(const ge::server::ServerConfig& c, ge::gen3::MatchLog& log,
                        std::string& error);

}  // namespace ge::classic
