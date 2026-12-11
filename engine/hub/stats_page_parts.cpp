// The pieces the hub's stats pages share, defined (stats_page_internal.hpp): the ask read off
// the URL, the numbers as text, the weapons and columns of a match report, and the HTML pieces.
//
// ge:summary The hub stats pages' shared pieces defined: the ask, numbers, columns, HTML parts
// ge:keywords hub stats query decode filter weapons columns html tiles match-row
// ge:skill net
// ge:test tests/hub_stats_page_test.cpp
#include "hub/stats_page_internal.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
#include <utility>

#include "core/json_write.hpp"
#include "hub/ladder_page.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/rivals_page.hpp"

namespace ge::hub::stats_detail {

using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;

// ---- the ask ----

int hex_digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::string decode(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '+') {
      out += ' ';
    } else if (s[i] == '%' && i + 2 < s.size() && hex_digit(s[i + 1]) >= 0 &&
               hex_digit(s[i + 2]) >= 0) {
      out += static_cast<char>(hex_digit(s[i + 1]) * 16 + hex_digit(s[i + 2]));
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}

// Every value of `key` in the query, a comma-separated value split, empty ones left out.
std::vector<std::string> params(std::string_view target, std::string_view key) {
  std::vector<std::string> out;
  const size_t q = target.find('?');
  if (q == std::string_view::npos) return out;
  std::string_view rest = target.substr(q + 1);
  while (!rest.empty()) {
    const size_t amp = rest.find('&');
    const std::string_view pair = rest.substr(0, amp);
    rest = amp == std::string_view::npos ? std::string_view() : rest.substr(amp + 1);
    const size_t eq = pair.find('=');
    if (eq == std::string_view::npos || pair.substr(0, eq) != key) continue;
    const std::string v = decode(pair.substr(eq + 1));
    size_t at = 0;
    while (at <= v.size()) {
      const size_t comma = std::min(v.find(',', at), v.size());
      if (comma > at) out.push_back(v.substr(at, comma - at));
      at = comma + 1;
    }
  }
  return out;
}

std::string param(std::string_view target, std::string_view key) {
  const std::vector<std::string> v = params(target, key);
  return v.empty() ? std::string() : v.front();
}

long long number(const std::string& s, long long fallback) {
  if (s.empty() || s.size() > 9) return fallback;
  long long n = 0;
  for (char c : s) {
    if (c < '0' || c > '9') return fallback;
    n = n * 10 + (c - '0');
  }
  return n;
}

ga::TotalsFilter filter_of(std::string_view target) {
  ga::TotalsFilter f;
  f.game = param(target, "game");
  f.map = param(target, "map");
  f.modes = params(target, "mode");
  f.without = params(target, "without");
  const long long ping = number(param(target, "ping"), 0);
  for (int b : ga::kPingBands)
    if (ping == b) f.ping_under = b;
  return f;
}

// The filter as a query (`&`-led), so a link keeps it.
std::string filter_query(const ga::TotalsFilter& f) {
  std::string q;
  const auto add = [&](const char* k, const std::string& v) {
    if (!v.empty()) q += std::string("&") + k + "=" + url_text(v);
  };
  add("game", f.game);
  add("map", f.map);
  for (const std::string& m : f.modes) add("mode", m);
  for (const std::string& m : f.without) add("without", m);
  if (f.ping_under) add("ping", std::to_string(f.ping_under));
  return q;
}

bool report_keeps(const ga::TotalsFilter& f, const gn::MatchReport& r, const gn::ReportPlayer* p) {
  return ga::totals_keeps(f, {0, r.game, r.mode, r.map, p ? ga::ping_band(p->ping_avg) : 0}) &&
         (p || f.ping_under == 0);
}

// ---- the numbers ----

std::string fixed1(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.1f", v);
  return b;
}

std::string pct(int64_t part, int64_t whole) {
  return whole > 0 ? fixed1(100.0 * static_cast<double>(part) / static_cast<double>(whole)) + "%"
                   : "-";
}

std::string efficiency(int64_t frags, int64_t deaths) { return pct(frags, frags + deaths); }

std::string clock_text(int64_t seconds) {
  char b[32];
  if (seconds >= 3600)
    std::snprintf(b, sizeof b, "%lldh %02lldm", static_cast<long long>(seconds / 3600),
                  static_cast<long long>(seconds / 60 % 60));
  else
    std::snprintf(b, sizeof b, "%lld:%02lld", static_cast<long long>(seconds / 60),
                  static_cast<long long>(seconds % 60));
  return b;
}

std::string id_hex(uint64_t id) {
  char b[24];
  std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(id));
  return b;
}

