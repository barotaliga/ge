// The hub's Player, Match and Leaders pages and their JSON (stats_page.hpp); the pieces they
// share are stats_page_parts.cpp's.
//
// ge:summary The hub's Player, Match and Leaders pages defined: filters, tables, the JSON
// ge:keywords hub player-page match-page leaders weapon-accuracy stats_answer
// ge:skill net
// ge:test tests/hub_stats_page_test.cpp
#include "hub/stats_page.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "account/store.hpp"
#include "core/json_write.hpp"
#include "hub/archive.hpp"
#include "hub/demo_pictures.hpp"
#include "hub/ladder_page.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/rivals_page.hpp"
#include "hub/stats_page_internal.hpp"

namespace ge::hub {

namespace ga = ge::account;
namespace gn = ge::net;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;

using namespace stats_detail;

namespace {

constexpr int64_t kDay_s = 86400;

// ---- the Player page ----

struct PlayerView {
  const ga::Account* account = nullptr;
  ga::TotalsFilter filter;
  ga::Totals sum;
  std::map<std::pair<std::string, std::string>, ga::Totals> by_mode;  // game, mode
  std::set<std::string> games, maps, modes;  // everything the account played, for the form
  std::vector<const ga::KeptMatch*> recent;  // newest first
  // The rivals, most damage traded first: the name shown (an account's link), given and taken.
  struct Rival {
    std::string name, html;  // as played (an account's name), and as the page shows it
    int64_t given = 0, taken = 0;
  };
  std::vector<Rival> rivals;
  int most_damaged = -1, most_damaged_by = -1;  // places in `rivals`
};

constexpr size_t kRivalsShown = 8;

// A rival's name, and as the page shows it: an account still held links to its page.
std::pair<std::string, std::string> rival_name(const ga::Service& svc, const ga::RivalKey& k) {
  if (k.account == 0) return {k.name, html_escape(k.name)};
  const ga::Account* a = ga::find(svc.store, k.account);
  if (!a || a->removed_s != 0) return {"", "<i>a removed account</i>"};
  return {a->name,
          "<a href=\"/player/" + url_text(a->name) + "\">" + html_escape(a->name) + "</a>"};
}

// The rivals of `t` for the page: the most damage traded first, the most damaged and the one who
// damaged the account most kept even when past the rows shown.
void rivals_of(const ga::Service& svc, const ga::Totals& t, PlayerView& v) {
  std::vector<std::pair<ga::RivalKey, ga::RivalTotals>> all(t.rivals.begin(), t.rivals.end());
  std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) {
    return a.second.given + a.second.taken > b.second.given + b.second.taken;
  });
  ga::RivalKey most{}, most_by{};
  int64_t n = 0;
  const bool has_most = ga::totals_most_damaged(t, most, n);
  const bool has_most_by = ga::totals_most_damaged_by(t, most_by, n);
  for (size_t i = 0; i < all.size(); i++) {
    const bool is_most = has_most && all[i].first == most;
    const bool is_most_by = has_most_by && all[i].first == most_by;
    if (i >= kRivalsShown && !is_most && !is_most_by) continue;
    if (is_most) v.most_damaged = static_cast<int>(v.rivals.size());
    if (is_most_by) v.most_damaged_by = static_cast<int>(v.rivals.size());
    auto [name, html] = rival_name(svc, all[i].first);
    v.rivals.push_back(
        {std::move(name), std::move(html), all[i].second.given, all[i].second.taken});
  }
}

PlayerView player_view(const ga::Service& svc, const ga::Account& a, std::string_view target) {
  PlayerView v;
  v.account = &a;
  v.filter = filter_of(target);
  v.sum = ga::totals_sum(svc.matches, a.id, v.filter);
  for (auto it = svc.matches.totals.lower_bound({a.id, "", "", "", 0});
       it != svc.matches.totals.end() && std::get<0>(it->first) == a.id; ++it) {
    const auto& [id, game, mode, map, band] = it->first;
    v.games.insert(game);
    v.maps.insert(map);
    v.modes.insert(mode);
    if (ga::totals_keeps(v.filter, it->first)) ga::totals_add(v.by_mode[{game, mode}], it->second);
  }
  for (auto it = svc.matches.kept.rbegin();
       it != svc.matches.kept.rend() && v.recent.size() < static_cast<size_t>(kRecentShown); ++it) {
    const gn::ReportPlayer* p = seat_of(it->report, a.id);
    if (p && report_keeps(v.filter, it->report, p)) v.recent.push_back(&*it);
  }
  rivals_of(svc, v.sum, v);
  return v;
}

