// A demo's file name from a template (demo_name.hpp).
//
// ge:summary A demo's file name from a template, defined
// ge:keywords demo-name fill_demo_name free_demo_name
// ge:skill replay
// ge:test tests/replay_demo_name_test.cpp
#include "replay/demo_name.hpp"

#include <cstdio>
#include <ctime>
#include <system_error>

namespace ge::replay {

namespace {

bool word_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

// A character no file system takes in a name, or a control character.
bool unsafe(char c) {
  const auto u = static_cast<unsigned char>(c);
  return u < 32 || u == 127 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
         c == '"' || c == '<' || c == '>' || c == '|';
}

// Runs of '_' folded to one and '_' '-' '.' trimmed off both ends.
std::string fold(std::string_view s) {
  std::string out;
  for (const char c : s)
    if (c != '_' || out.empty() || out.back() != '_') out += c;
  const auto edge = [](char c) { return c == '_' || c == '-' || c == '.'; };
  size_t b = 0, e = out.size();
  while (b < e && edge(out[b])) b++;
  while (e > b && edge(out[e - 1])) e--;
  return out.substr(b, e - b);
}

// Days since 1970-01-01 to a civil date (proleptic Gregorian).
void civil(int64_t days, int64_t& y, int& m, int& d) {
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

std::string two(int64_t v) {
  char b[24];
  std::snprintf(b, sizeof b, "%02lld", static_cast<long long>(v));
  return b;
}

bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
    if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
    if (x != y) return false;
  }
  return true;
}

// The sides with the pov's first (its team, or its own side without teams).
std::vector<DemoSide> pov_first(const DemoNameFacts& f, bool& found) {
  std::vector<DemoSide> sides = f.sides;
  found = false;
  if (f.pov.empty()) return sides;
  for (size_t i = 0; i < sides.size() && !found; i++)
    for (const std::string& p : sides[i].players)
      if (same_name(p, f.pov)) {
        found = true;
        if (i != 0) {
          DemoSide mine = std::move(sides[i]);
          sides.erase(sides.begin() + static_cast<std::ptrdiff_t>(i));
          sides.insert(sides.begin(), std::move(mine));
        }
        break;
      }
  return sides;
}

std::string side_name(const DemoSide& s) {
  if (!s.name.empty()) return demo_name_part(s.name);
  return s.players.empty() ? std::string() : demo_name_part(s.players.front());
}

std::string joined(const std::vector<DemoSide>& sides) {
  std::string out;
  for (const DemoSide& s : sides)
    if (const std::string n = side_name(s); !n.empty()) out += (out.empty() ? "" : "_vs_") + n;
  return out;
}

// One word's value, already cleaned; false for a word the template language lacks.
bool value_of(std::string_view word, const DemoNameFacts& f, std::string& out) {
  const int64_t local = f.unix_s + f.utc_offset_s;
  const int64_t days = (local >= 0 ? local : local - 86399) / 86400;
  const int64_t secs = local - days * 86400;
  int64_t y = 0;
  int mo = 0, d = 0;
  civil(days, y, mo, d);
  bool found = false;
  const std::vector<DemoSide> sides = pov_first(f, found);
  if (word == "date") {
    out = std::to_string(y) + "-" + two(mo) + "-" + two(d);
  } else if (word == "time") {
    out = two(secs / 3600) + "-" + two(secs / 60 % 60) + "-" + two(secs % 60);
  } else if (word == "year") {
    out = std::to_string(y);
  } else if (word == "month") {
    out = two(mo);
  } else if (word == "day") {
    out = two(d);
  } else if (word == "hour") {
    out = two(secs / 3600);
  } else if (word == "minute") {
    out = two(secs / 60 % 60);
  } else if (word == "second") {
    out = two(secs % 60);
  } else if (word == "map") {
    out = demo_name_part(f.map);
  } else if (word == "game") {
    out = demo_name_part(f.game);
  } else if (word == "mode") {
    out = demo_name_part(f.mode);
    if (out.empty() && f.teams && sides.size() >= 2) {  // the sides' sizes: 4on4, 3on2
      for (const DemoSide& s : sides)
        out += (out.empty() ? "" : "on") + std::to_string(s.players.size());
    } else if (out.empty() && !f.teams) {
      out = sides.size() == 2 ? "1on1" : sides.size() >= 3 ? "ffa" : "";
    }
  } else if (word == "server") {
    out = demo_name_part(f.server);
  } else if (word == "player") {
    out = demo_name_part(f.pov);
  } else if (word == "pov") {
    const std::string p = demo_name_part(f.pov);
    out = p.empty() ? "multiview" : "pov-" + p;
  } else if (word == "team") {
    out = sides.empty() || (!f.pov.empty() && !found) ? std::string() : side_name(sides[0]);
  } else if (word == "enemy") {
    out = sides.size() < 2 || (!f.pov.empty() && !found) ? std::string() : side_name(sides[1]);
  } else if (word == "teams") {
    out = joined(sides);
  } else if (word == "versus") {
    if (f.teams || sides.size() == 2)
      out = joined(sides);
    else if (sides.size() >= 3)
      out = "ffa";
    else if (sides.size() == 1)
      out = "solo";
    else
      out.clear();
  } else {
    return false;
  }
  return true;
}

// `tmpl` from `pos` to `end` filled; `empty` set when a known word in it came out empty.
std::string fill_span(std::string_view tmpl, const DemoNameFacts& f, bool& empty) {
  std::string out;
  for (size_t i = 0; i < tmpl.size();) {
    if (tmpl[i] == '{') {
      const size_t close = tmpl.find('}', i + 1);
      if (close != std::string_view::npos) {
        const std::string_view word = tmpl.substr(i + 1, close - i - 1);
        std::string v;
        if (value_of(word, f, v)) {
          if (v.empty()) empty = true;
          out += v;
        } else {
          out += tmpl.substr(i, close - i + 1);  // an unknown word stays as written
        }
        i = close + 1;
        continue;
      }
    }
    out += unsafe(tmpl[i]) || tmpl[i] == ' ' ? '_' : tmpl[i];
    i++;
  }
  return out;
}

}  // namespace

