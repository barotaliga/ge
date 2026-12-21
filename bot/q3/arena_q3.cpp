// Quake III Arena's Rocket Arena as its client is sent it (arena_q3.hpp).
//
// ge:summary Rocket Arena 3's door: the refusal's version, the scrambled joins, the arena chosen
// ge:keywords q3 rocket-arena ra3 scramble moveto jointeam arenas teams
// ge:skill bots net
#include "bot/q3/arena_q3.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace shooters_edge::net {

namespace {

constexpr int32_t kFirstBias = 5667;   // added to a character's first letter
constexpr int32_t kSecondBias = 1060;  // and to its second
constexpr int32_t kAskAgainMs = 3000;  // a join asked again while the server has not answered
constexpr int kRocketArena = 0;        // an arena's kind in the `arenas` list: a duel out of a line
constexpr int kClanArena = 1;          // two teams of any size, no line

// One letter of the scramble: 32-bit sums, wrapped as the server's own arithmetic wraps.
char letter(int64_t sum, int32_t key) {
  const auto wrapped = static_cast<int32_t>(static_cast<uint32_t>(sum));
  const int64_t v = static_cast<int64_t>(wrapped ^ key);
  return static_cast<char>('A' + (v < 0 ? -v : v) % 26);
}

// The words of a command after its name: quoted text as one word, quotes off.
std::vector<std::string> words(std::string_view line) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < line.size()) {
    while (i < line.size() && line[i] == ' ') i++;
    if (i >= line.size()) break;
    if (line[i] == '"') {
      const size_t close = line.find('"', i + 1);
      const size_t end = close == std::string_view::npos ? line.size() : close;
      out.emplace_back(line.substr(i + 1, end - i - 1));
      i = end + 1;
    } else {
      const size_t end = std::min(line.find(' ', i), line.size());
      out.emplace_back(line.substr(i, end - i));
      i = end;
    }
  }
  return out;
}

bool starts(std::string_view line, std::string_view word) {
  return line.size() > word.size() && line.compare(0, word.size(), word) == 0 &&
         line[word.size()] == ' ';
}

}  // namespace

std::string ra3_scramble(std::string_view word, int32_t key) {
  std::string out;
  int64_t sum = 0;  // the codes of the characters already scrambled
  for (const char ch : word) {
    const int byte = static_cast<unsigned char>(ch);
    const int64_t c = byte < 0x80 ? byte : byte - 0x100;  // the mod's characters are signed
    const auto written = static_cast<int64_t>(out.size());
    out += letter(c + kFirstBias + sum + written, key);
    out += letter(c + kSecondBias + sum - (written + 1), key);
    sum += c;
  }
  return out;
}

std::string ra3_version_of_refusal(std::string_view refusal) {
  const size_t at = refusal.find("Version mismatch C");
  if (at == std::string_view::npos) return {};
  const size_t server = refusal.find("/S", at);
  if (server == std::string_view::npos) return {};
  // "<major>.<minor digit><patch digit>": the client says it as "<major>.<minor> <patch>".
  std::string_view v = refusal.substr(server + 2);
  const size_t dot = v.find('.');
  if (dot == std::string_view::npos || dot == 0 || dot + 2 >= v.size()) return {};
  const char minor = v[dot + 1], patch = v[dot + 2];
  if (minor < '0' || minor > '9' || patch < '0' || patch > '9') return {};
  for (size_t i = 0; i < dot; i++)
    if (v[i] < '0' || v[i] > '9') return {};
  return std::string(v.substr(0, dot)) + "." + minor + " " + patch;
}

int ra3_arena_of(std::string_view arenas_command, bool clan) {
  if (!starts(arenas_command, "arenas")) return -1;
  const std::vector<std::string> w = words(arenas_command.substr(7));
  if (w.empty()) return -1;
  const int count = std::atoi(w[0].c_str());
  const int wanted = clan ? kClanArena : kRocketArena;
  int first = -1, duel = -1;
  // Each arena: its name, its kind, its players, its teams.
  for (int a = 0; a < count && 1 + static_cast<size_t>(a) * 4 + 1 < w.size(); a++) {
    if (first < 0) first = a;
    const int kind = std::atoi(w[1 + static_cast<size_t>(a) * 4 + 1].c_str());
    if (kind == wanted) return a;
    if (kind == kRocketArena && duel < 0) duel = a;
  }
  return duel >= 0 ? duel : first;
}

int ra3_team_of(std::string_view teams_command, int slot) {
  if (!starts(teams_command, "teams")) return -1;
  const std::vector<std::string> w = words(teams_command.substr(6));
  if (w.empty()) return -1;
  const int count = std::atoi(w[0].c_str());
  // Each team: its name, its players, its wins, its id.
  std::vector<int> ids, players;
  for (int k = 0; k < count && 1 + static_cast<size_t>(k) * 4 + 3 < w.size(); k++) {
    const size_t at = 1 + static_cast<size_t>(k) * 4;
    const int id = std::atoi(w[at + 3].c_str());
    if (id == 0) return 0;  // a new team: a rocket arena's, for a bot playing alone
    ids.push_back(id);
    players.push_back(std::atoi(w[at + 1].c_str()));
  }
  if (ids.empty()) return -1;
  const int fewest = *std::min_element(players.begin(), players.end());
  std::vector<int> tied;
  for (size_t k = 0; k < ids.size(); k++)
    if (players[k] == fewest) tied.push_back(ids[k]);
  return tied[static_cast<size_t>(std::max(slot, 0)) % tied.size()];
}

void Ra3Door::hear(std::string_view command) {
  // Kept, and read when the bot asks: whether it plays alone or in a team is known by then.
  if (starts(command, "arenas")) {
    arenas = command;
  } else if (starts(command, "teams")) {
    in_arena = true;
    teams = command;
  }
}

std::string Ra3Door::next(int32_t now_ms) {
  if (!on) return {};
  if (!started) {
    started = true;
    return "start";
  }
  if (arena < 0 && !arenas.empty()) arena = ra3_arena_of(arenas, clan);
  if (key == 0 || arena < 0 || now_ms - asked_ms < kAskAgainMs) return {};
  if (!in_arena) {
    asked_ms = now_ms;
    return ra3_scramble("moveto", key) + " " + std::to_string(arena);
  }
  if (!teamed) {
    teamed = true;
    asked_ms = now_ms;
    team = std::max(0, ra3_team_of(teams, slot));
    return ra3_scramble("jointeam", key) + " " + std::to_string(team);
  }
  return {};
}

}  // namespace shooters_edge::net
