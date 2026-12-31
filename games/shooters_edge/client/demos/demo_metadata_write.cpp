// What a recording's walk gathered (demo_metadata.hpp), written as the standard's document
// (docs/demo-metadata/README.md). Every figure says where it is from: the game told it, it was
// counted here, or it is a guess. What cannot be told for certain is left out.
//
// WHEN THE LINES ARE BELIEVED. Every kill, team kill, suicide and fall is worth a point or costs
// one, so the lines heard of a player must come to his score. A player whose lines do not has a
// death line this reader does not know, or a mod that counts another way: his figures are left out,
// and with them everyone's deaths by the lines, since nobody can say whose death it was that went
// unheard.
//
// ge:summary The people and matches gathered from a recording written as demo metadata
// ge:keywords demo-metadata write teams winner mode duel limits sources calculated inferred
// ge:keywords date_moved believed
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#include <algorithm>
#include <cmath>
#include <set>

#include "replay/demo_name.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kMoment = 30;  // s
// A lagging recording's clock runs short of the server's: this much of the limit is all of it.
constexpr double kOnTime = 0.95;

int64_t ms(double s) { return std::max<int64_t>(0, std::llround(s * 1000)); }

std::string person_name(DemoWords& words, std::string_view raw) {
  std::string plain = words.plain(raw);
  const size_t from = plain.find_first_not_of(' ');
  if (from == std::string::npos) return "?";
  return plain.substr(from, plain.find_last_not_of(' ') - from + 1);
}

md::Text raw_if_other(std::string_view raw, std::string_view name) {
  return raw == name ? md::Text() : md::Text(md::raw_text(raw));
}

bool lines_agree(const GatherRow& r) {
  const Counted& c = r.counted;
  return r.score && c.kills - c.team_kills - c.suicides - c.world_deaths == *r.score;
}

bool among(const std::vector<std::string>& all, const std::string& one) {
  return std::ranges::find(all, one) != all.end();
}

void put(md::Whole& into, int64_t n, md::Sources& sources, const std::string& path) {
  if (into) return;
  into = n;
  md::set_source(sources, path, md::kCalculated);
}

md::Weapon& weapon_of(md::Stats& s, std::string_view name) {
  for (auto& [key, w] : s.weapons)
    if (key == name) return w;
  return s.weapons.emplace_back(std::string(name), md::Weapon{}).second;
}

// What was counted of `r`, where the game did not tell it. `heard`: every death line of the match
// was; `agrees`: his own lines come to his score.
void add_counted(const GatherMatch& m, const GatherRow& r, bool heard, bool agrees,
                 md::MatchPlayer& out) {
  const Counted& c = r.counted;
  if (m.going_already) return;
  const bool lines = heard && !among(m.unnamed_victims, r.raw_team);
  if (lines)
    put(out.deaths, c.deaths, out.sources, "deaths");
  else if (c.deaths_seen > 0)
    put(out.deaths, c.deaths_seen, out.sources, "deaths");
  if (!agrees) return;
  if (!out.stats) out.stats.emplace();
  md::Stats& s = *out.stats;
  put(s.kills, c.kills, out.sources, "stats.kills");
  if (m.teamplay && !among(m.unnamed_killers, r.raw_team))
    put(s.team_kills, c.team_kills, out.sources, "stats.team_kills");
  put(s.suicides, c.suicides, out.sources, "stats.suicides");
  put(s.world_deaths, c.world_deaths, out.sources, "stats.world_deaths");
  for (const auto& [name, w] : c.weapons) {
    if (w.kills + w.team_kills + w.suicides + (lines ? w.deaths : 0) == 0) continue;
    md::Weapon& at = weapon_of(s, name);
    const std::string path = "stats.weapons." + name + ".";
    if (w.kills > 0) put(at.kills, w.kills, out.sources, path + "kills");
    if (w.team_kills > 0) put(at.team_kills, w.team_kills, out.sources, path + "team_kills");
    if (w.suicides > 0) put(at.suicides, w.suicides, out.sources, path + "suicides");
    if (w.deaths > 0 && lines) put(at.deaths, w.deaths, out.sources, path + "deaths");
  }
}

// One member's word for a whole object whose every member has the same: said once.
void fold_sources(md::Sources& sources, bool told_stats) {
  if (told_stats) return;
  const size_t before = sources.size();
  std::erase_if(sources, [](const auto& s) { return s.first.starts_with("stats."); });
  if (sources.size() != before) md::set_source(sources, "stats", md::kCalculated);
}

