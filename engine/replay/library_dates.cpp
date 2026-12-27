// Dates read: the text cut into its parts, the parts told apart by how many digits they have.
//
// ge:summary Partial dates parsed: parts by their mark, month names, the day first, spans
// ge:keywords date parse parts month-names range year-first day-first
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#include "replay/library_dates.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <limits>
#include <utility>

namespace ge::replay {

namespace {

namespace ch = std::chrono;

struct Part {
  int n = 0;
  size_t digits = 0;  // 0: a month's name
  bool year() const { return digits == 4 && n >= 1970; }
};

unsigned month_named(std::string_view s) {
  constexpr std::string_view kNames[] = {"january",   "february", "march",    "april",
                                         "may",       "june",     "july",     "august",
                                         "september", "october",  "november", "december"};
  for (unsigned m = 0; m < 12; m++)
    if (s == kNames[m] || s == kNames[m].substr(0, 3) || (m == 8 && s == "sept")) return m + 1;
  return 0;
}

std::optional<Part> read_part(std::string_view s) {
  Part p;
  if (const unsigned m = month_named(s); m != 0) {
    p.n = static_cast<int>(m);
    return p;
  }
  const auto [end, bad] = std::from_chars(s.data(), s.data() + s.size(), p.n);
  if (bad != std::errc() || end != s.data() + s.size() || p.n < 1) return std::nullopt;
  p.digits = s.size();
  return p;
}

int64_t number(ch::year_month_day d) { return ch::sys_days(d).time_since_epoch().count(); }

// The span of a year, of its month, or of the one day.
std::optional<AskedDate> span(int year, int month, int day) {
  if (month < 0 || month > 12 || day < 0 || day > 31) return std::nullopt;
  const ch::year_month_day first{ch::year(year), ch::month(month == 0 ? 1u : unsigned(month)),
                                 ch::day(day == 0 ? 1u : unsigned(day))};
  if (!first.ok()) return std::nullopt;
  AskedDate out;
  out.from = number(first);
  out.to = month == 0 ? number(first + ch::years(1))
           : day == 0 ? number(first + ch::months(1))
                      : out.from + 1;
  return out;
}

std::optional<AskedDate> of_parts(const std::array<Part, 3>& p, size_t n) {
  if (n == 1) return p[0].year() ? span(p[0].n, 0, 0) : std::nullopt;
  if (n == 2) {
    if (p[0].year() && p[1].digits <= 2) return span(p[0].n, p[1].n, 0);
    if (p[1].year() && p[0].digits <= 2) return span(p[1].n, p[0].n, 0);
    return std::nullopt;
  }
  if (p[0].year())
    return p[1].digits <= 2 && p[2].digits <= 2 && p[2].digits > 0 ? span(p[0].n, p[1].n, p[2].n)
                                                                   : std::nullopt;
  if (!p[2].year() || p[0].digits > 2 || p[1].digits > 2) return std::nullopt;
  int day = p[0].n, month = p[1].n;
  if (p[0].digits == 0 && p[1].digits == 0) return std::nullopt;
  if (p[0].digits == 0 || (month > 12 && p[1].digits != 0)) std::swap(day, month);
  return span(p[2].n, month, day);
}

// One date, no span of two.
std::optional<AskedDate> one_date(std::string_view s, int64_t today) {
  if (s == "today") return AskedDate{today, today + 1};
  if (s == "yesterday") return AskedDate{today - 1, today};
  const size_t at = s.find_first_of("-/. ");
  const char mark = at == std::string_view::npos ? '\0' : s[at];
  std::array<Part, 3> parts;
  size_t n = 0, named = 0;
  while (true) {
    const size_t end = mark == '\0' ? std::string_view::npos : s.find(mark);
    const auto part = read_part(s.substr(0, end));
    if (!part || n == parts.size()) return std::nullopt;
    parts[n++] = *part;
    named += part->digits == 0 ? 1 : 0;
    if (end == std::string_view::npos) break;
    s.remove_prefix(end + 1);
  }
  if (mark == ' ' && named != 1) return std::nullopt;
  if (n == 2 && named == 1 && parts[parts[0].digits == 0 ? 1 : 0].digits <= 2) {
    const bool month_first = parts[0].digits == 0;
    AskedDate out;
    out.month = static_cast<unsigned>(parts[month_first ? 0 : 1].n);
    out.day = static_cast<unsigned>(parts[month_first ? 1 : 0].n);
    const ch::month_day d{ch::month(out.month), ch::day(out.day)};
    return d.ok() ? std::optional(out) : std::nullopt;
  }
  return of_parts(parts, n);
}

}  // namespace

bool AskedDate::holds(int64_t on) const {
  if (month == 0) return on >= from && on < to;
  if (on < -100000000 || on > 100000000) return false;
  const ch::year_month_day d{ch::sys_days(ch::days(static_cast<int>(on)))};
  return unsigned(d.month()) == month && unsigned(d.day()) == day;
}

std::optional<AskedDate> read_date(std::string_view s, int64_t today) {
  size_t cut = s.find("..");
  size_t width = 2;
  if (cut == std::string_view::npos) {
    if (s.size() != 9 || s[4] != '-') return one_date(s, today);
    cut = 4;  // 2021-2023
    width = 1;
  }
  const std::string_view a = s.substr(0, cut), b = s.substr(cut + width);
  if (a.empty() && b.empty()) return std::nullopt;
  AskedDate out{std::numeric_limits<int64_t>::min(), std::numeric_limits<int64_t>::max()};
  if (!a.empty()) {
    const auto first = one_date(a, today);
    if (!first || first->month != 0) return std::nullopt;
    out.from = first->from;
  }
  if (!b.empty()) {
    const auto last = one_date(b, today);
    if (!last || last->month != 0) return std::nullopt;
    out.to = last->to;
  }
  return out;
}

}  // namespace ge::replay