std::string demo_name_part(std::string_view value) {
  std::string out;
  for (const char c : value) out += word_char(c) || c == '-' || c == '.' ? c : '_';
  return fold(out);
}

std::string fill_demo_name(std::string_view tmpl, const DemoNameFacts& facts) {
  std::string out;
  for (size_t i = 0; i < tmpl.size();) {
    if (tmpl[i] == '[') {
      const size_t close = tmpl.find(']', i + 1);
      if (close != std::string_view::npos) {
        bool empty = false;
        const std::string part = fill_span(tmpl.substr(i + 1, close - i - 1), facts, empty);
        if (!empty) out += part;  // a part with an empty word is dropped whole
        i = close + 1;
        continue;
      }
    }
    const size_t next = tmpl.find('[', i + 1);
    const size_t end = next == std::string_view::npos ? tmpl.size() : next;
    bool empty = false;
    out += fill_span(tmpl.substr(i, end - i), facts, empty);
    i = end;
  }
  std::string name = fold(out);
  if (name.size() > kDemoNameMost) name = fold(name.substr(0, kDemoNameMost));
  return name.empty() ? "demo" : name;
}

std::string free_demo_name(const std::filesystem::path& dir, std::string_view stem,
                           std::span<const std::string_view> extensions) {
  const auto taken = [&](const std::string& s) {
    std::error_code ec;
    for (const std::string_view ext : extensions)
      if (std::filesystem::exists(dir / (s + std::string(ext)), ec)) return true;
    return false;
  };
  std::string name(stem);
  for (int n = 2; taken(name) && n < 100000; n++)
    name = std::string(stem) + "_" + std::to_string(n);
  return name;
}

int32_t local_utc_offset(int64_t unix_s) {
  const auto t = static_cast<std::time_t>(unix_s);
  std::tm local{}, utc{};
#if defined(_WIN32)
  if (localtime_s(&local, &t) != 0 || gmtime_s(&utc, &t) != 0) return 0;
#else
  if (localtime_r(&t, &local) == nullptr || gmtime_r(&t, &utc) == nullptr) return 0;
#endif
  // The two broken-down times as seconds of one scale; their difference is the offset.
  const auto secs = [](const std::tm& m) {
    int64_t y = int64_t{m.tm_year} + 1900;
    const int mo = m.tm_mon + 1;
    y -= mo <= 2 ? 1 : 0;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + m.tm_mday - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const int64_t days = era * 146097 + doe - 719468;
    return days * 86400 + m.tm_hour * 3600 + m.tm_min * 60 + m.tm_sec;
  };
  return static_cast<int32_t>(secs(local) - secs(utc));
}

void add_demo_name_cvars(console::Cvars& cvars, uint32_t flags, std::string* pov,
                         std::string* multiview) {
  constexpr double kAny = 1e300;
  const console::CvarSpec p{
      .name = "demo_name_pov",
      .fallback = kDemoNamePov,
      .flags = flags,
      .help = "How a demo seen by one player is named.",
      .kind = console::CvarKind::text,
      .min = -kAny,
      .max = kAny,
      .values =
          "TEXT: the name, with {date} {time} {map} {team} {enemy} {versus} {player} {pov} "
          "{mode} {game} {server} filled in; a part in [brackets] is left out when a word "
          "in it is empty"};
  const console::CvarSpec m{
      .name = "demo_name_multiview",
      .fallback = kDemoNameMultiview,
      .flags = flags,
      .help = "How a demo of every player at once is named.",
      .kind = console::CvarKind::text,
      .min = -kAny,
      .max = kAny,
      .values = "TEXT: the name, with the same words as demo_name_pov; {pov} reads multiview"};
  if (pov != nullptr)
    cvars.bind(p, pov);
  else
    cvars.add(p);
  if (multiview != nullptr)
    cvars.bind(m, multiview);
  else
    cvars.add(m);
}

}  // namespace ge::replay