// Who the account damaged most and who damaged it most, then the rivals by damage traded.
std::string rivals_table(const PlayerView& v) {
  if (v.rivals.empty()) return "";
  std::string h = "<h3>Rivals</h3><div class=\"tiles\">";
  if (v.most_damaged >= 0) {
    const PlayerView::Rival& r = v.rivals[static_cast<size_t>(v.most_damaged)];
    h += tile(r.html + " <small>" + std::to_string(r.given) + "</small>", "damaged most");
  }
  if (v.most_damaged_by >= 0) {
    const PlayerView::Rival& r = v.rivals[static_cast<size_t>(v.most_damaged_by)];
    h += tile(r.html + " <small>" + std::to_string(r.taken) + "</small>", "damaged them most");
  }
  h += "</div><table class=\"num\"><tr><th>rival</th><th>damage given</th><th>damage taken</th>"
       "</tr>";
  for (const PlayerView::Rival& r : v.rivals)
    h += "<tr><td>" + r.html + "</td><td>" + std::to_string(r.given) + "</td><td>" +
         std::to_string(r.taken) + "</td></tr>";
  return h + "</table><p class=\"sum\">Damage traded with each enemy over the matches counted " +
         "under this filter: a logged-in rival by account, a guest or a bot by name.</p>";
}

std::string player_html(const HubSpec& spec, const PlayerView& v) {
  const ga::Account& a = *v.account;
  std::string m = "<h2>" + html_escape(a.name) + "</h2><p class=\"sum\">Playing since " +
                  utc_text(a.created_s).substr(0, 10) + ". Counted from the servers this hub's " +
                  "owner trusts.</p>";
  m += filter_form(("/player/" + url_text(a.name)).c_str(), v.filter, v.games, v.maps, v.modes, "");
  if (v.sum.matches == 0) {
    m += "<p class=\"none\">No matches counted under this filter yet.</p>";
  } else {
    m += tiles(v.sum);
    m += "<h3>By mode</h3><table class=\"num\"><tr>" +
         std::string(v.games.size() > 1 ? "<th>game</th>" : "") +
         "<th>mode</th><th>matches</th><th>wins</th><th>frags</th><th>deaths</th>"
         "<th>efficiency</th></tr>";
    for (const auto& [key, t] : v.by_mode)
      m += "<tr>" + (v.games.size() > 1 ? "<td>" + html_escape(key.first) + "</td>" : "") + "<td>" +
           html_escape(key.second) + "</td><td>" + std::to_string(t.matches) + "</td><td>" +
           std::to_string(t.wins) + "</td><td>" + std::to_string(t.frags) + "</td><td>" +
           std::to_string(t.deaths) + "</td><td>" + efficiency(t.frags, t.deaths) + "</td></tr>";
    m += "</table>";
    m += weapons_table(weapons_of(v.sum.columns));
    m += rivals_table(v);
    m += others_table(spec, v.sum.columns);
  }
  m += "<h3>Recent matches</h3>";
  if (v.recent.empty()) {
    m += "<p class=\"none\">None this hub still holds.</p>";
  } else {
    m += "<div class=\"wide\"><table class=\"num\"><tr><th>when (UTC)</th><th>mode</th><th>map</th>"
         "<th>server</th>" +
         (score_column(spec) ? "<th>" + html_escape(spec.score) + "</th>" : std::string()) +
         "<th>frags / deaths</th><th>ping</th></tr>";
    for (const ga::KeptMatch* k : v.recent)
      m += match_row(spec, k->report, seat_of(k->report, a.id));
    m += "</table></div>";
  }
  return page(spec, a.name, "", m);
}

