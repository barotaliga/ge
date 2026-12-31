// The lines a match writes, and its board as a record (match_told.hpp).
//
// ge:summary A match's prints cut into timed lines; its board's rows as a status record
// ge:keywords match-log prints lines status-record scoreboard page-panel
// ge:skill net shooter
// ge:test tests/shooters_edge_match_told_test.cpp
#include "shooters_edge/client/demos/match_told.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace shooters_edge::client {

namespace gn = ge::net;

namespace {

constexpr int kPickup = 0;  // DemoPrint::level

// Nothing a reader would see: spaces and bytes no letter is drawn for, in either half of the font.
bool blank(std::string_view line) {
  return std::ranges::all_of(line, [](char c) {
    const int code = static_cast<unsigned char>(c) & 0x7f;
    return code == ' ' || (code < 16 && code != 5 && code != 14 && code != 15) || code == 127;
  });
}

uint16_t small(int v) {
  return static_cast<uint16_t>(std::clamp(v, 0, int{std::numeric_limits<uint16_t>::max()}));
}

}  // namespace

void ToldReader::read(std::string_view text, double at, double clock, std::vector<ToldLine>& out) {
  for (const char c : text) {
    if (part_.text.empty()) part_.at = at, part_.clock = clock;
    if (c == '\r') {  // a team message's own short name, written over the `(name): ` before it
      if (part_.text.starts_with('(')) part_.text.clear();
    } else if (c != '\n') {
      part_.text += c;
    } else if (ToldLine whole = std::exchange(part_, {}); !blank(whole.text)) {
      out.push_back(std::move(whole));
    }
  }
}

void ToldReader::read(std::span<const DemoPrint> prints, double at, double clock,
                      std::vector<ToldLine>& out) {
  for (const DemoPrint& p : prints)
    if (p.level != kPickup) read(p.text, at, clock, out);
}

bool match_record(const DemoBoard& b, gn::Status& out) {
  if (b.mode == "single" || b.board.rows.empty()) return false;
  out.map = b.map;
  out.mode = b.mode;
  for (size_t i = 0; i < b.board.rows.size(); i++) {
    const menu::ScoreRow& r = b.board.rows[i];
    const menu::RowColours c = b.board.colour(i);
    gn::StatusPlayer p;
    p.name = r.name;
    p.team = r.team;
    p.score = r.score;
    p.ping_ms = small(static_cast<int>(r.ping_ms));
    p.minutes = small(static_cast<int>(r.minutes));
    if (r.spectator) p.flags = gn::kPlayerSpectator;
    if (i < b.board.colours.size()) {
      p.top = static_cast<uint8_t>(c.top);
      p.bottom = static_cast<uint8_t>(c.bottom);
    }
    out.players.push_back(std::move(p));
  }
  // The record leaves the last players out first when it is full: those who play before the rest.
  std::ranges::stable_partition(
      out.players, [](const gn::StatusPlayer& p) { return (p.flags & gn::kPlayerSpectator) == 0; });
  for (const DemoTeamScore& t : b.teams) out.teams.push_back({t.name, t.score, 0});
  return true;
}

}  // namespace shooters_edge::client
