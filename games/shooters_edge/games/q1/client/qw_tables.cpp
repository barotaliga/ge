// A QuakeWorld server's closing tables read (qw_tables.hpp).
//
// ge:summary The closing tables a QuakeWorld server prints, read into the match's rows
// ge:keywords quakeworld player-statistics closing-table fields percent
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#include "shooters_edge/games/q1/client/qw_tables.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace shooters_edge::client {

namespace {

std::string_view trimmed(std::string_view t) {
  while (!t.empty() && t.front() == ' ') t.remove_prefix(1);
  while (!t.empty() && t.back() == ' ') t.remove_suffix(1);
  return t;
}

// The whole of `t` as a number (strtod: not every library reads a double by from_chars).
std::optional<double> number(std::string_view t) {
  if (t.empty() || t.find_first_not_of("0123456789.-") != std::string_view::npos) return {};
  const std::string text(t);  // ended by a zero, as strtod reads
  char* end = nullptr;
  const double v = std::strtod(text.c_str(), &end);
  if (end != text.c_str() + text.size()) return {};
  return v;
}
md::Whole whole(std::string_view t) {
  int64_t v = 0;
  const auto [end, ec] = std::from_chars(t.data(), t.data() + t.size(), v);
  if (t.empty() || ec != std::errc() || end != t.data() + t.size()) return {};
  return v;
}

std::vector<std::string_view> words_of(std::string_view t) {
  std::vector<std::string_view> out;
  for (t = trimmed(t); !t.empty(); t = trimmed(t)) {
    const size_t n = std::min(t.find(' '), t.size());
    out.push_back(t.substr(0, n));
    t.remove_prefix(n);
  }
  return out;
}

md::Weapon& weapon(md::Stats& s, std::string_view name) {
  for (auto& [key, w] : s.weapons)
    if (key == name) return w;
  return s.weapons.emplace_back(std::string(name), md::Weapon{}).second;
}
md::Item& item(md::Stats& s, std::string_view name) {
  for (auto& [key, i] : s.items)
    if (key == name) return i;
  return s.items.emplace_back(std::string(name), md::Item{}).second;
}

// A player's own line: his name, his score, and in brackets the score less his deaths.
struct Scored {
  std::string_view name;
  int64_t score = 0, rank = 0;
  md::Whole team_kills;
};

std::optional<Scored> scored(std::string_view line) {
  for (size_t open = line.rfind('('); open != std::string_view::npos && open > 0;
       open = line.rfind('(', open - 1)) {
    const size_t close = line.find(')', open);
    if (close == std::string_view::npos) continue;
    const md::Whole rank = whole(line.substr(open + 1, close - open - 1));
    if (!rank) continue;
    const std::string_view before = trimmed(line.substr(0, open));
    const size_t gap = before.rfind(' ');
    if (gap == std::string_view::npos) continue;
    const md::Whole score = whole(before.substr(gap + 1));
    if (!score) continue;
    Scored s{
        .name = trimmed(before.substr(0, gap)), .score = *score, .rank = *rank, .team_kills = {}};
    if (const auto rest = words_of(line.substr(close + 1)); !rest.empty())
      s.team_kills = whole(rest[0]);
    return s;
  }
  return {};
}

// "ga:1 ya:2 ra:3": every pair with a figure.
template <class F>
void pairs(std::string_view rest, F&& take) {
  for (const std::string_view w : words_of(rest)) {
    const size_t colon = w.find(':');
    if (colon == std::string_view::npos) continue;
    if (const auto v = number(w.substr(colon + 1))) take(w.substr(0, colon), *v);
  }
}

constexpr std::string_view kGuns[] = {"axe", "ssg", "sng", "sg", "ng", "gl", "rl", "lg"};

void weapons_line(md::Stats& s, std::string_view rest) {
  md::Weapon* last = nullptr;
  bool blast = false;
  for (std::string_view w : words_of(rest)) {
    if (w.starts_with('(') && w.ends_with(')') && last != nullptr) {
      w = w.substr(1, w.size() - 2);
      const size_t slash = w.find('/');
      if (slash == std::string_view::npos) {
        last->damage_given = whole(w);
      } else {
        (blast ? last->blast_hits : last->hits) = whole(w.substr(0, slash));
        last->shots = whole(w.substr(slash + 1));
      }
      continue;
    }
    last = nullptr;
    for (const std::string_view gun : kGuns) {
      if (!w.starts_with(gun)) continue;
      std::string_view n = w.substr(gun.size());
      const bool percent = n.ends_with('%');
      if (percent) n.remove_suffix(1);
      const auto v = number(n);
      if (!v) break;
      last = &weapon(s, gun);
      blast = gun == "rl" || gun == "gl";
      if (percent)
        (blast ? last->blast_pct : last->accuracy_pct) = v;
      else
        last->hits = std::llround(*v);
      break;
    }
  }
}

void stat_line(md::Stats& s, std::string_view label, std::string_view rest) {
  const auto n = [](double v) { return static_cast<int64_t>(std::llround(v)); };
  if (label == "Wp") {
    weapons_line(s, rest);
  } else if (label == "RL skill") {
    pairs(rest, [&](std::string_view k, double v) {
      if (k == "dh") weapon(s, "rl").hits = n(v);
    });
  } else if (label == "Armr&mhs" || label == "Armors" || label == "Powerups") {
    static constexpr std::pair<std::string_view, std::string_view> kTaken[] = {
        {"ga", "armor_green"}, {"ya", "armor_yellow"}, {"ra", "armor_red"}, {"mh", "health_100"},
        {"Q", "quad"},         {"P", "pent"},          {"R", "ring"}};
    pairs(rest, [&](std::string_view k, double v) {
      for (const auto& [key, name] : kTaken)
        if (k == key) item(s, name).taken = n(v);
    });
  } else if (label == "RL" || label == "LG") {
    md::Weapon& w = weapon(s, label == "RL" ? "rl" : "lg");
    pairs(rest, [&](std::string_view k, double v) {
      if (k == "Took") w.picked_up_new = n(v);
      if (k == "Killed") w.armed_kills = n(v);
      if (k == "Dropped") w.dropped = n(v);
      if (k == "Xfer") w.handed_over = n(v);
    });
  } else if (label == "Damage") {
    pairs(rest, [&](std::string_view k, double v) {
      if (k == "Tkn") s.damage_taken = n(v);
      if (k == "Gvn") s.damage_given = n(v);
      if (k == "Tm") s.damage_team = n(v);
      if (k == "Self") s.damage_self = n(v);
    });
  } else if (label == "Time") {
    pairs(rest, [&](std::string_view k, double v) {
      if (k == "Quad") item(s, "quad").held_ms = n(v * 1000);
      if (k == "Control") s.control_ms = n(v * 1000);
    });
  } else if (label == "Streaks") {
    pairs(rest, [&](std::string_view k, double v) {
      if (k == "Frags") s.spree_max = n(v);
      if (k == "QuadRun") s.quad_spree_max = n(v);
    });
  } else if (label == "SpawnFrags") {
    std::string_view v = trimmed(rest);
    if (v.starts_with('[') && v.ends_with(']')) v = v.substr(1, v.size() - 2);
    s.spawn_kills = whole(v);
  } else if (label == "Speed") {
    pairs(rest, [&](std::string_view k, double v) {
      if (k == "max") s.speed_max = v;
      if (k == "average") s.speed_avg = v;
    });
  }
}

}  // namespace