std::string totals_json(const ga::Totals& t) {
  std::vector<std::pair<std::string, std::string>> cols;
  cols.reserve(t.columns.size());
  for (const auto& [name, v] : t.columns) cols.emplace_back(name, json_num(v));
  return json_obj({{"matches", json_num(t.matches)},
                   {"wins", json_num(t.wins)},
                   {"score", json_num(t.score)},
                   {"frags", json_num(t.frags)},
                   {"deaths", json_num(t.deaths)},
                   {"suicides", json_num(t.suicides)},
                   {"team_kills", json_num(t.team_kills)},
                   {"seconds", json_num(t.seconds)},
                   {"columns", json_obj(cols)}});
}

std::string match_summary_json(const gn::MatchReport& r, bool counted) {
  return json_obj({{"id", json_str(id_hex(r.id))},
                   {"game", json_str(r.game)},
                   {"mode", json_str(r.mode)},
                   {"map", json_str(r.map)},
                   {"server", json_str(r.server)},
                   {"start", json_num(r.start_s)},
                   {"duration_ms", json_num(r.duration_ms)},
                   {"ended", json_str(gn::match_end_name(r.ended))},
                   {"counted", json_bool(counted)},
                   {"players", json_num(static_cast<long long>(r.players.size()))}});
}

std::string player_json(const PlayerView& v) {
  std::vector<std::string> modes, recent;
  for (const auto& [key, t] : v.by_mode)
    modes.push_back(json_obj({{"game", json_str(key.first)},
                              {"mode", json_str(key.second)},
                              {"totals", totals_json(t)}}));
  for (const ga::KeptMatch* k : v.recent)
    recent.push_back(match_summary_json(k->report, k->counted));
  std::vector<std::string> rivals;  // the rows the page shows
  for (size_t i = 0; i < v.rivals.size(); i++) {
    const PlayerView::Rival& r = v.rivals[i];
    rivals.push_back(
        json_obj({{"name", json_str(r.name)},
                  {"given", json_num(r.given)},
                  {"taken", json_num(r.taken)},
                  {"most_damaged", json_bool(static_cast<int>(i) == v.most_damaged)},
                  {"most_damaged_by", json_bool(static_cast<int>(i) == v.most_damaged_by)}}));
  }
  return json_obj({{"name", json_str(v.account->name)},
                   {"created", json_num(v.account->created_s)},
                   {"totals", totals_json(v.sum)},
                   {"rivals", json_arr(rivals)},
                   {"by_mode", json_arr(modes)},
                   {"recent", json_arr(recent)}});
}

// ---- the Match page ----

