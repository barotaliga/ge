// A rocket arena's rounds read off the server's lines (arena.hpp).
//
// ge:summary A rocket arena's rounds read off the server's lines: in line, the countdown, the
// ge:summary fight
// ge:keywords arena rocket-arena rounds countdown fight line
// ge:skill bots shooterbots
// ge:test tests/bot_arena_test.cpp
#include "bot/brain/arena.hpp"

#include <cstddef>
#include <string_view>

namespace sebot::brain {

namespace {

// The text with the high-bit (coloured) characters made plain and the ends trimmed.
std::string plain_trim(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (const char ch : text) out.push_back(static_cast<char>(static_cast<unsigned char>(ch) & 127));
  const size_t a = out.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return {};
  const size_t b = out.find_last_not_of(" \t\r\n");
  return out.substr(a, b - a + 1);
}

bool has(const std::string& text, std::string_view words) {
  return text.find(words) != std::string::npos;
}

// The count a countdown's centre line ends in, after a blank line ("Ragna\n\n7"): 1..30, else 0.
int countdown_of(const std::string& text) {
  const size_t end = text.find_last_not_of(" \t\r\n");
  if (end == std::string::npos) return 0;
  size_t start = end + 1;
  while (start > 0 && text[start - 1] >= '0' && text[start - 1] <= '9') start--;
  if (start == end + 1 || end + 1 - start > 2) return 0;
  // The number on a line of its own (Quake's mod leaves a blank line before it, Quake III's not).
  size_t k = start;
  int ends = 0;
  while (k > 0 && (text[k - 1] == '\n' || text[k - 1] == ' ' || text[k - 1] == '\r')) {
    ends += text[k - 1] == '\n' ? 1 : 0;
    k--;
  }
  if (ends < 1) return 0;
  const int n = std::stoi(text.substr(start, end + 1 - start));
  return n >= 1 && n <= 30 ? n : 0;
}

}  // namespace

void arena_print(ArenaWatch& w, const std::string& text) {
  const std::string t = plain_trim(text);
  if (t.empty()) return;
  if (has(t, "is next in line") || t == "vs." || has(t, " vs. ") ||
      has(t, "is the new challenger") || has(t, "The new challenger is") ||
      has(t, "The new winner is")) {
    w.arena = true;
    if (w.phase == ArenaPhase::none) w.phase = ArenaPhase::line;
  }
  // A round's end: hold until told of the next one.
  if (w.arena &&
      (has(t, "has failed") || has(t, "has been defeated") || has(t, "has won the match") ||
       has(t, "has won the round") || (has(t, " health and ") && has(t, " armor left"))) &&
      w.phase != ArenaPhase::none)
    w.phase = ArenaPhase::line;
}

void arena_centre(ArenaWatch& w, const std::string& text) {
  const std::string t = plain_trim(text);
  if (t == "FIGHT!") {
    w.arena = true;
    w.phase = ArenaPhase::fight;
    w.count = 0;
    return;
  }
  const int n = countdown_of(text);
  if (n > 0) {
    w.arena = true;
    w.phase = ArenaPhase::countdown;
    w.count = n;
    return;
  }
  arena_print(w, text);  // a round's end told in the middle of the screen
}

void arena_command(const ArenaWatch& w, ge::shooter::MoveCmd& cmd) {
  namespace sh = ge::shooter;
  if (w.phase == ArenaPhase::line) {
    cmd.forward = cmd.side = cmd.up = 0;
    cmd.buttons = 0;
    cmd.impulse = 0;
  } else if (w.phase == ArenaPhase::countdown) {
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~(sh::kButtonAttack | sh::kButtonAttack2));
  }
}

const char* arena_phase_name(ArenaPhase p) {
  switch (p) {
    case ArenaPhase::line:
      return "line";
    case ArenaPhase::countdown:
      return "countdown";
    case ArenaPhase::fight:
      return "fight";
    case ArenaPhase::none:
      break;
  }
  return "-";
}

}  // namespace sebot::brain
