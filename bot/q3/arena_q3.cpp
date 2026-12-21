// Quake III Arena's Rocket Arena as its client is sent it (arena_q3.hpp).
//
// ge:summary Rocket Arena 3's door: the refusal's version, the scrambled joins, the arena chosen
// ge:keywords q3 rocket-arena ra3 scramble moveto jointeam arenas teams
// ge:skill bots net
#include "bot/q3/arena_q3.hpp"

#include <cstdlib>
#include <vector>

namespace shooters_edge::net {

namespace {

constexpr int32_t kFirstBias = 5667;   // added to a character's first letter
constexpr int32_t kSecondBias = 1060;  // and to its second
constexpr int32_t kAskAgainMs = 3000;  // a join asked again while the server has not answered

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

int ra3_arena_of(std::string_view arenas_command) {
  if (!starts(arenas_command, "arenas")) return -1;
  const std::vector<std::string> w = words(arenas_command.substr(7));
  if (w.empty()) return -1;
  const int count = std::atoi(w[0].c_str());
  int first = -1;
  // Each arena: its name, its kind, its players, its teams.
  for (int a = 0; a < count && 1 + static_cast<size_t>(a) * 4 + 1 < w.size(); a++) {
    if (first < 0) first = a;
    if (std::atoi(w[1 + static_cast<size_t>(a) * 4 + 1].c_str()) == 0) return a;
  }
  return first;
}

void Ra3Door::hear(std::string_view command) {
  if (starts(command, "arenas")) {
    if (arena < 0) arena = ra3_arena_of(command);
  } else if (starts(command, "teams")) {
    in_arena = true;
  }
}

std::string Ra3Door::next(int32_t now_ms) {
  if (!on) return {};
  if (!started) {
    started = true;
    return "start";
  }
  if (key == 0 || arena < 0 || now_ms - asked_ms < kAskAgainMs) return {};
  if (!in_arena) {
    asked_ms = now_ms;
    return ra3_scramble("moveto", key) + " " + std::to_string(arena);
  }
  if (!teamed) {
    teamed = true;
    asked_ms = now_ms;
    return ra3_scramble("jointeam", key) + " 0";
  }
  return {};
}

}  // namespace shooters_edge::net