std::string match_html(const HubSpec& spec, const ga::Service& svc, const gn::MatchReport& r,
                       bool counted, const Archive* archive) {
  std::string m = "<h2>" + html_escape(r.mode) + " on " + html_escape(r.map) + "</h2>";
  m += "<p class=\"sum\">" + html_escape(r.server) + " · " + utc_text(r.start_s) + " UTC · " +
       clock_text(r.duration_ms / 1000) + " · " +
       (r.ended == gn::MatchEnd::limit     ? "played to the limit"
        : r.ended == gn::MatchEnd::forfeit ? "ended by a forfeit"
                                           : "broken off") +
       "</p>";
  if (!counted)
    m += "<p class=\"warn\">From a server this hub's owner has not listed: shown here, counted in "
         "no player's stats.</p>";
  if (!r.demo_sha256.empty())
    m += "<p><a class=\"btn\" href=\"/demo/" + html_escape(r.demo_sha256) + "\">The demo</a></p>";
  if (const DemoRow* demo =
          archive && !r.demo_sha256.empty() ? archive_find(*archive, r.demo_sha256) : nullptr)
    m += pictures_html(*demo);
  if (!r.teams.empty()) {
    m += "<div class=\"tiles\">";
    for (const gn::ReportTeam& t : r.teams)
      m += tile(std::to_string(t.score), html_escape(t.name).c_str());
    m += "</div>";
  }
  std::vector<const gn::ReportPlayer*> seats;
  seats.reserve(r.players.size());
  for (const gn::ReportPlayer& p : r.players) seats.push_back(&p);
  const auto team_score = [&](const std::string& team) {
    for (const gn::ReportTeam& t : r.teams)
      if (t.name == team) return t.score;
    return int64_t{0};
  };
  std::stable_sort(seats.begin(), seats.end(), [&](const auto* a, const auto* b) {
    if (a->team != b->team) {
      const int64_t ta = team_score(a->team), tb = team_score(b->team);
      return ta != tb ? ta > tb : a->team < b->team;
    }
    return a->score > b->score;
  });
  m += "<h3>Scoreboard</h3><table class=\"num\"><tr><th>player</th>" +
       std::string(r.teams.empty() ? "" : "<th>team</th>") +
       (score_column(spec) ? "<th>" + html_escape(spec.score) + "</th>" : std::string()) +
       "<th>frags</th><th>deaths</th><th>efficiency</th><th>ping</th><th>time</th></tr>";
  for (const gn::ReportPlayer* p : seats)
    m += "<tr><td>" + player_link(svc, *p) + "</td>" +
         (r.teams.empty() ? "" : "<td>" + html_escape(p->team) + "</td>") +
         (score_column(spec) ? "<td>" + std::to_string(p->score) + "</td>" : std::string()) +
         "<td>" + std::to_string(p->frags) + "</td><td>" + std::to_string(p->deaths) + "</td><td>" +
         efficiency(p->frags, p->deaths) + "</td><td>" + std::to_string(p->ping_avg) + "</td><td>" +
         clock_text(p->seconds) + "</td></tr>";
  m += "</table>";
  // A player the server's anti-cheat put out (net/guard.hpp), named under the scoreboard.
  for (const gn::ReportPlayer* p : seats)
    if (!p->flagged.empty())
      m += "<p class=\"sum\">" + player_link(svc, *p) +
           " was put out by the server's cheat checks (" + html_escape(p->flagged) + ").</p>";
  // The weapons any player attacked with, by everyone's kills; a cell is a player's accuracy.
  std::map<std::string, int64_t> all;
  for (const gn::ReportPlayer* p : seats)
    for (const auto& [name, v] : columns_of(r, *p)) all[name] += v;
  std::vector<Weapon> ws = weapons_of(all);
  ws.erase(std::remove_if(ws.begin(), ws.end(), [](const Weapon& w) { return w.attacks == 0; }),
           ws.end());
  if (!ws.empty()) {
    m += "<h3>Accuracy</h3><div class=\"wide\"><table class=\"num\"><tr><th>player</th>";
    for (const Weapon& w : ws) m += "<th>" + html_escape(w.name) + "</th>";
    m += "</tr>";
    for (const gn::ReportPlayer* p : seats) {
      const std::map<std::string, int64_t> c = columns_of(r, *p);
      m += "<tr><td>" + player_link(svc, *p) + "</td>";
      for (const Weapon& w : ws) {
        const int64_t a = get(c, w.name + "_attacks"), h = get(c, w.name + "_hits");
        const int64_t k = get(c, w.name + "_kills");
        m +=
            "<td>" +
            (a ? pct(h, a) + (k ? " <small>" + std::to_string(k) + " kills</small>" : std::string())
               : std::string("-")) +
            "</td>";
      }
      m += "</tr>";
    }
    m += "</table></div><p class=\"sum\">Each cell: the hits over the attacks, and the kills.</p>";
  }
  // Who each player damaged most and who damaged them most (the report's rivals).
  bool any_rival = false;
  for (const gn::ReportPlayer* p : seats) any_rival = any_rival || !p->rivals.empty();
  if (any_rival) {
    const auto named = [&](int at, int64_t gn::ReportRival::*by, const gn::ReportPlayer& p) {
      if (at < 0) return std::string("-");
      int64_t n = 0;
      for (const gn::ReportRival& v : p.rivals)
        if (v.player == at) n = v.*by;
      return player_link(svc, r.players[static_cast<size_t>(at)]) + " <small>" + std::to_string(n) +
             "</small>";
    };
    m += "<h3>Rivals</h3><table class=\"num\"><tr><th>player</th><th>damaged most</th>"
         "<th>damaged by most</th></tr>";
    for (const gn::ReportPlayer* p : seats)
      m += "<tr><td>" + player_link(svc, *p) + "</td><td>" +
           named(gn::report_most_damaged(*p), &gn::ReportRival::given, *p) + "</td><td>" +
           named(gn::report_most_damaged_by(*p), &gn::ReportRival::taken, *p) + "</td></tr>";
    m += "</table>";
  }
  std::vector<std::string> others;
  for (const auto& [name, v] : all)
    if (!weapon_column(all, name)) others.push_back(name);
  if (!others.empty()) {
    m += "<h3>More</h3><div class=\"wide\"><table class=\"num\"><tr><th>player</th>";
    for (const std::string& o : others) m += "<th>" + html_escape(column_label(spec, o)) + "</th>";
    m += "</tr>";
    for (const gn::ReportPlayer* p : seats) {
      const std::map<std::string, int64_t> c = columns_of(r, *p);
      m += "<tr><td>" + player_link(svc, *p) + "</td>";
      for (const std::string& o : others) m += "<td>" + column_value(spec, o, get(c, o)) + "</td>";
      m += "</tr>";
    }
    m += "</table></div>" + column_notes(spec, others);
  }
  return page(spec, r.mode + " on " + r.map, "", m);
}

