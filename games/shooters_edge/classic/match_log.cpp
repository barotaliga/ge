// The match log's lines (match_log.hpp).
//
// ge:summary The match log's lines written, and its server settings read
// ge:keywords match-log log-line kill-line sv_matchlog sv_matchlog_sync
// ge:skill classic net
// ge:test tests/classic_match_log_test.cpp
#include "shooters_edge/classic/match_log.hpp"

#include <initializer_list>

#include "server/rule_text.hpp"

namespace ge::classic {

namespace {

std::string joined(std::initializer_list<std::string_view> parts) {
  std::string out;
  for (const std::string_view p : parts) out += p;
  return out;
}

std::string of_slot(std::string_view word, int32_t slot) {
  return joined({word, ": ", std::to_string(slot)});
}

}  // namespace

void log_line(std::string& text, int64_t at_ms, std::string_view line) {
  const int64_t seconds = at_ms / 1000;
  const std::string minutes = std::to_string(seconds / 60);
  if (minutes.size() < 3) text.append(3 - minutes.size(), ' ');
  text += minutes;
  text += ':';
  text += static_cast<char>('0' + seconds % 60 / 10);
  text += static_cast<char>('0' + seconds % 10);
  text += ' ';
  text += line;
  text += '\n';
}

std::string log_begins(std::string_view server_info) { return joined({"InitGame: ", server_info}); }
std::string log_ends() { return "ShutdownGame:"; }
std::string log_warmup() { return "Warmup:"; }
std::string log_over(std::string_view why) { return joined({"Exit: ", why}); }

std::string log_score(int32_t score, int32_t ping, int32_t slot, std::string_view name) {
  return joined({"score: ", std::to_string(score), "  ping: ", std::to_string(ping),
                 "  client: ", std::to_string(slot), " ", name});
}

std::string log_side_scores(int32_t red, int32_t blue) {
  return joined({"red:", std::to_string(red), "  blue:", std::to_string(blue)});
}

std::string log_comes(int32_t slot) { return of_slot("ClientConnect", slot); }
std::string log_enters(int32_t slot) { return of_slot("ClientBegin", slot); }
std::string log_leaves(int32_t slot) { return of_slot("ClientDisconnect", slot); }

std::string log_known(int32_t slot, std::string_view info) {
  return joined({of_slot("ClientUserinfoChanged", slot), " ", info});
}

std::string log_item(int32_t slot, std::string_view item) {
  return joined({of_slot("Item", slot), " ", item});
}

std::string log_kill(const LoggedKill& k) {
  const bool world = k.killer == kLogWorld;
  return joined({"Kill: ", std::to_string(k.killer), " ", std::to_string(k.victim), " ",
                 std::to_string(k.means), ": ", world ? "<world>" : k.killer_name, " killed ",
                 k.victim_name, " by ", k.means_name});
}

std::string log_say(std::string_view name, std::string_view words) {
  return joined({"say: ", name, ": ", words});
}

std::string log_say_side(std::string_view name, std::string_view words) {
  return joined({"sayteam: ", name, ": ", words});
}

std::string log_say_to(std::string_view word, std::string_view name, std::string_view to,
                       std::string_view words) {
  return joined({word, ": ", name, " to ", to, ": ", words});
}

bool match_log_settings(const ge::server::ServerConfig& c, ge::gen3::MatchLog& log,
                        std::string& error) {
  const std::string name(ge::server::rule_text(c, "sv_matchlog"));
  if (name.starts_with('.') || name.find_first_of("/\\:") != std::string::npos) {
    error = "sv_matchlog \"" + name +
            "\" is not a plain file name, for example \"matches.log\" (it is written in the "
            "game's folder; --explain=sv_matchlog shows where it was set)";
    return false;
  }
  const std::string sync(ge::server::rule_text(c, "sv_matchlog_sync"));
  if (!sync.empty() && sync != "0" && sync != "1") {
    error = "sv_matchlog_sync \"" + sync +
            "\" is not 0 or 1 (--explain=sv_matchlog_sync shows where it was set)";
    return false;
  }
  log.name = name;
  log.sync = sync == "1";
  return true;
}

}  // namespace ge::classic