void QwTables::line(DemoGather& g, GatherMatch& m, std::string_view plain) {
  const std::string_view t = trimmed(plain);
  if (t.empty()) return;
  if (t.find("match statistics") != std::string_view::npos || t.starts_with("Team [") ||
      t.starts_with("Team scores")) {
    of_ = kNobody;
    return;
  }
  const size_t colon = t.find(':');
  // "[red]: Wp:lg30%", a whole team's; "[red]: 143 . 55.4%", its score.
  if (t.front() == '[' && colon != std::string_view::npos && colon > 1 && t[colon - 1] == ']' &&
      (colon + 1 == t.size() || t[colon + 1] == ' ')) {
    of_ = kNobody;
    const auto rest = words_of(t.substr(colon + 1));
    if (!rest.empty())
      if (const md::Whole score = whole(rest[0])) g.team_score(m, t.substr(1, colon - 2), *score);
    return;
  }
  if (const auto s = scored(t)) {
    std::string_view name = s->name;
    if (name.ends_with(':')) name.remove_suffix(1);
    GatherRow* r = g.row_named(m, name);
    if (r == nullptr && name.starts_with('['))
      if (const size_t end = name.find("] "); end != std::string_view::npos)
        r = g.row_named(m, trimmed(name.substr(end + 2)));
    if (r == nullptr) {
      of_ = kNobody;
      return;
    }
    of_ = static_cast<size_t>(r - m.rows.data());
    if (r->told.score) return;  // the hidden statistics say more
    r->told.score = s->score;
    if (s->score >= s->rank) r->told.deaths = s->score - s->rank;
    if (s->team_kills) {
      if (!r->told.stats) r->told.stats.emplace();
      r->told.stats->team_kills = s->team_kills;
    }
    return;
  }
  if (of_ >= m.rows.size() || colon == std::string_view::npos) return;
  md::MatchPlayer& told = m.rows[of_].told;
  if (!told.stats) told.stats.emplace();
  stat_line(*told.stats, t.substr(0, colon), t.substr(colon + 1));
}

}  // namespace shooters_edge::client
