// The board kept as a recording is read, the level listed, the mode, and the day it was played
// (demo_board.hpp).
//
// ge:summary The final board of a recording: levels weighed, who left, the ending; mode; its day
// ge:keywords demo-board read_demo_board intermission leavers longest-level mode-by-sides matchdate
// ge:keywords demo_day_line demo_day_name
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#include "shooters_edge/client/demo_board.hpp"
#include "shooters_edge/client/game_adapter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <span>
#include <utility>

#include "core/read_file.hpp"
#include "replay/demo_name.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/scores.hpp"

namespace shooters_edge::client {

namespace {

using ge::classic::plain_text;

constexpr size_t kSlots = 32;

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
  return b;
}

int playing(const menu::Scoreboard& b) {
  return static_cast<int>(
      std::ranges::count_if(b.rows, [](const auto& r) { return !r.spectator; }));
}

// One level of the recording as it goes by.
struct Level {
  DemoBoard kept;
  double begun = 0;
  bool ended = false;  // its intermission has been reached
  std::vector<std::pair<menu::ScoreRow, menu::RowColours>> left;  // gone, with a score to the name
  std::array<int32_t, kSlots> frags{};
  std::array<std::string, kSlots> names;
};

// Every player's score back at nothing, with somebody there who had one: the match begins.
bool begins_again(const Level& l, const DemoState& s) {
  bool had = false;
  for (size_t i = 0; i < kSlots; i++) {
    had = had || l.frags[i] != 0;
    if (s.frags[i] != 0 && !s.names[i].empty()) return false;
  }
  return had;
}

void keep_leavers(Level& l, const DemoState& s) {
  for (size_t i = 0; i < kSlots; i++) {
    if (l.names[i].empty() || l.names[i] == s.names[i]) continue;
    // A new name in the slot with the score kept is the same player renamed.
    if (!s.names[i].empty() && s.frags[i] == l.frags[i]) continue;
    const auto was = std::ranges::find(l.kept.board.rows, l.names[i], &menu::ScoreRow::name);
    if (was == l.kept.board.rows.end() || was->spectator || was->score == 0) continue;
    const auto at = static_cast<size_t>(was - l.kept.board.rows.begin());
    l.left.emplace_back(*was, l.kept.board.colour(at));
  }
}

void take_frame(Level& l, const DemoState& s) {
  l.kept.length_s = s.time - l.begun;
  if (!s.title.empty()) l.kept.title = s.title;
  const bool ending = s.intermission && !l.ended;
  if (!l.ended) {
    if (begins_again(l, s)) l.left.clear();
    keep_leavers(l, s);
  }
  for (size_t i = 0; i < kSlots; i++) {
    l.names[i] = s.names[i];
    l.frags[i] = s.frags[i];
  }
  DemoBoard now = told_board(s);
  // Past the ending the board only fills up: a player gone, or the next match's nothing, is not
  // how this one ended.
  if (l.ended && !ending && playing(now.board) < playing(l.kept.board)) return;
  l.ended = l.ended || s.intermission;
  l.kept.board = std::move(now.board);
  l.kept.teams = std::move(now.teams);
  l.kept.mode = std::move(now.mode);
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

std::string mode_of(const DemoBoard& b, const DemoState& s) {
  const auto on = [&](const char* key) { return std::atoi(stated(s, key).c_str()) != 0; };
  const int players = playing(b.board);
  if (s.format == DemoFormat::single && players <= 1) return "single";
  if (on("coop")) return "coop";
  if (!b.board.teamplay) return players == 2 ? "1on1" : players > 2 ? "ffa" : "";
  if (players == 2) return "1on1";
  std::map<std::string, int> sides;
  for (const menu::ScoreRow& r : b.board.rows)
    if (!r.spectator && !r.team.empty()) sides[r.team]++;
  int most = 0;
  for (const auto& [name, count] : sides) most = std::max(most, count);
  return sides.size() == 2 ? std::to_string(most) + "on" + std::to_string(most) : "teams";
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
  const std::string plain = plain_text(line);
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

bool read_demo_board(const Demo& opened, DemoBoard& out) {
  Demo d = opened;
  Level best, now;
  bool met = false;
  int levels = -1;
  int64_t start = 0;
  DemoState last;  // what the listing says of the whole: the server's words of the level listed
  std::string why;
  const auto close = [&] {
    if (!met || now.kept.map.empty()) return;
    if (best.kept.map.empty() || now.kept.length_s >= best.kept.length_s) {
      for (auto& [row, colours] : now.left) {
        const auto& rows = now.kept.board.rows;
        if (std::ranges::find(rows, row.name, &menu::ScoreRow::name) == rows.end())
          now.kept.board.add(std::move(row), colours);
      }
      sum_teams(now.kept);
      if (now.kept.mode.empty()) now.kept.mode = mode_of(now.kept, last);
      now.kept.server = plain_text(stated(last, "hostname"));
      if (now.kept.server.empty()) now.kept.server = plain_text(stated(last, "sv_hostname"));
      best = std::move(now);
    }
    now = Level{};
  };
  const auto look = [&] {
    const DemoState& s = d.state;
    if (s.map.empty()) return;
    if (!met || s.levels != levels || s.map != now.kept.map) {
      close();
      met = true;
      levels = s.levels;
      now.kept.map = s.map;
      now.begun = s.time;
      last.serverinfo.clear();
    }
    take_frame(now, s);
    last.format = s.format;
    if (!s.serverinfo.empty() && s.serverinfo != last.serverinfo) last.serverinfo = s.serverinfo;
    if (start == 0)
      for (const DemoPrint& p : s.prints)
        if (const auto t = demo_day_line(p.text)) start = *t;
  };
  look();
  while (next_frame(d, why) == DemoRead::frame) look();
  close();
  if (best.kept.map.empty()) return false;
  out = std::move(best.kept);
  out.format = d.state.format;
  out.game = d.state.module != nullptr ? d.state.module->id : "";
  out.start_s = start;
  const auto own = static_cast<size_t>(d.state.player);
  if (d.state.format != DemoFormat::multiview && d.state.format != DemoFormat::q2_multiview &&
      d.eyes_source == nullptr && own < kSlots)
    out.recorder = d.state.names[own];
  return true;
}

bool read_demo_board_file(const std::string& path, DemoBoard& out, std::string& why,
                          const GameAdapter* game) {
  out = DemoBoard{};
  std::vector<uint8_t> bytes;
  std::error_code ec;
  if (std::filesystem::file_size(path, ec) > ge::vfs::kUnpackLimit || ec) {
    why = ec ? "Can't read it: " + ec.message() : "It is too large for a recording.";
    return false;
  }
  if (!ge::core::read_file(path, bytes)) {
    why = "Can't open it. Check that the game may read it.";
    return false;
  }
  return read_demo_board_bytes(
      std::move(bytes), std::filesystem::path(path).filename().generic_string(), out, why, game);
}

bool read_demo_board_bytes(std::vector<uint8_t> bytes, std::string_view name, DemoBoard& out,
                           std::string& why, const GameAdapter* game) {
  out = DemoBoard{};
  ge::replay::Meta meta;
  if (ge::replay::is_stream(bytes)) meta = ge::replay::ged_meta(bytes);
  Demo d;
  if (game != nullptr) {  // its own reader, which says itself when the recording is another's
    if (!game->open_demo(*game, std::move(bytes), d, why)) {
      out.other_game = d.other_game;
      return false;
    }
  } else if (!open_demo(std::move(bytes), d, why)) {
    why = "Not a recording this game plays: " + why;
    return false;
  }
  if (!read_demo_board(d, out)) {
    why = "The recording names no level, so there is nothing to show.";
    return false;
  }
  for (const auto& [key, value] : meta) {
    if (key == "start") out.start_s = std::atoll(value.c_str());
    // The header's mode is told by how many played; the game's own word, read above, knows more.
    if (key == "mode" && out.mode.empty()) out.mode = value;
    if (key == "server" && !value.empty()) out.server = plain_text(value);
  }
  if (out.start_s == 0) out.start_s = demo_day_name(name).value_or(0);
  return true;
}

}  // namespace shooters_edge::client
