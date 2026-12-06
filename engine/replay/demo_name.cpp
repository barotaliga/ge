// A recording's name: the template read word by word, the values cleaned, the calendar worked out
// from Unix seconds in integers, the local zone asked of the C library once per name, and the
// folder looked at for the first free stem.
//
// ge:summary The demo name filler: template parsing, value cleaning, the calendar, a free stem
// ge:keywords demo-name fill_demo_name free_demo_name demo_clock local_utc_offset
// ge:keywords days-from-civil civil-from-days clean-value
// ge:skill replay
// ge:test tests/replay_demo_name_test.cpp
#include "replay/demo_name.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <limits>
#include <system_error>

namespace ge::replay {

namespace {

// Days since 1970-01-01 to a civil date (proleptic Gregorian), and back.
void civil_from_days(int64_t days, int64_t& y, int& m, int& d) {
  days += 719468;
  const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  const int64_t doe = days - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = yoe + era * 400 + (m <= 2 ? 1 : 0);
}

int64_t days_from_civil(int64_t y, int m, int d) {
  y -= m <= 2 ? 1 : 0;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

bool word_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
         c == '.';
}

// A value as a part of a file name: letters, digits, '-' and '.', anything else one '_', no '_'
// at either end.
std::string clean_value(std::string_view v) {
  std::string out;
  for (const char c : v) {
    if (word_char(c))
      out += c;
    else if (!out.empty() && out.back() != '_')
      out += '_';
  }
  while (!out.empty() && out.back() == '_') out.pop_back();
  return out;
}

// The template's own text, kept as written but for what no file name may hold on some platform.
char literal_char(char c) {
  const auto u = static_cast<unsigned char>(c);
  if (u < 0x20 || u == 0x7f) return '_';
  switch (c) {
    case '<':
    case '>':
    case ':':
    case '"':
    case '/':
    case '\\':
    case '|':
    case '?':
    case '*':
    case ' ':
      return '_';
    default:
      return c;
  }
}

std::string two(int v) {
  char b[8];
  std::snprintf(b, sizeof b, "%02d", v);
  return b;
}

bool same_word(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    if (lower(a[i]) != lower(b[i])) return false;
  }
  return true;
}

// The sides with the recording's player's first, when the player is found on one.
std::vector<const DemoSide*> ordered_sides(const DemoNameFacts& f) {
  std::vector<const DemoSide*> out;
  out.reserve(f.sides.size());
  for (const DemoSide& s : f.sides) out.push_back(&s);
  if (f.pov.empty()) return out;
  const auto mine = std::find_if(out.begin(), out.end(), [&](const DemoSide* s) {
    return s->name == f.pov ||
           std::find(s->players.begin(), s->players.end(), f.pov) != s->players.end();
  });
  if (mine != out.end()) std::rotate(out.begin(), mine, mine + 1);
  return out;
}

std::string side_name(const DemoSide& s) {
  return !s.name.empty() ? s.name : (s.players.empty() ? std::string() : s.players.front());
}

struct Words {
  DemoClock at;
  std::string versus, mode, team, enemy, teams;
  const DemoNameFacts* f = nullptr;
};

// One {word}'s value, cleaned; false for a word the template language does not know.
bool word_value(const Words& w, std::string_view word, std::string& out) {
  const DemoClock& c = w.at;
  char b[16];
  if (word == "date") {
    std::snprintf(b, sizeof b, "%04lld-%02d-%02d", static_cast<long long>(c.year), c.month, c.day);
    out = b;
  } else if (word == "time") {
    out = two(c.hour) + "-" + two(c.minute) + "-" + two(c.second);
  } else if (word == "year") {
    std::snprintf(b, sizeof b, "%04lld", static_cast<long long>(c.year));
    out = b;
  } else if (word == "month") {
    out = two(c.month);
  } else if (word == "day") {
    out = two(c.day);
  } else if (word == "hour") {
    out = two(c.hour);
  } else if (word == "minute") {
    out = two(c.minute);
  } else if (word == "second") {
    out = two(c.second);
  } else if (word == "map") {
    out = clean_value(w.f->map);
  } else if (word == "game") {
    out = clean_value(w.f->game);
  } else if (word == "mode") {
    out = clean_value(w.mode);
  } else if (word == "server") {
    out = clean_value(w.f->server);
  } else if (word == "player") {
    out = clean_value(w.f->pov);
  } else if (word == "team") {
    out = clean_value(w.team);
  } else if (word == "enemy") {
    out = clean_value(w.enemy);
  } else if (word == "teams") {
    out = w.teams;
  } else if (word == "versus") {
    out = w.versus;
  } else if (word == "pov") {
    const std::string p = clean_value(w.f->pov);
    out = p.empty() ? "multiview" : "pov-" + p;
  } else {
    return false;
  }
  return true;
}

// The sides' names, each cleaned, joined by _vs_.
std::string joined(const std::vector<const DemoSide*>& sides) {
  std::string out;
  for (const DemoSide* s : sides) {
    const std::string n = clean_value(side_name(*s));
    if (n.empty()) continue;
    if (!out.empty()) out += "_vs_";
    out += n;
  }
  return out;
}

// Runs of '_' folded to one; no '_', '-' or '.' left at the start, nor '_', '-', '.' at the end.
std::string tidy(const std::string& in) {
  std::string out;
  for (const char c : in) {
    if (c == '_' && !out.empty() && out.back() == '_') continue;
    out += c;
  }
  const auto edge = [](char c) { return c == '_' || c == '-' || c == '.'; };
  size_t from = 0;
  while (from < out.size() && edge(out[from])) from++;
  out.erase(0, from);
  if (out.size() > kDemoNameMax) {
    size_t cut = kDemoNameMax;  // never inside a character of several bytes
    while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xc0) == 0x80) cut--;
    out.resize(cut);
  }
  while (!out.empty() && edge(out.back())) out.pop_back();
  return out;
}

}  // namespace