std::string match_json(const gn::MatchReport& r, bool counted) {
  std::vector<std::string> teams, players;
  for (const gn::ReportTeam& t : r.teams)
    teams.push_back(json_obj({{"name", json_str(t.name)}, {"score", json_num(t.score)}}));
  for (const gn::ReportPlayer& p : r.players) {
    std::vector<std::pair<std::string, std::string>> cols;
    for (const auto& [name, v] : columns_of(r, p)) cols.emplace_back(name, json_num(v));
    players.push_back(json_obj({{"name", json_str(p.name)},
                                {"team", json_str(p.team)},
                                {"account", json_bool(p.account != 0)},
                                {"bot", json_bool(p.bot)},
                                {"score", json_num(p.score)},
                                {"frags", json_num(p.frags)},
                                {"deaths", json_num(p.deaths)},
                                {"suicides", json_num(p.suicides)},
                                {"team_kills", json_num(p.team_kills)},
                                {"seconds", json_num(p.seconds)},
                                {"ping_min", json_num(p.ping_min)},
                                {"ping_avg", json_num(p.ping_avg)},
                                {"ping_max", json_num(p.ping_max)},
                                {"columns", json_obj(cols)},
                                {"most_damaged", json_num(gn::report_most_damaged(p))},
                                {"most_damaged_by", json_num(gn::report_most_damaged_by(p))}}));
  }
  return json_obj({{"match", match_summary_json(r, counted)},
                   {"demo_sha256", json_str(r.demo_sha256)},
                   {"teams", json_arr(teams)},
                   {"players", json_arr(players)}});
}

// ---- the Leaders page ----

struct Leader {
  const ga::Account* account = nullptr;
  double value = 0;
  bool ratio = false;
  int64_t matches = 0;
};

// The stat's value for `t`, false when `t` does not take part (a ratio over too few matches).
bool stat_value(const std::string& stat, const ga::Totals& t, double& v, bool& ratio) {
  const auto d = [](int64_t n) { return static_cast<double>(n); };
  ratio =
      stat == "efficiency" || stat == "kd" || stat == "frags_per_match" || ends_with(stat, "_acc");
  if (ratio && t.matches < kLeadersMinMatches) return false;
  if (stat == "frags")
    v = d(t.frags);
  else if (stat == "wins")
    v = d(t.wins);
  else if (stat == "matches")
    v = d(t.matches);
  else if (stat == "score")
    v = d(t.score);
  else if (stat == "efficiency") {
    if (t.frags + t.deaths == 0) return false;
    v = 100.0 * d(t.frags) / d(t.frags + t.deaths);
  } else if (stat == "kd")
    v = d(t.frags) / d(std::max<int64_t>(1, t.deaths));
  else if (stat == "frags_per_match")
    v = d(t.frags) / d(t.matches);
  else if (ends_with(stat, "_acc")) {
    const std::string w = stat.substr(0, stat.size() - 4);
    const int64_t a = get(t.columns, w + "_attacks");
    if (a == 0) return false;
    v = 100.0 * d(get(t.columns, w + "_hits")) / d(a);
  } else {
    const auto it = t.columns.find(stat);
    if (it == t.columns.end()) return false;
    v = d(it->second);
  }
  return true;
}