bool ends_with(const std::string& s, std::string_view tail) {
  return s.size() > tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

const char* const kWeaponParts[] = {"_attacks", "_hits", "_kills", "_deaths"};

int64_t get(const std::map<std::string, int64_t>& c, const std::string& k) {
  const auto it = c.find(k);
  return it == c.end() ? 0 : it->second;
}

// The weapons the columns name (`<w>_attacks` and `<w>_hits`), by kills, then name.
std::vector<Weapon> weapons_of(const std::map<std::string, int64_t>& c) {
  std::vector<Weapon> out;
  for (const auto& [name, v] : c) {
    if (!ends_with(name, "_attacks")) continue;
    Weapon w;
    w.name = name.substr(0, name.size() - 8);
    if (!c.count(w.name + "_hits")) continue;
    w.attacks = v;
    w.hits = get(c, w.name + "_hits");
    w.kills = get(c, w.name + "_kills");
    w.deaths = get(c, w.name + "_deaths");
    out.push_back(w);
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const Weapon& a, const Weapon& b) { return a.kills > b.kills; });
  return out;
}

bool weapon_column(const std::map<std::string, int64_t>& c, const std::string& name) {
  for (const char* part : kWeaponParts)
    if (ends_with(name, part)) {
      const std::string w = name.substr(0, name.size() - std::string_view(part).size());
      return c.count(w + "_attacks") && c.count(w + "_hits");
    }
  return false;
}

std::string label(const std::string& column) {
  const bool most = ends_with(column, "_max"), least = ends_with(column, "_min");
  std::string out = most || least ? column.substr(0, column.size() - 4) : column;
  std::replace(out.begin(), out.end(), '_', ' ');
  return most ? out + " (best)" : least ? out + " (least)" : out;
}

const HubColumn* hint_of(const HubSpec& spec, const std::string& column) {
  for (const HubColumn& h : spec.columns)
    if (h.name == column) return &h;
  return nullptr;
}

// A column's words: the game's hint, else its name made readable.
std::string column_label(const HubSpec& spec, const std::string& column) {
  const HubColumn* h = hint_of(spec, column);
  return h ? h->label : label(column);
}

// A column's value as the game's hint reads it: "-" for a measure not taken (negative).
std::string column_value(const HubSpec& spec, const std::string& column, int64_t v) {
  const HubColumn* h = hint_of(spec, column);
  if (!h) return std::to_string(v);
  if (v < 0) return "-";
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", h->digits,
                static_cast<double>(v) / static_cast<double>(h->scale > 0 ? h->scale : 1));
  return b;
}

// The hints' sentences for the columns shown, one paragraph.
std::string column_notes(const HubSpec& spec, const std::vector<std::string>& shown) {
  std::string out;
  for (const std::string& name : shown) {
    const HubColumn* h = hint_of(spec, name);
    if (h && !h->about.empty()) out += (out.empty() ? "" : " ") + html_escape(h->about);
  }
  return out.empty() ? "" : "<p class=\"sum\">" + out + "</p>";
}

std::map<std::string, int64_t> columns_of(const gn::MatchReport& r, const gn::ReportPlayer& p) {
  std::map<std::string, int64_t> c;
  for (size_t i = 0; i < r.columns.size() && i < p.columns.size(); i++)
    c[r.columns[i]] = p.columns[i];
  return c;
}

const ga::Account* account_named(const ga::Service& svc, const std::string& name) {
  const ga::Account* a = ga::find_by_name(svc.store, name);
  return a && a->removed_s == 0 ? a : nullptr;
}

std::string player_link(const ga::Service& svc, const gn::ReportPlayer& p) {
  const ga::Account* a = p.account ? ga::find(svc.store, p.account) : nullptr;
  if (!a || a->removed_s != 0 || p.bot)
    return html_escape(p.name) + (p.bot ? " <small class=\"bot\">bot</small>" : "");
  return "<a href=\"/player/" + url_text(a->name) + "\">" + html_escape(p.name) + "</a>";
}

const gn::MatchReport* match_by_id(const ga::Service& svc, std::string_view hex, bool* counted) {
  if (hex.size() != 16) return nullptr;
  uint64_t id = 0;
  for (char c : hex) {
    if (hex_digit(c) < 0) return nullptr;
    id = id * 16 + static_cast<uint64_t>(hex_digit(c));
  }
  for (auto it = svc.matches.kept.rbegin(); it != svc.matches.kept.rend(); ++it)
    if (it->report.id == id) {
      if (counted) *counted = it->counted;
      return &it->report;
    }
  return nullptr;
}

const gn::ReportPlayer* seat_of(const gn::MatchReport& r, uint64_t account) {
  for (const gn::ReportPlayer& p : r.players)
    if (p.account == account && !p.bot) return &p;
  return nullptr;
}

// ---- HTML pieces ----

std::string page(const HubSpec& spec, const std::string& title, const char* on,
                 const std::string& main) {
  return head(spec, title, false) + nav(spec, on) + "<main class=\"stats\">" + main + "</main>" +
         foot();
}