std::string mode_guess(const GatherMatch& m, size_t teams) {
  const auto stayed = std::ranges::count_if(m.rows, [](const GatherRow& r) { return !r.left; });
  if (m.rows.size() == 2 || (stayed == 2 && !m.teamplay)) return "duel";
  return m.teamplay && teams > 1 ? "team" : "ffa";
}

// Those who came for a moment and did nothing are not in the match.
bool passed_by(const GatherRow& r) {
  const Counted& c = r.counted;
  return r.left && r.played_s < kMoment && r.score.value_or(0) == 0 && !r.told.score &&
         c.kills + c.deaths + c.deaths_seen == 0;
}

md::Match match_of(DemoWords& words, GatherMatch m, const std::string& start) {
  md::Match out;
  std::erase_if(m.rows, passed_by);
  out.map = m.map;
  if (!m.title.empty()) out.map_title = words.plain(m.title);
  out.level = m.level;
  out.start_ms = ms(m.begin_s);
  out.end_ms = ms(m.end_s);
  if (m.intermission_s >= 0) out.intermission_ms = ms(m.intermission_s);
  if (m.going_already) {
    out.cut_start = true;
  } else {
    if (std::string date = date_moved(start, std::llround(m.begin_s)); !date.empty())
      out.start = std::move(date);
    const double played = m.end_s - m.begin_s - m.paused_s;
    if (m.told_duration_s) {
      out.duration_ms = *m.told_duration_s * 1000;
    } else if (!m.cut_end) {
      out.duration_ms = ms(played);
      md::set_source(out.sources, "duration_ms", md::kCalculated);
    }
  }
  if (m.cut_end) out.cut_end = true;
  if (!m.pauses.empty()) out.pauses = m.pauses;
  if (m.overtimes > 0) out.overtimes = m.overtimes;
  if (m.limit_s || m.limit_score) {
    md::Limits& l = out.limits.emplace();
    if (m.limit_s) l.time_ms = *m.limit_s * 1000;
    l.score = m.limit_score;
  }

  // The rows, and the sides.
  const bool all_agree = std::ranges::all_of(m.rows, lines_agree);
  std::vector<md::MatchPlayer> rows;
  std::set<std::string> sides;
  for (const GatherRow& r : m.rows)
    if (!r.raw_team.empty()) sides.insert(r.raw_team);
  const std::string mode{m.mode.empty() ? mode_guess(m, sides.size()) : m.mode};
  out.mode = mode;
  if (m.mode.empty()) md::set_source(out.sources, "mode", md::kInferred);
  if (!m.mode_name.empty() && m.mode_name != mode) out.mode_name = m.mode_name;
  const bool teams = sides.size() > 1 && mode != "duel" && mode != "ffa" &&
                     (m.teamplay || !m.teams.empty() || !m.mode.empty());
  for (const GatherRow& r : m.rows) {
    md::MatchPlayer row = r.told;
    row.player = static_cast<int64_t>(r.person) + 1;
    if (teams && !r.raw_team.empty()) row.team = person_name(words, r.raw_team);
    if (!row.score) row.score = r.score;
    if (!row.ping_ms) row.ping_ms = r.ping;
    if (r.played_s > 0) row.played_ms = ms(r.played_s);
    if (r.left) row.left = true;
    const bool told_stats = row.stats.has_value();
    add_counted(m, r, all_agree, lines_agree(r), row);
    fold_sources(row.sources, told_stats);
    rows.push_back(std::move(row));
  }
  std::ranges::stable_sort(rows, std::ranges::greater{},
                           [](const md::MatchPlayer& r) { return r.score.value_or(INT64_MIN); });
  if (teams) {
    std::vector<md::Team>& all = out.teams.emplace();
    for (const std::string& raw : sides) {
      md::Team t;
      t.name = person_name(words, raw);
      t.raw_name = raw_if_other(raw, t.name);
      const auto told = std::ranges::find(m.teams, raw, &GatherTeam::raw_name);
      if (told != m.teams.end() && told->told_score) {
        t.score = told->told_score;
      } else if (m.teams_sum) {
        int64_t sum = 0;
        for (const md::MatchPlayer& r : rows)
          if (r.team == t.name) sum += r.score.value_or(0);
        t.score = sum;
        md::set_source(t.sources, "score", md::kCalculated);
      }
      all.push_back(std::move(t));
    }
    std::ranges::stable_sort(all, std::ranges::greater{},
                             [](const md::Team& t) { return t.score.value_or(0); });
  }

  // How it ended, and for whom.
  if (!m.end.empty()) {
    out.end = m.end;
  } else if (!m.cut_end) {
    const double played = m.end_s - m.begin_s - m.paused_s;
    const auto best = [&](const auto& list) {
      return !list.empty() && list.front().score.value_or(0) >= m.limit_score.value_or(INT64_MAX);
    };
    const bool on_time =
        m.limit_s && !m.going_already && played >= static_cast<double>(*m.limit_s) * kOnTime;
    if (on_time || m.told_duration_s || best(rows) || (out.teams && best(*out.teams)) ||
        (m.going_already && m.told_end)) {
      out.end = "limit";
      if (!on_time) md::set_source(out.sources, "end", md::kInferred);
    }
  }
  if (!m.cut_end && m.told_end && out.end.value_or("") != "aborted") {
    const auto decide = [&](const auto& list, auto&& name) {
      if (list.size() < 2 || !list[0].score || !list[1].score) return;
      md::Winner& w = out.winner.emplace();
      if (*list[0].score > *list[1].score) name(w, list[0]);
    };
    if (out.teams)
      decide(*out.teams, [](md::Winner& w, const md::Team& t) { w.team = t.name; });
    else
      decide(rows, [](md::Winner& w, const md::MatchPlayer& r) { w.player = r.player; });
  }
  out.players = std::move(rows);
  return out;
}

}  // namespace

