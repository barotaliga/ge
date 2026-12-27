// A recording's file name read into its match (recording_name.hpp).
//
// ge:summary A recording's file name read into its mode, sides, map and date
// ge:keywords demo-name mvd sides map date facts_from_name
// ge:skill replay
// ge:test tests/shooters_edge_hub_relay_names_test.cpp
#include "shooters_edge/classic/content/recording_name.hpp"

#include <cctype>
#include <chrono>
#include <cstdint>
#include <string>
#include <utility>

namespace ge::classic {

namespace {

namespace gr = ge::replay;

bool digits(std::string_view s) {
  if (s.empty()) return false;
  for (const char c : s)
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  return true;
}

int number(std::string_view s) {
  int n = 0;
  for (const char c : s) n = n * 10 + (c - '0');
  return n;
}

// Days since 1970-01-01 of a date of the proleptic Gregorian calendar.
int64_t days_since_epoch(int y, int m, int d) {
  namespace ch = std::chrono;
  const ch::sys_days day{ch::year{y} / ch::month{static_cast<unsigned>(m)} /
                         ch::day{static_cast<unsigned>(d)}};
  return day.time_since_epoch().count();
}

// "20261019-1608" or "261019-1608" (and whatever follows) as Unix seconds; 0 when not a date.
int64_t name_date(std::string_view s) {
  const size_t dash = s.find('-');
  if (dash == std::string_view::npos || s.size() < dash + 5) return 0;
  const std::string_view date = s.substr(0, dash), time = s.substr(dash + 1, 4);
  if (!digits(date) || !digits(time) || (date.size() != 6 && date.size() != 8)) return 0;
  int y = number(date.substr(0, date.size() - 4));
  if (date.size() == 6) y += 2000;
  const int mo = number(date.substr(date.size() - 4, 2)), d = number(date.substr(date.size() - 2));
  const int h = number(time.substr(0, 2)), mi = number(time.substr(2));
  if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59) return 0;
  return days_since_epoch(y, mo, d) * 86400 + int64_t{h} * 3600 + int64_t{mi} * 60;
}

}  // namespace

bool read_relay_name(std::string_view name, RecordingNameParts& out) {
  out = {};
  const size_t open = name.rfind('['), close = name.rfind(']');
  const size_t under = name.find('_');
  if (open == std::string_view::npos || close == std::string_view::npos || close < open + 2 ||
      under == std::string_view::npos || under > open)
    return false;
  out.mode = std::string(name.substr(0, under));
  std::string_view sides = name.substr(under + 1, open - under - 1);
  if (out.mode == "duel") {
    for (const std::string_view kind :
         {std::string_view("midair_"), std::string_view("bf_"), std::string_view("dmm4_")})
      if (sides.starts_with(kind)) sides.remove_prefix(kind.size());
    out.mode = "1on1";
  }
  out.map = std::string(name.substr(open + 1, close - open - 1));
  if (const size_t vs = sides.find("_vs_"); vs != std::string_view::npos)
    out.sides = {std::string(sides.substr(0, vs)), std::string(sides.substr(vs + 4))};
  else if (!sides.empty())
    out.sides = {std::string(sides)};
  out.time_s = name_date(name.substr(close + 1));
  return true;
}

namespace {

// The last `_word` of `s` taken off it; the whole of it when there is no `_`.
std::string_view take_last(std::string_view& s) {
  const size_t at = s.rfind('_');
  const std::string_view word = at == std::string_view::npos ? s : s.substr(at + 1);
  s = at == std::string_view::npos ? std::string_view() : s.substr(0, at);
  return word;
}

bool is_mode(std::string_view s) {
  const size_t on = s.find("on");
  if (on != std::string_view::npos && digits(s.substr(0, on)) && digits(s.substr(on + 2)))
    return true;
  return s == "ffa" || s == "ctf" || s == "tdm" || s == "duel" || s == "solo";
}

bool own_shape(std::string_view name, RecordingNameParts& out) {
  if (name.size() < 12 || name[4] != '-' || name[7] != '-' || name[10] != '_') return false;
  const std::string date = std::string(name.substr(0, 4)) + std::string(name.substr(5, 2)) +
                           std::string(name.substr(8, 2)) + "-1200";
  out.time_s = name_date(date);
  if (out.time_s == 0) return false;
  std::string_view rest = name.substr(11);
  rest = rest.substr(0, rest.find('.'));
  if (const size_t pov = rest.find("_pov-"); pov != std::string_view::npos) {
    out.pov = std::string(rest.substr(pov + 5));
    rest = rest.substr(0, pov);
  }
  if (rest.ends_with("_multiview")) rest.remove_suffix(10);
  const size_t vs = rest.find("_vs_");
  std::string_view after = vs == std::string_view::npos ? rest : rest.substr(vs + 4);
  std::string_view word = take_last(after);
  if (is_mode(word)) {
    out.mode = word == "duel" ? "1on1" : std::string(word);
    word = take_last(after);
  }
  out.map = std::string(word);
  if (vs != std::string_view::npos && !after.empty())
    out.sides = {std::string(rest.substr(0, vs)), std::string(after)};
  return !out.map.empty();
}

}  // namespace

bool facts_from_name(std::string_view name, gr::RecordingFacts& out) {
  RecordingNameParts p;
  if (!read_relay_name(name, p)) {
    p = {};
    if (!own_shape(name, p)) return false;
  }
  out.mode = p.mode;
  out.map = p.map;
  out.recorder = p.pov;
  out.start_s = p.time_s;
  if (p.sides.size() != 2) return true;
  out.teamplay = p.mode != "1on1";
  for (const std::string& side : p.sides) {
    if (out.teamplay) {
      out.teams.push_back({side});
    } else {
      ge::replay::RecordedPlayer player;
      player.name = side;
      out.players.push_back(std::move(player));
    }
  }
  return true;
}

}  // namespace ge::classic
