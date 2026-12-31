// A match's report in the standard's words (report_metadata.hpp).
//
// ge:summary A match report's columns turned into the standard's statistics
// ge:keywords demo-metadata match-report stats weapons items accuracy damage
// ge:skill net shooter replay
// ge:test tests/shooters_edge_match_stats_test.cpp
#include "shooters_edge/server/report_metadata.hpp"

#include <cmath>
#include <vector>

namespace shooters_edge::server {

namespace md = ge::replay::metadata;

namespace {

double percent(int64_t part, int64_t whole) {
  return std::round(static_cast<double>(part) * 1000 / static_cast<double>(whole)) / 10;
}

void add_player(const StatsGame& g, const ReportNames& names, const std::vector<int64_t>& row,
                md::Stats& s) {
  const auto rest = [&](StatRest r) { return row[static_cast<size_t>(stat_rest(g, r))]; };
  s.spawn_kills = rest(kStatSpawnFrags);
  s.spree_max = rest(kStatStreakMax);
  s.quad_spree_max = rest(kStatQuadRunMax);
  (names.raw_damage ? s.damage_raw_given : s.damage_given) = rest(kStatDmgGiven);
  (names.raw_damage ? s.damage_raw_taken : s.damage_taken) = rest(kStatDmgTaken);
  (names.raw_damage ? s.damage_raw_team : s.damage_team) = rest(kStatDmgTeam);
  (names.raw_damage ? s.damage_raw_self : s.damage_self) = rest(kStatDmgSelf);
  if (names.armed) s.damage_given_armed = rest(kStatDmgEwep);
  for (int w = 0; w < g.weapons; w++) {
    const auto part = [&](int k) { return row[static_cast<size_t>(stat_weapon(w, k))]; };
    const int64_t shots = part(kStatAttacks), hits = part(kStatHits), kills = part(kStatKills),
                  deaths = part(kStatDeaths);
    const char* name = names.weapons[static_cast<size_t>(w)];
    if (name == nullptr || shots + hits + kills + deaths == 0) continue;
    md::Weapon& at = s.weapons.emplace_back(name, md::Weapon{}).second;
    at.shots = shots;
    at.hits = hits;
    if (shots > 0) at.accuracy_pct = percent(hits, shots);
    at.kills = kills;
    at.deaths = deaths;
  }
  for (size_t i = 0; i < names.items.size(); i++) {
    const int64_t taken = rest(static_cast<StatRest>(static_cast<size_t>(kStatArmourLight) + i));
    if (names.items[i] == nullptr || taken == 0) continue;
    md::Item& at = s.items.emplace_back(names.items[i], md::Item{}).second;
    at.taken = taken;
    if (static_cast<StatItem>(i) == StatItem::quad) at.held_ms = rest(kStatQuadS) * 1000;
  }
}

}  // namespace

void add_report_stats(const StatsGame& g, const ReportNames& names, const ge::net::MatchReport& r,
                      md::Match& match) {
  const auto n = static_cast<size_t>(stats_columns(g));
  if (r.columns.size() < n || !match.players) return;
  for (size_t k = 0; k < n; k++)
    if (r.columns[k] != stats_column_name(g, static_cast<int>(k))) return;
  std::vector<md::MatchPlayer>& rows = *match.players;
  for (size_t i = 0; i < rows.size() && i < r.players.size(); i++) {
    if (r.players[i].columns.size() < n) continue;
    md::Stats stats = rows[i].stats.value_or(md::Stats{});
    add_player(g, names, r.players[i].columns, stats);
    rows[i].stats = std::move(stats);
  }
}

}  // namespace shooters_edge::server
