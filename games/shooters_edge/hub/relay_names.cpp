// ge:summary The QuakeWorld relays' recording names read into mode, sides, map and date for the hub
// ge:keywords hub relay-demos mvd demo-name sides map date
// ge:skill net
// ge:test tests/shooters_edge_hub_relay_names_test.cpp
#include "shooters_edge/hub/relay_names.hpp"

#include <cctype>
#include <cstdint>
#include <string>

namespace shooters_edge::hub {

namespace {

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

// Days from 1970-01-01 to a civil date (proleptic Gregorian).
int64_t days_from_civil(int y, int m, int d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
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
  return days_from_civil(y, mo, d) * 86400 + int64_t{h} * 3600 + int64_t{mi} * 60;
}

}  // namespace

bool relay_demo_name(std::string_view name, ge::hub::RelayDemoRow& out) {
  const size_t open = name.rfind('['), close = name.rfind(']');
  const size_t under = name.find('_');
  if (open == std::string_view::npos || close == std::string_view::npos || close < open ||
      under == std::string_view::npos || under > open)
    return false;
  std::string mode(name.substr(0, under));
  std::string_view sides = name.substr(under + 1, open - under - 1);
  if (mode == "duel") {
    for (const std::string_view kind : {std::string_view("midair_"), std::string_view("bf_")})
      if (sides.substr(0, kind.size()) == kind) sides.remove_prefix(kind.size());
    mode = "1on1";
  }
  out.mode = mode;
  out.map = std::string(name.substr(open + 1, close - open - 1));
  out.sides.clear();
  if (const size_t vs = sides.find("_vs_"); vs != std::string_view::npos) {
    out.sides.emplace_back(sides.substr(0, vs));
    out.sides.emplace_back(sides.substr(vs + 4));
  } else if (!sides.empty()) {
    out.sides.emplace_back(sides);
  }
  out.time_s = name_date(name.substr(close + 1));
  return !out.map.empty();
}

}  // namespace shooters_edge::hub