DemoClock demo_clock(int64_t unix_s, int64_t utc_offset_s) {
  const int64_t t = unix_s + utc_offset_s;
  const int64_t days = (t >= 0 ? t : t - 86399) / 86400;
  const int64_t secs = t - days * 86400;
  DemoClock c;
  civil_from_days(days, c.year, c.month, c.day);
  c.hour = static_cast<int>(secs / 3600);
  c.minute = static_cast<int>(secs / 60 % 60);
  c.second = static_cast<int>(secs % 60);
  return c;
}

int64_t local_utc_offset(int64_t unix_s) {
  const auto t = static_cast<std::time_t>(unix_s);
  std::tm local{};
#if defined(_WIN32)
  if (localtime_s(&local, &t) != 0) return 0;
#else
  if (localtime_r(&t, &local) == nullptr) return 0;
#endif
  const int64_t as_utc =
      days_from_civil(int64_t{local.tm_year} + 1900, local.tm_mon + 1, local.tm_mday) * 86400 +
      int64_t{local.tm_hour} * 3600 + int64_t{local.tm_min} * 60 + local.tm_sec;
  return as_utc - unix_s;
}

std::string demo_name_mode(const DemoNameFacts& f) {
  if (!f.mode.empty()) return f.mode;
  const size_t n = f.sides.size();
  if (!f.teams) {
    if (n == 0) return "";
    return n == 1 ? "solo" : n == 2 ? "1on1" : "ffa";
  }
  if (n != 2 || f.sides[0].players.empty() || f.sides[1].players.empty()) return "";
  return std::to_string(f.sides[0].players.size()) + "on" +
         std::to_string(f.sides[1].players.size());
}

std::string demo_name_versus(const DemoNameFacts& f) {
  const std::vector<const DemoSide*> sides = ordered_sides(f);
  if (f.teams || sides.size() == 2) return joined(sides);
  if (sides.empty()) return "";
  return sides.size() == 1 ? "solo" : "ffa";
}

std::string fill_demo_name(std::string_view tmpl, const DemoNameFacts& f) {
  Words w;
  w.f = &f;
  w.at = demo_clock(f.unix_s, f.utc_offset_s);
  const std::vector<const DemoSide*> sides = ordered_sides(f);
  w.versus = demo_name_versus(f);
  w.teams = joined(sides);
  if (!sides.empty()) w.team = side_name(*sides[0]);
  if (sides.size() > 1) w.enemy = side_name(*sides[1]);
  w.mode = demo_name_mode(f);
  // A word {versus} already says (ffa, solo) is not said twice.
  if (tmpl.find("{versus}") != std::string_view::npos && same_word(clean_value(w.mode), w.versus))
    w.mode.clear();

  std::string out, part;
  bool in_part = false, part_empty = false;
  for (size_t i = 0; i < tmpl.size(); i++) {
    const char c = tmpl[i];
    std::string& to = in_part ? part : out;
    if (c == '[' && !in_part) {
      in_part = true;
      part.clear();
      part_empty = false;
    } else if (c == ']' && in_part) {
      in_part = false;
      if (!part_empty) out += part;
    } else if (c == '{') {
      const size_t close = tmpl.find('}', i + 1);
      std::string value;
      if (close != std::string_view::npos &&
          word_value(w, tmpl.substr(i + 1, close - i - 1), value)) {
        if (value.empty()) part_empty = true;
        to += value;
        i = close;
      } else {
        to += c;  // not a word: kept as written
      }
    } else {
      to += literal_char(c);
    }
  }
  if (in_part && !part_empty) out += part;  // an unclosed [ keeps what followed it
  std::string name = tidy(out);
  return name.empty() ? "demo" : name;
}

void add_demo_name_cvars(console::Cvars& cvars, uint32_t flags, std::string* pov,
                         std::string* multiview) {
  if (pov->empty()) *pov = kDemoNamePov;
  if (multiview->empty()) *multiview = kDemoNameMultiview;
  const std::string pov_fallback = *pov, multiview_fallback = *multiview;
  constexpr double kAny = std::numeric_limits<double>::infinity();
  cvars.bind({.name = "demo_name_pov",
              .fallback = pov_fallback,
              .flags = flags,
              .help = kDemoNamePovHelp,
              .kind = console::CvarKind::text,
              .min = -kAny,
              .max = kAny,
              .values = kDemoNameValues},
             pov);
  cvars.bind({.name = "demo_name_multiview",
              .fallback = multiview_fallback,
              .flags = flags,
              .help = kDemoNameMultiviewHelp,
              .kind = console::CvarKind::text,
              .min = -kAny,
              .max = kAny,
              .values = kDemoNameValues},
             multiview);
}

std::string free_demo_name(const std::filesystem::path& dir, std::string_view stem,
                           std::initializer_list<std::string_view> extensions) {
  std::string name(stem);
  for (int k = 2; k <= 10000; k++) {
    bool taken = false;
    for (const std::string_view ext : extensions) {
      std::error_code ec;
      if (std::filesystem::exists(dir / (name + std::string(ext)), ec)) taken = true;
    }
    if (!taken) return name;
    name = std::string(stem) + "_" + std::to_string(k);
  }
  return name;
}

}  // namespace ge::replay