std::string options(const std::vector<std::string>& values, const std::string& on,
                    const char* every) {
  std::string h = std::string("<option value=\"\">") + every + "</option>";
  for (const std::string& v : values)
    h += "<option" + std::string(v == on ? " selected" : "") + ">" + html_escape(v) + "</option>";
  return h;
}

// The filter form: game, map, mode, the modes left out, the ping; `extra` more fields first.
std::string filter_form(const char* action, const ga::TotalsFilter& f,
                        const std::set<std::string>& games, const std::set<std::string>& maps,
                        const std::set<std::string>& modes, const std::string& extra) {
  std::string h = std::string("<form class=\"search\" method=\"get\" action=\"") + action + "\">";
  h += extra;
  if (games.size() > 1)
    h += "<select name=\"game\">" + options({games.begin(), games.end()}, f.game, "every game") +
         "</select>";
  h += "<select name=\"map\">" + options({maps.begin(), maps.end()}, f.map, "every map") +
       "</select>";
  h += "<select name=\"mode\">" +
       options({modes.begin(), modes.end()}, f.modes.empty() ? "" : f.modes.front(), "every mode") +
       "</select>";
  h += "<select name=\"ping\"><option value=\"\">any ping</option>";
  for (int b : ga::kPingBands)
    h += "<option value=\"" + std::to_string(b) + "\"" + (f.ping_under == b ? " selected" : "") +
         ">under " + std::to_string(b) + " ms</option>";
  h += "</select>";
  for (const std::string& m : modes) {
    const bool on = std::find(f.without.begin(), f.without.end(), m) != f.without.end();
    h += "<label class=\"without\"><input type=\"checkbox\" name=\"without\" value=\"" +
         html_escape(m) + "\"" + (on ? " checked" : "") + "> no " + html_escape(m) + "</label>";
  }
  return h + "<button>Show</button></form>";
}

std::string tile(const std::string& value, const char* what) {
  return "<div class=\"tile\"><b>" + value + "</b><small>" + what + "</small></div>";
}

std::string tiles(const ga::Totals& t) {
  return "<div class=\"tiles\">" + tile(std::to_string(t.matches), "matches") +
         tile(std::to_string(t.wins), "wins") + tile(std::to_string(t.frags), "frags") +
         tile(std::to_string(t.deaths), "deaths") +
         tile(efficiency(t.frags, t.deaths), "efficiency") +
         tile(t.matches ? fixed1(static_cast<double>(t.frags) / static_cast<double>(t.matches))
                        : "-",
              "frags a match") +
         tile(clock_text(t.seconds), "played") + "</div>";
}

std::string weapons_table(const std::vector<Weapon>& ws) {
  if (ws.empty()) return "";
  std::string h =
      "<h3>Weapons</h3><table class=\"num\"><tr><th>weapon</th><th>accuracy</th>"
      "<th>hits</th><th>attacks</th><th>kills</th><th>deaths by it</th></tr>";
  for (const Weapon& w : ws)
    h += "<tr><td>" + html_escape(w.name) + "</td><td>" + pct(w.hits, w.attacks) + "</td><td>" +
         std::to_string(w.hits) + "</td><td>" + std::to_string(w.attacks) + "</td><td>" +
         std::to_string(w.kills) + "</td><td>" + std::to_string(w.deaths) + "</td></tr>";
  return h + "</table>";
}

std::string others_table(const HubSpec& spec, const std::map<std::string, int64_t>& c) {
  std::string rows;
  std::vector<std::string> shown;
  for (const auto& [name, v] : c)
    if (!weapon_column(c, name)) {
      rows += "<tr><td>" + html_escape(column_label(spec, name)) + "</td><td>" +
              column_value(spec, name, v) + "</td></tr>";
      shown.push_back(name);
    }
  return rows.empty() ? ""
                      : "<h3>More</h3><table class=\"num kv\">" + rows + "</table>" +
                            column_notes(spec, shown);
}

// The score's own column, unless the game's score is its frags (then the frags column says it).
bool score_column(const HubSpec& spec) { return spec.score != "frags"; }

std::string match_row(const HubSpec& spec, const gn::MatchReport& r, const gn::ReportPlayer* p) {
  std::string h = "<tr><td><a href=\"/match/" + id_hex(r.id) + "\">" + utc_text(r.start_s) +
                  "</a></td><td>" + html_escape(r.mode) + "</td><td>" + html_escape(r.map) +
                  "</td><td>" + html_escape(r.server) + "</td>";
  if (p)
    h += (score_column(spec) ? "<td>" + std::to_string(p->score) + "</td>" : std::string()) +
         "<td>" + std::to_string(p->frags) + " / " + std::to_string(p->deaths) + "</td><td>" +
         std::to_string(p->ping_avg) + "</td>";
  else
    h += "<td>" + std::to_string(r.players.size()) + "</td>";
  return h + "</tr>";
}

}  // namespace ge::hub::stats_detail
