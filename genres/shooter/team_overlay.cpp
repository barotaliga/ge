// The team line written and read, the book kept, the rows picked and cut into aligned cells.
//
// ge:summary team_info_line, parse_team_info, TeamBook, team_rows and team_cells defined
// ge:keywords team-overlay teaminfo tinfo team_rows team_cells parse_team_info team_info_line
// ge:skill shooter ui net
// ge:test tests/shooter_team_overlay_test.cpp
#include "shooter/team_overlay.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace ge::shooter {

namespace {

std::string word_or_dash(const std::string& w) { return w.empty() ? "-" : w; }

// The next field of `text` from `at`: a quoted string (its quotes off) or a run to the next
// blank; false at the line's end.
bool next_field(std::string_view text, size_t& at, std::string_view& out) {
  while (at < text.size() && text[at] == ' ') ++at;
  if (at >= text.size() || text[at] == '\n') return false;
  if (text[at] == '"') {
    const size_t end = text.find('"', at + 1);
    if (end == std::string_view::npos) return false;
    out = text.substr(at + 1, end - at - 1);
    at = end + 1;
    return true;
  }
  size_t end = at;
  while (end < text.size() && text[end] != ' ' && text[end] != '\n') ++end;
  out = text.substr(at, end - at);
  at = end;
  return true;
}

bool number(std::string_view w, long long& v) {
  const auto r = std::from_chars(w.data(), w.data() + w.size(), v);
  return r.ec == std::errc() && r.ptr == w.data() + w.size();
}

std::string cut(std::string_view w, int most) {
  return std::string(w.substr(0, most > 0 ? static_cast<size_t>(most) : w.size()));
}

}  // namespace

std::string team_info_line(const TeamInfo& t) {
  std::string nick;
  for (const char c : t.nick)
    if (c != '"' && c != '\n') nick += c;
  std::string s(kTeamInfoWord);
  const auto whole = [](float v) { return std::to_string(std::lround(v)); };
  s += " " + std::to_string(t.slot) + " " + whole(t.origin.x) + " " + whole(t.origin.y) + " " +
       whole(t.origin.z) + " " + std::to_string(t.health) + " " + std::to_string(t.armour) + " " +
       std::to_string(t.items) + " \"" + nick + "\"";
  if (t.geared)
    s += " " + word_or_dash(t.gear.weapons) + " " + std::to_string(t.ammo) + " " +
         std::to_string(t.gear.armour_class) + " " + word_or_dash(t.gear.powers);
  return s + "\n";
}

std::optional<TeamInfo> parse_team_info(std::string_view text) {
  if (!text.starts_with(kTeamInfoWord)) return std::nullopt;
  size_t at = kTeamInfoWord.size();
  if (at >= text.size() || text[at] != ' ') return std::nullopt;
  std::string_view f;
  long long v[7] = {};
  for (long long& n : v)
    if (!next_field(text, at, f) || !number(f, n)) return std::nullopt;
  if (v[0] < 0 || v[0] >= kTeamSlots) return std::nullopt;
  TeamInfo t;
  t.slot = static_cast<int>(v[0]);
  t.origin = {static_cast<float>(v[1]), static_cast<float>(v[2]), static_cast<float>(v[3])};
  t.health = static_cast<int>(std::clamp<long long>(v[4], -9999, 9999));
  t.armour = static_cast<int>(std::clamp<long long>(v[5], -9999, 9999));
  t.items = static_cast<uint32_t>(v[6]);
  if (next_field(text, at, f)) t.nick = std::string(f);
  // Our four fields, all or none.
  std::string_view weapons, ammo, cls, powers;
  long long a = 0, c = 0;
  if (next_field(text, at, weapons) && next_field(text, at, ammo) && next_field(text, at, cls) &&
      next_field(text, at, powers) && number(ammo, a) && number(cls, c)) {
    t.geared = true;
    t.gear.weapons = weapons == "-" ? "" : std::string(weapons);
    t.gear.powers = powers == "-" ? "" : std::string(powers);
    t.gear.armour_class = static_cast<int>(std::clamp<long long>(c, 0, 3));
    t.ammo = static_cast<int>(std::clamp<long long>(a, -1, 9999));
  }
  return t;
}

void TeamBook::take(const TeamInfo& t, double now) {
  if (t.slot < 0 || t.slot >= kTeamSlots) return;
  info[static_cast<size_t>(t.slot)] = t;
  at[static_cast<size_t>(t.slot)] = now;
}

void TeamBook::clear() {
  at.fill(-1e9);
  for (TeamInfo& t : info) t = {};
}