std::string value_text(const Leader& l, const std::string& stat) {
  if (!l.ratio) return std::to_string(static_cast<long long>(l.value));
  return stat == "kd" ? fixed1(l.value) : fixed1(l.value) + (stat == "frags_per_match" ? "" : "%");
}

struct LeadersView {
  std::string stat;
  long long days = 0;
  ga::TotalsFilter filter;
  std::vector<Leader> rows;
  std::vector<std::string> stats;  // the stats the form offers
  std::set<std::string> games, maps, modes;
};

LeadersView leaders_view(const ga::Service& svc, std::string_view target, int64_t unix_s) {
  LeadersView v;
  v.filter = filter_of(target);
  v.stat = param(target, "stat");
  if (v.stat.empty()) v.stat = "frags";
  v.days = std::min<long long>(number(param(target, "days"), 0), 3650);
  const std::map<uint64_t, ga::Totals> all =
      ga::totals_by_account(svc.matches, v.filter, v.days > 0 ? unix_s - v.days * kDay_s : 0);
  std::set<std::string> columns, weapons;
  for (const auto& [key, t] : svc.matches.totals) {
    v.games.insert(std::get<1>(key));
    v.modes.insert(std::get<2>(key));
    v.maps.insert(std::get<3>(key));
    for (const auto& [name, n] : t.columns) {
      if (weapon_column(t.columns, name)) {
        if (ends_with(name, "_attacks")) weapons.insert(name.substr(0, name.size() - 8));
      } else {
        columns.insert(name);
      }
    }
  }
  v.stats = {"frags", "wins", "matches", "score", "efficiency", "kd", "frags_per_match"};
  for (const std::string& w : weapons) v.stats.push_back(w + "_acc");
  for (const std::string& w : weapons) v.stats.push_back(w + "_kills");
  for (const std::string& c : columns) v.stats.push_back(c);
  for (const auto& [id, t] : all) {
    const ga::Account* a = ga::find(svc.store, id);
    Leader l;
    if (!a || a->removed_s != 0 || !stat_value(v.stat, t, l.value, l.ratio)) continue;
    l.account = a;
    l.matches = t.matches;
    v.rows.push_back(l);
  }
  std::stable_sort(v.rows.begin(), v.rows.end(), [](const Leader& a, const Leader& b) {
    return a.value != b.value ? a.value > b.value : a.matches > b.matches;
  });
  if (v.rows.size() > static_cast<size_t>(kLeadersShown)) v.rows.resize(kLeadersShown);
  return v;
}

std::string stat_label(const std::string& s) {
  if (s == "kd") return "frags a death";
  if (s == "frags_per_match") return "frags a match";
  if (ends_with(s, "_acc")) return s.substr(0, s.size() - 4) + " accuracy";
  return label(s);
}