int64_t date_here(std::string_view date) {
  int64_t at = md::date_seconds(date).value_or(0);
  if (at == 0) return 0;
  if (date.size() <= 10) at += int64_t{12} * 3600;
  const bool zoned = date.size() > 19 && date.find_first_of("Zz+-", 19) != std::string_view::npos;
  return zoned ? at : at - ge::replay::local_utc_offset(at);
}

std::string date_moved(std::string_view date, int64_t by_s) {
  if (date.size() < 19) return std::string(date);  // a day's no clock to move
  const std::string_view zone = date.substr(19);
  const auto wall = md::date_seconds(date.substr(0, 19));
  if (!wall) return {};
  std::string moved = md::date_text(*wall + by_s);
  moved.pop_back();
  return moved + std::string(zone);
}

void DemoGather::write(const Demo& d, md::Demo& out) {
  out.duration_ms = ms(line_.t);
  if (!start_.empty()) {
    out.start = start_;
    if (start_source_ != md::kRecorded) md::set_source(out.sources, "start", start_source_);
  }
  if (!maps_.empty()) out.maps = maps_;
  std::vector<md::Player>& all = out.players.emplace();
  for (size_t i = 0; i < people.size(); i++) {
    const GatherPerson& p = people[i];
    md::Player& one = all.emplace_back();
    one.id = static_cast<int64_t>(i) + 1;
    one.name = person_name(words_, p.raw_name);
    one.raw_name = raw_if_other(p.raw_name, one.name);
    std::vector<std::string> names;
    for (const std::string& raw : p.other_names)
      if (std::string n = person_name(words_, raw); n != one.name && !among(names, n))
        names.push_back(std::move(n));
    if (!names.empty()) one.names = std::move(names);
    one.bot = p.bot;
    if (!p.account.empty()) one.account = p.account;
    if (p.coloured) one.colors = {{p.top, p.bottom}};
    if (!p.present.empty()) one.present = p.present;
    if (one.present)
      for (md::Stretch& s : *one.present) {
        s.to_ms = std::min(s.to_ms, *out.duration_ms);
        if (s.team) s.team = person_name(words_, *s.team);
      }
  }
  // A server that says when its matches begin and end had none where it said neither.
  const bool says = std::ranges::any_of(matches_, &GatherMatch::told_begin);
  std::vector<md::Match>& played = out.matches.emplace();
  for (const GatherMatch& m : matches_)
    if (!says || m.told_begin || m.told_end || m.going_already)
      played.push_back(
          match_of(words_, m, start_source_ == md::kRecorded ? start_ : std::string()));
  words_.finish(*this, d, out);
}

}  // namespace shooters_edge::client
