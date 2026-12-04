// ge:summary Quake III Arena's browser answers and master heartbeats: the texts, the bucket
// ge:keywords q3 browse getinfo getstatus heartbeat bucket info-string status-lines
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_browse_test.cpp
#include "shooters_edge/q3/net/q3_browse.hpp"

#include <algorithm>

#include "shooters_edge/q3/server/q3_oob.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::net {
namespace {

constexpr int32_t kBucketMost = 10, kBucketEveryMs = 100;
constexpr int64_t kBeatEveryMs = 300000;

// Whether an info string can carry `value` (q3_oob.hpp's `q3_info_set` refuses the same).
bool carried(std::string_view value) { return value.find_first_of("\\;\"") == value.npos; }

void pair(std::string& info, std::string_view key, std::string_view value) {
  if (!carried(value)) return;
  info += '\\';
  info += key;
  info += '\\';
  info += value;
}

// `text` after `word` and its newline, or false.
bool after_word(std::string_view text, std::string_view word, std::string_view& rest) {
  if (text.substr(0, word.size()) != word) return false;
  rest = text.substr(word.size());
  if (rest.empty() || rest[0] != '\n') return false;
  rest.remove_prefix(1);
  return true;
}

}  // namespace

std::string q3_info_answer(const Q3BrowseFacts& facts, std::string_view challenge) {
  std::string info;
  pair(info, "challenge", challenge);
  pair(info, "protocol", std::to_string(facts.protocol));
  pair(info, "hostname", facts.host_name);
  pair(info, "mapname", facts.map);
  pair(info, "clients", std::to_string(facts.players.size()));
  pair(info, "sv_maxclients", std::to_string(facts.max_clients));
  pair(info, "gametype", std::to_string(facts.game_type));
  pair(info, "pure", facts.pure ? "1" : "0");
  if (facts.min_ping > 0) pair(info, "minPing", std::to_string(facts.min_ping));
  if (facts.max_ping > 0) pair(info, "maxPing", std::to_string(facts.max_ping));
  if (!facts.game_folder.empty()) pair(info, "game", facts.game_folder);
  return "infoResponse\n" + info;
}

std::string q3_status_answer(const Q3BrowseFacts& facts, std::string_view challenge) {
  std::string info = facts.server_info;
  if (!challenge.empty()) q3_info_set(info, "challenge", challenge);
  std::string text = "statusResponse\n" + info + "\n";
  for (const Q3BrowsePlayer& p : facts.players) {
    std::string name;
    for (const char c : p.name)
      if (c != '"' && c != '\n') name += c;
    const std::string row =
        std::to_string(p.score) + " " + std::to_string(p.ping) + " \"" + name + "\"\n";
    if (text.size() + row.size() > kQ3BrowseBytes) break;
    text += row;
  }
  return text;
}

bool q3_read_info_answer(std::string_view text, std::string& info) {
  std::string_view rest;
  if (!after_word(text, "infoResponse", rest)) return false;
  info = std::string(rest.substr(0, rest.find('\n')));
  return true;
}

bool q3_read_status_answer(std::string_view text, std::string& info,
                           std::vector<Q3BrowsePlayer>& players) {
  std::string_view rest;
  if (!after_word(text, "statusResponse", rest)) return false;
  const size_t end = rest.find('\n');
  info = std::string(rest.substr(0, end));
  players.clear();
  rest = end == rest.npos ? std::string_view() : rest.substr(end + 1);
  while (!rest.empty()) {
    const size_t stop = std::min(rest.find('\n'), rest.size());
    std::vector<std::string> words;
    q3_words(rest.substr(0, stop), words);
    if (words.size() >= 3)
      players.push_back({server::q3_read_int(words[0]), server::q3_read_int(words[1]), words[2]});
    rest = stop >= rest.size() ? std::string_view() : rest.substr(stop + 1);
  }
  return true;
}

bool q3_browse_draw(Q3BrowseBucket& bucket, int32_t now_ms) {
  const int32_t passed = now_ms - bucket.filled_ms;
  if (passed < 0) bucket.filled_ms = now_ms;  // a clock set back
  if (passed >= kBucketEveryMs) {
    const int64_t more = passed / kBucketEveryMs;
    bucket.left = int32_t(std::min<int64_t>(kBucketMost, bucket.left + more));
    bucket.filled_ms += int32_t(more * kBucketEveryMs);
  }
  if (bucket.left <= 0) {
    bucket.unanswered++;
    return false;
  }
  bucket.left--;
  bucket.answered++;
  return true;
}

std::string_view q3_heartbeat_text() { return "heartbeat QuakeArena-1\n"; }

std::vector<ge::net::Address> q3_beats_due(Q3Beats& beats, int64_t now_ms, int clients,
                                           int max_clients, bool force) {
  const int fill = clients <= 0 ? 0 : clients >= max_clients ? 2 : 1;
  const bool moved = beats.fill >= 0 && fill != beats.fill;
  beats.fill = fill;
  if (beats.masters.empty() || (!force && !moved && now_ms < beats.next_ms)) return {};
  beats.next_ms = now_ms + kBeatEveryMs;
  beats.sent += beats.masters.size();
  return beats.masters;
}

}  // namespace shooters_edge::net