std::string leaders_html(const HubSpec& spec, const LeadersView& v) {
  std::string extra = "<select name=\"stat\">";
  for (const std::string& s : v.stats)
    extra += "<option value=\"" + html_escape(s) + "\"" + (s == v.stat ? " selected" : "") + ">" +
             html_escape(stat_label(s)) + "</option>";
  extra += "</select><select name=\"days\">";
  for (long long d : {0LL, 1LL, 7LL, 30LL})
    extra += "<option value=\"" + std::string(d ? std::to_string(d) : "") + "\"" +
             (d == v.days ? " selected" : "") + ">" +
             (d == 0 ? std::string("all time") : "the last " + std::to_string(d) + " d") +
             "</option>";
  extra += "</select>";
  std::string m = "<h2>Leaders: " + html_escape(stat_label(v.stat)) + "</h2>";
  m += filter_form("/leaders", v.filter, v.games, v.maps, v.modes, extra);
  if (v.rows.empty()) {
    m += "<p class=\"none\">Nobody yet under this filter.</p>";
  } else {
    m += "<table class=\"num rank\"><tr><th>#</th><th>player</th><th>" +
         html_escape(stat_label(v.stat)) + "</th><th>matches</th></tr>";
    const std::string q = filter_query(v.filter);
    for (size_t i = 0; i < v.rows.size(); i++)
      m += "<tr><td>" + std::to_string(i + 1) + "</td><td><a href=\"/player/" +
           url_text(v.rows[i].account->name) + (q.empty() ? "" : "?" + q.substr(1)) + "\">" +
           html_escape(v.rows[i].account->name) + "</a></td><td>" + value_text(v.rows[i], v.stat) +
           "</td><td>" + std::to_string(v.rows[i].matches) + "</td></tr>";
    m += "</table>";
  }
  if (v.stat == "efficiency" || v.stat == "kd" || v.stat == "frags_per_match" ||
      ends_with(v.stat, "_acc"))
    m += "<p class=\"sum\">Counting players with at least " + std::to_string(kLeadersMinMatches) +
         " matches under the filter.</p>";
  if (v.days > 0)
    m += "<p class=\"sum\">Over the last " + std::to_string(v.days) +
         " days of the matches this hub still holds.</p>";
  return page(spec, "Leaders", "Leaders", m);
}

std::string leaders_json(const LeadersView& v) {
  std::vector<std::string> rows;
  for (size_t i = 0; i < v.rows.size(); i++)
    rows.push_back(
        json_obj({{"rank", json_num(static_cast<long long>(i) + 1)},
                  {"name", json_str(v.rows[i].account->name)},
                  {"value", v.rows[i].ratio ? fixed1(v.rows[i].value)
                                            : json_num(static_cast<long long>(v.rows[i].value))},
                  {"matches", json_num(v.rows[i].matches)}}));
  return json_obj({{"stat", json_str(v.stat)},
                   {"days", json_num(v.days)},
                   {"min_matches", json_num(kLeadersMinMatches)},
                   {"leaders", json_arr(rows)}});
}

// ---- /v1/matches ----

std::string matches_json(const ga::Service& svc, std::string_view target) {
  const ga::TotalsFilter f = filter_of(target);
  const std::string who = param(target, "player");
  const ga::Account* a = who.empty() ? nullptr : account_named(svc, who);
  const long long page_no = std::max<long long>(1, number(param(target, "page"), 1));
  std::vector<std::string> rows;
  long long seen = 0;
  for (auto it = svc.matches.kept.rbegin(); it != svc.matches.kept.rend(); ++it) {
    const gn::ReportPlayer* p = a ? seat_of(it->report, a->id) : nullptr;
    if ((!who.empty() && !p) || !report_keeps(f, it->report, p)) continue;
    if (seen++ / kRecentShown + 1 == page_no)
      rows.push_back(match_summary_json(it->report, it->counted));
  }
  return json_obj({{"page", json_num(page_no)},
                   {"pages", json_num((seen + kRecentShown - 1) / kRecentShown)},
                   {"matches", json_arr(rows)}});
}

// ---- answers ----

Answer json_answer(int code, std::string body) {
  Answer a;
  a.code = code;
  a.body = std::move(body);
  a.max_age_s = code == 200 ? 10 : 0;
  return a;
}

Answer json_missing(const std::string& what) {
  return json_answer(404, json_obj({{"error", json_str(what)}}));
}

Answer html_missing(const HubSpec& spec, const std::string& what) {
  return html(404,
              page(spec, "Not here", "",
                   "<h2>Not here</h2><p class=\"none\">" + html_escape(what) + "</p>"),
              0);
}

}  // namespace