void team_rows(const TeamBook& book, const Roster& roster, const TeamRead& read, double now,
               std::vector<TeamRow>& out) {
  out.clear();
  const int me = roster.me;
  const bool placed = me >= 0 && static_cast<size_t>(me) < roster.teams.size();
  const std::string_view my_team =
      placed ? std::string_view(roster.teams[static_cast<size_t>(me)]) : std::string_view();
  const bool by_team = roster.teamplay && !my_team.empty();
  std::vector<std::pair<int, TeamRow>> rows;
  for (int s = 0; s < kTeamSlots; ++s) {
    const auto k = static_cast<size_t>(s);
    if (k >= roster.names.size() || roster.names[k].empty()) continue;
    if (book.at[k] < -1e8 || (read.fresh_s > 0 && now - book.at[k] > read.fresh_s)) continue;
    if (s == me && !read.show_me) continue;
    if (by_team && (k >= roster.teams.size() || roster.teams[k] != my_team)) continue;
    const TeamInfo& t = book.info[k];
    TeamRow r;
    r.name = t.nick.empty() ? roster.names[k] : t.nick;
    if (read.place_of != nullptr) r.place = read.place_of(read.ctx, t.origin);
    r.health = t.health, r.armour = t.armour;
    const TeamGear gear = t.geared               ? t.gear
                          : read.gear != nullptr ? read.gear(t.items)
                                                 : TeamGear{};
    r.armour_class = t.armour > 0 ? gear.armour_class : 0;
    r.weapons = gear.weapons, r.powers = gear.powers;
    r.ammo = t.geared ? t.ammo : -1;
    r.me = s == me;
    r.dead = t.health <= 0;
    rows.emplace_back(s, std::move(r));
  }
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
    return a.second.name != b.second.name ? a.second.name < b.second.name : a.first < b.first;
  });
  for (auto& [slot, row] : rows) out.push_back(std::move(row));
}

namespace {

// One column of the table: what a row writes in it and in which colour, and where the words sit
// in the column's width.
struct TeamColumn {
  hud::Anchor at;
  std::string (*word)(const TeamRow&, const TeamLook&);
  ui::Color (*color)(const TeamRow&, const TeamLook&);
  bool (*used)(const TeamRow&) = nullptr;  // null: always; else the column shows if any row says so
};

const std::array<TeamColumn, 7> kTeamColumns{{
    {hud::Anchor::right,
     [](const TeamRow& r, const TeamLook& l) { return cut(r.name, l.name_width); },
     [](const TeamRow& r, const TeamLook& l) { return r.me ? l.own : l.name; }},
    {hud::Anchor::left,
     [](const TeamRow& r, const TeamLook& l) { return "[" + cut(r.place, l.place_width) + "]"; },
     [](const TeamRow&, const TeamLook& l) { return l.place; },
     [](const TeamRow& r) { return !r.place.empty(); }},
    {hud::Anchor::right,
     [](const TeamRow& r, const TeamLook&) {
       return r.dead ? std::string("dead") : std::to_string(r.health) + "/";
     },
     [](const TeamRow& r, const TeamLook& l) {
       return r.health <= l.low_health ? l.low : l.health;
     }},
    {hud::Anchor::left,
     [](const TeamRow& r, const TeamLook&) {
       return r.dead ? std::string() : std::to_string(r.armour);
     },
     [](const TeamRow& r, const TeamLook& l) {
       return l.armour[static_cast<size_t>(std::clamp(r.armour_class, 0, 3))];
     }},
    {hud::Anchor::left, [](const TeamRow& r, const TeamLook&) { return r.weapons; },
     [](const TeamRow&, const TeamLook& l) { return l.weapons; }},
    {hud::Anchor::left, [](const TeamRow& r, const TeamLook&) { return r.powers; },
     [](const TeamRow&, const TeamLook& l) { return l.powers; },
     [](const TeamRow& r) { return !r.powers.empty(); }},
    {hud::Anchor::right,
     [](const TeamRow& r, const TeamLook&) {
       return r.ammo >= 0 ? std::to_string(r.ammo) : std::string();
     },
     [](const TeamRow&, const TeamLook& l) { return l.ammo; },
     [](const TeamRow& r) { return r.ammo >= 0; }},
}};

}  // namespace

void team_cells(std::span<const TeamRow> rows, const hud::Face& face, const TeamLook& look,
                std::vector<hud::Cell>& out) {
  out.clear();
  // The columns that show, each as wide as its widest word.
  struct Shown {
    const TeamColumn* column;
    float width;
  };
  std::vector<Shown> shown;
  for (const TeamColumn& c : kTeamColumns) {
    if (c.used != nullptr && std::none_of(rows.begin(), rows.end(), c.used)) continue;
    float widest = 0;
    for (const TeamRow& r : rows)
      widest = std::max(widest, hud::text_width(face, look.text_size, c.word(r, look)));
    if (widest > 0) shown.push_back({&c, widest});
  }
  for (const TeamRow& r : rows) {
    bool first = true;
    for (const Shown& s : shown) {
      hud::Cell& cell = out.emplace_back();
      cell.w = s.width, cell.h = look.text_size;
      cell.text = s.column->word(r, look);
      cell.text_at = static_cast<int>(s.column->at);
      cell.text_color = r.dead ? look.dead : s.column->color(r, look);
      cell.plate = cell.plate_low = look.backing;
      cell.breaks = first && &r != rows.data();
      first = false;
    }
  }
}

}  // namespace ge::shooter
