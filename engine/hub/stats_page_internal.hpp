// The pieces the hub's stats pages share (stats_page.cpp's Player, Match and Leaders pages):
// reading the ask, the numbers as text, the columns a game declares, and HTML pieces. Defined in
// stats_page_parts.cpp; only the stats pages include it.
//
// ge:summary The hub stats pages' shared pieces: the ask, numbers, columns, HTML parts
// ge:keywords hub stats query filter weapons columns html tiles match-row internal
// ge:skill net
// ge:test tests/hub_stats_page_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "account/store.hpp"
#include "hub/stats_page.hpp"

namespace ge::hub::stats_detail {

namespace ga = ge::account;
namespace gn = ge::net;

struct Weapon {
  std::string name;
  int64_t attacks = 0, hits = 0, kills = 0, deaths = 0;
};

// ---- the ask ----
int hex_digit(char c);
std::string decode(std::string_view s);
// Every value of `key` in the query, a comma-separated value split, empty ones left out.
std::vector<std::string> params(std::string_view target, std::string_view key);
std::string param(std::string_view target, std::string_view key);
long long number(const std::string& s, long long fallback);
ga::TotalsFilter filter_of(std::string_view target);
// The filter as a query (`&`-led), so a link keeps it.
std::string filter_query(const ga::TotalsFilter& f);
bool report_keeps(const ga::TotalsFilter& f, const gn::MatchReport& r, const gn::ReportPlayer* p);
// ---- the numbers ----
std::string fixed1(double v);
std::string pct(int64_t part, int64_t whole);
std::string efficiency(int64_t frags, int64_t deaths);
std::string clock_text(int64_t seconds);
std::string id_hex(uint64_t id);
bool ends_with(const std::string& s, std::string_view tail);
int64_t get(const std::map<std::string, int64_t>& c, const std::string& k);
// The weapons the columns name (`<w>_attacks` and `<w>_hits`), by kills, then name.
std::vector<Weapon> weapons_of(const std::map<std::string, int64_t>& c);
bool weapon_column(const std::map<std::string, int64_t>& c, const std::string& name);
std::string label(const std::string& column);
const HubColumn* hint_of(const HubSpec& spec, const std::string& column);
// A column's words: the game's hint, else its name made readable.
std::string column_label(const HubSpec& spec, const std::string& column);
// A column's value as the game's hint reads it: "-" for a measure not taken (negative).
std::string column_value(const HubSpec& spec, const std::string& column, int64_t v);
// The hints' sentences for the columns shown, one paragraph.
std::string column_notes(const HubSpec& spec, const std::vector<std::string>& shown);
std::map<std::string, int64_t> columns_of(const gn::MatchReport& r, const gn::ReportPlayer& p);
const ga::Account* account_named(const ga::Service& svc, const std::string& name);
std::string player_link(const ga::Service& svc, const gn::ReportPlayer& p);
const gn::MatchReport* match_by_id(const ga::Service& svc, std::string_view hex, bool* counted);
const gn::ReportPlayer* seat_of(const gn::MatchReport& r, uint64_t account);
// ---- HTML pieces ----
std::string page(const HubSpec& spec, const std::string& title, const char* on,
                 const std::string& main);
std::string options(const std::vector<std::string>& values, const std::string& on,
                    const char* every);
// The filter form: game, map, mode, the modes left out, the ping; `extra` more fields first.
std::string filter_form(const char* action, const ga::TotalsFilter& f,
                        const std::set<std::string>& games, const std::set<std::string>& maps,
                        const std::set<std::string>& modes, const std::string& extra);
std::string tile(const std::string& value, const char* what);
std::string tiles(const ga::Totals& t);
std::string weapons_table(const std::vector<Weapon>& ws);
std::string others_table(const HubSpec& spec, const std::map<std::string, int64_t>& c);
// The score's own column, unless the game's score is its frags (then the frags column says it).
bool score_column(const HubSpec& spec);
std::string match_row(const HubSpec& spec, const gn::MatchReport& r, const gn::ReportPlayer* p);

}  // namespace ge::hub::stats_detail