std::string url_text(std::string_view s) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
        c == '.' || c == '_' || c == '~') {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += kHex[c >> 4];
      out += kHex[c & 15];
    }
  }
  return out;
}

ga::TotalsFilter stats_filter(std::string_view target) { return filter_of(target); }

std::string stats_filter_form(const char* action, const ga::TotalsFilter& f, const ga::Matches& m,
                              const std::string& extra) {
  std::set<std::string> games, maps, modes;
  for (const auto& [key, t] : m.totals) {
    games.insert(std::get<1>(key));
    modes.insert(std::get<2>(key));
    maps.insert(std::get<3>(key));
  }
  for (const auto& [key, n] : m.pairs) {  // a match of guests and bots alone is in no totals
    games.insert(std::get<0>(key));
    modes.insert(std::get<1>(key));
    maps.insert(std::get<2>(key));
  }
  return filter_form(action, f, games, maps, modes, extra);
}

std::string stats_page_html(const HubSpec& spec, const std::string& title, const char* on,
                            const std::string& main) {
  return page(spec, title, on, main);
}

bool stats_path(std::string_view path) {
  const auto under = [&](std::string_view p) {
    return path == p ||
           (path.size() > p.size() && path.substr(0, p.size()) == p && path[p.size()] == '/');
  };
  return under("/player") || under("/match") || path == "/leaders" || under("/v1/players") ||
         under("/v1/matches") || path == "/v1/leaders" || path == "/ladder" ||
         path == "/v1/ladder" || path == "/rivals" || path == "/v1/rivals";
}

bool stats_answer(const HubSpec& spec, const account::Service* svc, std::string_view target,
                  int64_t unix_s, Answer& out, const Archive* archive) {
  const std::string path = target_path(target);
  if (!stats_path(path)) return false;
  const bool api = path.rfind("/v1/", 0) == 0;
  if (!svc) {
    const std::string why = "This hub keeps no player stats: its owner runs it without accounts.";
    out = api ? json_missing(why) : html_missing(spec, why);
    return true;
  }
  const auto tail = [&](std::string_view head) {
    return path.size() > head.size() + 1 ? path.substr(head.size() + 1) : std::string();
  };
  if (path.rfind("/player", 0) == 0 || path.rfind("/v1/players", 0) == 0) {
    const std::string name = tail(api ? "/v1/players" : "/player");
    const ga::Account* a = name.empty() ? nullptr : account_named(*svc, name);
    if (!a) {
      const std::string why = "No player called " + name + " has an account on this hub.";
      out = api ? json_missing(why) : html_missing(spec, why);
      return true;
    }
    const PlayerView v = player_view(*svc, *a, target);
    out = api ? json_answer(200, player_json(v)) : html(200, player_html(spec, v), 10);
    return true;
  }
  if (path == "/v1/matches") {
    out = json_answer(200, matches_json(*svc, target));
    return true;
  }
  if (path.rfind("/match", 0) == 0 || path.rfind("/v1/matches/", 0) == 0) {
    const std::string id = tail(api ? "/v1/matches" : "/match");
    bool counted = false;
    const gn::MatchReport* r = match_by_id(*svc, id, &counted);
    if (!r) {
      const std::string why = "This hub holds no match " + id + ": it keeps the last " +
                              std::to_string(ga::kMatchesKept) + ".";
      out = api ? json_missing(why) : html_missing(spec, why);
      return true;
    }
    out = api ? json_answer(200, match_json(*r, counted))
              : html(200, match_html(spec, *svc, *r, counted, archive), 60);
    return true;
  }
  if (path == "/ladder" || path == "/v1/ladder") {
    out = ladder_answer(spec, *svc, target, unix_s, api);
    return true;
  }
  if (path == "/rivals" || path == "/v1/rivals") {
    out = rivals_answer(spec, *svc, target, unix_s, api);
    return true;
  }
  const LeadersView v = leaders_view(*svc, target, unix_s);
  out = api ? json_answer(200, leaders_json(v)) : html(200, leaders_html(spec, v), 30);
  return true;
}

}  // namespace ge::hub
