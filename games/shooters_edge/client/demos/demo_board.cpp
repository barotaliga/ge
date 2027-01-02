// The board as a match stands, its mode, and the day a recording was played (demo_board.hpp).
//
// ge:summary A match's board as it stands: scores, teams, the mode by its sides; a recording's day
// ge:keywords demo-board board_now mode-by-sides team-scores matchdate
// ge:keywords demo_day_line demo_day_name
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#include "shooters_edge/client/demos/demo_board.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <map>
#include <span>
#include <utility>

#include "replay/demo_name.hpp"
#include "replay/series.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/net/tv_seat.hpp"

namespace shooters_edge::client {

namespace {

std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [name, value] : s.serverinfo)
    if (name == key) return value;
  return {};
}

// The board as `s` tells it now, the game's own part in it.
DemoBoard told_board(const DemoState& s) {
  DemoBoard b;
  b.board = scores_of(s);
  if (s.module != nullptr && s.module->demo_board != nullptr) s.module->demo_board(s, b);
  // Our TV's own seat only watches, whether the game says so or not.
  for (menu::ScoreRow& r : b.board.rows)
    if (!r.spectator && net::is_tv_seat(ge::classic::plain_text(r.name))) {
      r.spectator = true;
      r.team.clear();
    }
  return b;
}

int playing(const menu::Scoreboard& b) {
  return static_cast<int>(
      std::ranges::count_if(b.rows, [](const auto& r) { return !r.spectator; }));
}

// The teams' scores: the game's own, else their players' summed (by the whole name: the board's own
// rows tell teams apart by their first letters).
void sum_teams(DemoBoard& b) {
  if (b.teams.empty() && b.board.teamplay)
    for (const menu::ScoreRow& r : b.board.rows) {
      if (r.spectator || r.team.empty()) continue;
      const auto at = std::ranges::find(b.teams, r.team, &DemoTeamScore::name);
      if (at == b.teams.end())
        b.teams.push_back({r.team, r.score});
      else
        at->score += r.score;
    }
  std::ranges::stable_sort(b.teams, std::ranges::greater{}, &DemoTeamScore::score);
}

// The mode by how the players stand against each other.
std::string mode_by_sides(const DemoBoard& b) {
  const int players = playing(b.board);
  if (!b.board.teamplay) return players == 2 ? "1on1" : players > 2 ? "ffa" : "";
  if (players == 2) return "1on1";
  std::map<std::string, int> sides;
  for (const menu::ScoreRow& r : b.board.rows)
    if (!r.spectator && !r.team.empty()) sides[r.team]++;
  int most = 0;
  for (const auto& [name, count] : sides) most = std::max(most, count);
  return sides.size() == 2 ? std::to_string(most) + "on" + std::to_string(most) : "teams";
}

std::string mode_of(const DemoBoard& b, const DemoState& s) {
  if (s.format == DemoFormat::single && playing(b.board) <= 1) return "single";
  if (std::atoi(stated(s, "coop").c_str()) != 0) return "coop";
  return mode_by_sides(b);
}

}  // namespace

DemoBoard board_now(const DemoState& s) {
  DemoBoard b = told_board(s);
  b.map = s.map;
  b.title = s.title;
  sum_teams(b);
  if (b.mode.empty()) b.mode = mode_of(b, s);
  return b;
}

DemoBoard board_of(const menu::Scoreboard& rows, std::string map) {
  DemoBoard b;
  b.board = rows;
  b.map = std::move(map);
  sum_teams(b);
  b.mode = mode_by_sides(b);
  return b;
}

namespace {

// --- the day -------------------------------------------------------------------------------------

struct Clock {
  int year = 0, month = 0, day = 0, hour = 12, minute = 0, second = 0;  // no hour said: noon
};

std::optional<int64_t> unix_of(const Clock& c) {
  namespace ch = std::chrono;
  const ch::year_month_day d{ch::year(c.year), ch::month(static_cast<unsigned>(c.month)),
                             ch::day(static_cast<unsigned>(c.day))};
  if (!d.ok() || c.year < 1996 || c.year > 2100 || c.hour > 23 || c.minute > 59 || c.second > 60)
    return {};
  const int64_t wall = int64_t{ch::sys_days(d).time_since_epoch().count()} * 86400 +
                       int64_t{c.hour} * 3600 + int64_t{c.minute} * 60 + c.second;
  return wall - ge::replay::local_utc_offset(wall);
}

bool digit(char c) { return c >= '0' && c <= '9'; }

// The figures of `text` from `at` on, `pattern` a letter a figure (Y M D h m s) and any other
// character itself; a date's figures stand alone (no figure before or after them).
bool read_as(std::string_view text, size_t at, std::string_view pattern, Clock& c) {
  if (at + pattern.size() > text.size()) return false;
  if (at > 0 && digit(text[at - 1])) return false;
  if (at + pattern.size() < text.size() && digit(text[at + pattern.size()])) return false;
  Clock r;
  r.hour = pattern.find('h') == std::string_view::npos ? 12 : 0;
  for (size_t i = 0; i < pattern.size(); i++) {
    const char p = pattern[i], t = text[at + i];
    int* into = p == 'Y'   ? &r.year
                : p == 'M' ? &r.month
                : p == 'D' ? &r.day
                : p == 'h' ? &r.hour
                : p == 'm' ? &r.minute
                : p == 's' ? &r.second
                           : nullptr;
    if (into == nullptr ? p != t : !digit(t)) return false;
    if (into != nullptr) *into = *into * 10 + (t - '0');
  }
  if (r.year > 0 && r.year < 100) r.year += r.year < 70 ? 2000 : 1900;
  c = r;
  return true;
}

std::optional<int64_t> find_day(std::string_view text, std::span<const std::string_view> patterns) {
  for (const std::string_view p : patterns)
    for (size_t at = 0; at + p.size() <= text.size(); at++) {
      Clock c;
      if (!read_as(text, at, p, c)) continue;
      if (const auto t = unix_of(c)) return t;
    }
  return {};
}

}  // namespace

std::optional<int64_t> demo_day_line(std::string_view line) {
  static constexpr std::string_view kSpelled[] = {"YYYY-MM-DD hh:mm:ss"};
  const std::string plain = ge::classic::plain_text(line);
  const size_t word = plain.find("matchdate: ");
  if (word == std::string::npos) return {};
  const std::string_view rest = std::string_view(plain).substr(word + 11);
  if (const auto t = find_day(rest.substr(0, 40), kSpelled)) return t;
  // "Sun Feb 24, 21:30:47 2008"
  static constexpr std::string_view kMonths = "JanFebMarAprMayJunJulAugSepOctNovDec";
  if (rest.size() < 25) return {};
  const size_t month = kMonths.find(rest.substr(4, 3));
  Clock c;
  if (month == std::string_view::npos || month % 3 != 0) return {};
  if (!read_as(rest, 8, "DD, hh:mm:ss YYYY", c)) return {};
  c.month = static_cast<int>(month / 3) + 1;
  return unix_of(c);
}

std::optional<int64_t> demo_day_name(std::string_view name) {
  static constexpr std::string_view kNamed[] = {
      "YYYY-MM-DD_hh-mm-ss", "YYYY-MM-DD-hh-mm-ss", "YYYYMMDD-hhmmss", "YYYYMMDD_hhmmss",
      "YYYYMMDDhhmmss",      "YYYYMMDD-hhmm",       "YYYYMMDD_hhmm",   "DDMMYY-hhmm",
      "YYYY-MM-DD",          "YYYY_MM_DD",          "YYYYMMDD"};
  return find_day(name, kNamed);
}

}  // namespace shooters_edge::client
