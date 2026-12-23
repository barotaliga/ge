// JOIN A GAME as the engine's modern menu draws it. Every size is a count of grid steps (4 px on
// a 720 px screen) or a share of the style's type sizes, so the page scales with the frame.
// Columns are laid out right to left by need, a server's row is one slab, and the bottom
// carries the selection's facts and roster over the key help. A game's own filters stand in a row
// of their own over the columns, each under its number key and clickable.
//
// ge:summary JOIN A GAME on screen: counts, sized columns, slabs, what an empty list says, footer
// ge:keywords server-browser draw-browser column-widths narrow-screen row-colours scroll-range
// ge:keywords empty-state footer-facts players-line modern-menu-look grid-steps filter-tabs
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "browser/browser_state.hpp"
#include "ui/font.hpp"
#include "ui/paint.hpp"

namespace ge::browser {
namespace {

using net::ServerColumn;
using ui::Align;

constexpr std::string_view kDot = "  \xc2\xb7  ";
constexpr std::string_view kKeysLine =
    "ENTER JOIN   LEFT/RIGHT/D SORT   F/E/M/P FILTERS   R REFRESH   ESC BACK";

constexpr float kStep = 4;  // one grid step at the 720 px reference

struct Paper {
  ui::DrawList& out;
  const ui::MenuStyle& look;
  const ui::Font& heavy = look.title_font ? *look.title_font : ui::ui_font(ui::Weight::semibold);
  const ui::Font& light = look.small_font ? *look.small_font : ui::ui_font(ui::Weight::medium);
  float wide = static_cast<float>(out.width());
  float high = static_cast<float>(out.height());

  float tabs = 0;  // the height the game's filters take over the columns

  float unit() const { return std::min(wide, high) / 720; }
  float steps(float n) const { return n * kStep * unit(); }
  bool upright() const { return high > wide; }
  float edge() const { return steps(upright() ? 6.0f : 12.0f); }
  float grow() const { return std::max(unit(), 0.75f); }
  float big() const { return look.title_size * grow(); }
  float word() const { return look.small_size * grow(); }
  float line() const { return word() * 1.6f; }
  float inner() const { return wide - 2 * edge(); }
  float title_base() const { return edge() + big(); }
  float heads_base() const { return title_base() + line() * (upright() ? 2.4f : 1.6f) + tabs; }
  float keys_base() const { return high - edge(); }
  float players_base() const { return keys_base() - line() * 1.3f; }
  float facts_base() const { return players_base() - line(); }
  // Where a cell's words start, and how they are aligned, in a column at `x` this wide.
  float pen(float x, float width, bool right) const { return right ? x + width - steps(2) : x; }
};

enum class Cell : uint8_t { name, address, mode, game, map, players, frags, time, ping, skill };

struct Column {
  Cell cell;
  std::string_view head;
  float span;  // in grid steps; the name's is what is left
  bool right;
  bool shown = true;
};

// The columns of this frame, the least needed dropped while the name would be too narrow.
std::vector<Column> lay_columns(const Paper& p, const Knobs& k) {
  const bool roomy = p.inner() >= p.steps(190);
  std::array<Column, 10> all = {{
      {Cell::name, "NAME", 0, false, true},
      {Cell::address, "ADDRESS", 44, false, k.show.address},
      {Cell::mode, "MODE", 24, false, roomy},
      {Cell::game, "GAME", 24, false, k.show.game},
      {Cell::map, "MAP", 30, false, k.show.map},
      {Cell::players, "PLAYERS", 26, true, k.show.players},
      {Cell::frags, "FL", 12, true, k.show.frags},
      {Cell::time, "TL", 12, true, k.show.time},
      {Cell::ping, "PING", 18, true, k.show.ping},
      {Cell::skill, "SKILL", 16, true, roomy},
  }};
  const auto left_for_name = [&] {
    float taken = p.steps(6);
    for (const Column& c : all) taken += c.shown ? p.steps(c.span) : 0;
    return p.inner() - taken;
  };
  for (const Cell drop :
       {Cell::address, Cell::game, Cell::frags, Cell::time, Cell::mode, Cell::skill}) {
    if (left_for_name() >= p.steps(50)) continue;
    std::find_if(all.begin(), all.end(), [&](const Column& c) { return c.cell == drop; })->shown =
        false;
  }
  all[0].span = std::max(p.steps(20), left_for_name()) / p.steps(1);
  std::vector<Column> shown;
  std::copy_if(all.begin(), all.end(), std::back_inserter(shown),
               [](const Column& c) { return c.shown; });
  return shown;
}

bool sorted_by(Cell cell, const std::vector<net::ServerSortKey>& keys) {
  if (keys.empty()) return false;
  const net::ServerSortKey& first = keys.front();
  switch (cell) {
    case Cell::name:
      return first.column == ServerColumn::name;
    case Cell::address:
      return first.column == ServerColumn::address;
    case Cell::mode:
      return first.column == ServerColumn::mode;
    case Cell::game:
      return first.column == ServerColumn::game;
    case Cell::map:
      return first.column == ServerColumn::map;
    case Cell::players:
      return first.column == ServerColumn::players;
    case Cell::frags:
      return first.column == ServerColumn::key && first.key == "fraglimit";
    case Cell::time:
      return first.column == ServerColumn::key && first.key == "timelimit";
    case Cell::ping:
      return first.column == ServerColumn::ping;
    case Cell::skill:
      return first.column == ServerColumn::skill;
  }
  return false;
}

std::string info_value(const net::ServerEntry& e, std::string_view key, bool any_case) {
  for (const auto& [name, value] : e.info.keys) {
    const bool same = any_case ? folded_equal(name, key) : name == key;
    if (same) return value;
  }
  return {};
}

// The serverinfo key a limit column reads, or none for a column that is not a limit.
const char* limit_key(Cell cell) {
  if (cell == Cell::frags) return "fraglimit";
  if (cell == Cell::time) return "timelimit";
  return nullptr;
}

// A column read straight off the entry's own fields.
std::string field_text(const net::ServerEntry& e, Cell cell) {
  const net::ServerInfo& i = e.info;
  if (cell == Cell::players)
    return std::to_string(i.players) + " / " + std::to_string(i.max_players);
  if (cell == Cell::skill) return i.skill >= 0 ? std::to_string(i.skill) : std::string("-");
  if (cell == Cell::address) return net::to_string(e.address);
  if (cell == Cell::mode) return capitals(printable(i.mode));
  if (cell == Cell::name) return std::string(i.locked ? "* " : "").append(printable(i.name));
  return cell == Cell::game ? i.game : i.map;
}

std::string cell_text(const ServerBrowser& page, int index, Cell cell) {
  if (cell == Cell::ping) return page.latency_text(index);
  const net::ServerEntry& e = page.list().entries[static_cast<size_t>(index)];
  const char* key = limit_key(cell);
  if (key == nullptr) return field_text(e, cell);
  std::string value = printable(info_value(e, key, false));
  return value.empty() ? std::string("-") : value;
}

// The parts with the separator between.
std::string joined(const std::vector<std::string>& parts) {
  std::string out;
  for (const std::string& part : parts) out.append(out.empty() ? "" : kDot).append(part);
  return out;
}

// The counts, then what the list is doing, then the filters: beside the title, or under it
// when they do not fit.
std::string tally_words(const net::ServerList& l) {
  const int heard = net::server_list_answered(l);
  const auto known = static_cast<int>(l.entries.size());
  std::ostringstream tally;
  tally << heard << ' ' << (heard == 1 ? "SERVER" : "SERVERS");
  if (known > heard) tally << " OF " << known << " ASKED";
  return tally.str();
}

std::string title_words(const ServerBrowser& page) {
  std::vector<std::string> parts(2);
  parts[0] = tally_words(page.list());
  parts[1] = page.refreshing() ? "REFRESHING" : "SORTED BY " + capitals(page.sort_words());
  if (const std::string f = page.filter_label(); !f.empty())
    parts.push_back(f + " (" + std::to_string(page.hidden()) + " HIDDEN)");
  return joined(parts);
}

void put_title(const Paper& p, const ServerBrowser& page) {
  const float used = p.out.text(p.heavy, p.big(), p.edge(), p.title_base(), "SERVERS", p.look.text,
                                Align::left, p.look.tracking);
  const std::string words = title_words(page);
  const bool below = used + p.light.advance(words, p.word()) + p.steps(6) > p.inner();
  if (below) {
    p.out.text(p.light, p.word(), p.edge(), p.title_base() + p.line(),
               cut_to(p.light, p.word(), words, p.inner()), p.look.text_dim);
    return;
  }
  p.out.text(p.light, p.word(), p.wide - p.edge(), p.title_base(), words, p.look.text_dim,
             Align::right);
}

// The game's filters in a row, wrapped where they do not fit: the number key, then the filter's
// name, or what it hides while it hides something. Their boxes go to `into`; the height they took.
float put_filters(const Paper& p, const ServerBrowser& page, std::vector<LookButton>& into) {
  const int count = static_cast<int>(page.filters().size());
  if (count == 0) return 0;
  const float first = p.heads_base();
  const float pitch = p.line() * 1.25f;
  float x = p.edge();
  float base = first;
  for (int i = 0; i < count; ++i) {
    const std::string on = page.filter_words(i);
    const std::string words =
        (i < 9 ? std::to_string(i + 1) + "  " : std::string()) +
        capitals(on.empty() ? page.filters()[static_cast<size_t>(i)].name : on);
    const std::string shown = cut_to(p.light, p.word(), words, p.inner() - p.steps(4));
    const float width = p.light.advance(shown, p.word()) + p.steps(4);
    if (x > p.edge() && x + width > p.edge() + p.inner()) {
      x = p.edge();
      base += pitch;
    }
    const ui::Rect box{x, base - p.word() * 1.1f, width, p.word() * 1.55f};
    p.out.rect(box, on.empty() ? p.look.slab : p.look.accent, p.look.radius * p.unit());
    p.out.text(p.light, p.word(), x + p.steps(2), base, shown,
               on.empty() ? p.look.text_dim : p.look.text_focus);
    into.push_back({Press::filter, box, {}, i});
    x += width + p.steps(2);
  }
  return base - first + p.line() * 1.6f;
}

// Each column's left edge, the first one in from the slab's.
std::vector<float> column_starts(const Paper& p, const std::vector<Column>& cols) {
  std::vector<float> at(cols.size());
  float x = p.edge() + p.steps(3);
  for (size_t i = 0; i < cols.size(); ++i) {
    at[i] = x;
    x += p.steps(cols[i].span);
  }
  return at;
}

void put_heads(const Paper& p, const std::vector<Column>& cols, const std::vector<float>& at,
               const std::vector<net::ServerSortKey>& keys) {
  for (size_t i = 0; i < cols.size(); ++i) {
    const Column& c = cols[i];
    p.out.text(p.heavy, p.word() * 0.85f, p.pen(at[i], p.steps(c.span), c.right), p.heads_base(),
               c.head, sorted_by(c.cell, keys) ? p.look.accent_hi : p.look.text_dim,
               c.right ? Align::right : Align::left, p.look.tracking);
  }
}

// The selected server's facts in a line: address, folder, state, mods, watchers, LAN, route.
std::string facts_line(const ServerBrowser& page, const net::ServerEntry& e) {
  const net::ServerInfo& in = e.info;
  std::vector<std::string> parts{net::to_string(e.address), capitals(in.game),
                                 capitals(printable(in.state))};
  std::transform(in.mods.begin(), in.mods.end(), std::back_inserter(parts),
                 [](const std::string& m) { return capitals(printable(m)); });
  const bool watched = in.spectators > 0 || in.max_spectators > 0;
  parts.push_back(watched ? std::to_string(in.spectators) + "/" +
                                std::to_string(in.max_spectators) + " WATCHING"
                          : std::string());
  parts.emplace_back((e.from & net::kServerFromLan) != 0 ? "LAN" : "");
  parts.push_back(page.path_summary());
  std::erase(parts, std::string());
  return joined(parts);
}

// "name (team) frags" for each player in the game, spectators left out.
std::string roster_line(const net::ServerEntry& e) {
  std::vector<std::string> playing;
  for (const net::ServerPlayer& pl : e.info.roster) {
    if (pl.spectator) continue;
    std::string who = printable(pl.name);
    if (!pl.team.empty()) who.append(" (").append(pl.team).append(")");
    playing.push_back(who.append(" ").append(std::to_string(pl.frags)));
  }
  if (playing.empty()) return "NOBODY PLAYING";
  std::string all = playing.front();
  for (auto it = std::next(playing.begin()); it != playing.end(); ++it)
    all.append(", ").append(*it);
  return all;
}

void put_line(const Paper& p, float baseline, const std::string& words, ui::Color tone) {
  p.out.text(p.light, p.word(), p.edge(), baseline, cut_to(p.light, p.word(), words, p.inner()),
             tone);
}

// The entry under the highlight, or none when the highlight is off the shown rows.
const net::ServerEntry* entry_under_cursor(const ServerBrowser& page) {
  const auto at = static_cast<size_t>(page.selected());
  if (page.selected() < 0 || at >= page.rows().size()) return nullptr;
  const int index = page.rows()[at];
  return &page.list().entries.at(static_cast<size_t>(index));
}

void put_footer(const Paper& p, const ServerBrowser& page, bool facts_on) {
  put_line(p, p.keys_base(), std::string(kKeysLine), p.look.text_dim);
  const std::string note = page.note();
  const net::ServerEntry* e = facts_on ? entry_under_cursor(page) : nullptr;
  if (!note.empty())
    put_line(p, p.facts_base(), note, p.look.accent_hi);
  else if (e != nullptr)
    put_line(p, p.facts_base(), facts_line(page, *e), p.look.text_dim);
  if (e != nullptr) put_line(p, p.players_base(), roster_line(*e), p.look.text);
}

std::string under_words(const ServerBrowser& page) {
  if (const int n = page.hidden(); n > 0)
    return std::to_string(n) + (n == 1 ? " server answered" : " servers answered") +
           " and the filters hide them. F, E, M and P change the filters.";
  if (page.refreshing()) return "On the LAN and at the masters.";
  if (!page.asks_masters())
    return "None answered on the LAN. Name masters with sb_masters, or servers with sb_servers.";
  return "None answered on the LAN or at the masters. R asks again.";
}

void put_nothing(const Paper& p, const ServerBrowser& page, float top, float bottom) {
  const float mid = (top + bottom) / 2;
  std::string_view head = "NO SERVERS FOUND";
  if (page.hidden() > 0)
    head = "EVERY SERVER FILTERED OUT";
  else if (page.refreshing())
    head = "LOOKING FOR SERVERS";
  p.out.text(p.heavy, p.big() * 0.7f, p.wide / 2, mid, head, p.look.text, Align::center,
             p.look.tracking);
  p.out.text(p.light, p.word(), p.wide / 2, mid + p.line() * 1.4f,
             cut_to(p.light, p.word(), under_words(page), p.inner()), p.look.text_dim,
             Align::center);
}

// One server's slab and its cells; returns the slab.
struct RowPainter {
  const Paper& p;
  const ServerBrowser& page;
  const Knobs& k;
  const std::vector<Column>& cols;
  const std::vector<float>& at;

  ui::Rect paint(int index, float y, float height, bool lit) const {
    const ui::Rect slab{p.edge(), y, p.inner(), height - p.steps(1)};
    p.out.rect(slab, lit ? p.look.accent : p.look.slab, p.look.radius * p.unit());
    const net::ServerEntry& e = page.list().entries[static_cast<size_t>(index)];
    const ui::Color strong = lit ? p.look.text_focus : p.look.text;
    const ui::Color soft = lit ? p.look.text_focus : p.look.text_dim;
    const bool full = e.info.max_players > 0 && e.info.players >= e.info.max_players;
    const float base = slab.y + slab.h / 2 + p.word() * 0.36f;
    for (size_t i = 0; i < cols.size(); ++i) {
      const Column& c = cols[i];
      const bool name = c.cell == Cell::name;
      const ui::Font& font = name ? p.heavy : p.light;
      ui::Color tone = name ? strong : soft;
      if (full && c.cell == Cell::players) tone = lit ? strong : p.look.accent_hi;
      const float room = p.steps(c.span);
      const std::string words =
          cut_to(font, p.word(), cell_text(page, index, c.cell), room - p.steps(3));
      p.out.text(font, p.word(), p.pen(at[i], room, c.right), base, words, tone,
                 c.right ? Align::right : Align::left);
    }
    return slab;
  }
};

}  // namespace

void ServerBrowser::draw(ui::DrawList& out, const ui::MenuStyle& style) {
  State& st = *st_;
  st.row_boxes.clear();
  st.buttons.clear();
  st.faults.clear();
  Paper p{out, style};
  out.rect({0, 0, p.wide, p.high}, ui::hex(0x000000, 0.66f));
  put_title(p, *this);
  p.tabs = put_filters(p, *this, st.buttons);
  const std::vector<Column> cols = lay_columns(p, st.k);
  const std::vector<float> at = column_starts(p, cols);
  put_heads(p, cols, at, st.effective_keys());
  put_footer(p, *this, st.k.show.facts);

  const float floor_at = st.k.show.facts || !note().empty() ? p.facts_base() : p.keys_base();
  const float top = p.heads_base() + p.line() * 0.6f;
  const float bottom = floor_at - p.line() * 1.2f;
  if (st.rows.empty()) return put_nothing(p, *this, top, bottom);

  const float pitch = std::max(p.word() * 1.9f, p.steps(8.5f));
  const int fits = std::max(1, static_cast<int>((bottom - top) / pitch));
  const int first = first_row(fits);
  const int count = static_cast<int>(st.rows.size());
  const int last = std::min(count, first + fits);
  const RowPainter painter{p, *this, st.k, cols, at};
  for (int r = first; r < last; ++r) {
    const float y = top + pitch * static_cast<float>(r - first);
    st.row_boxes.push_back(painter.paint(st.rows[static_cast<size_t>(r)], y, pitch, r == st.pick));
  }
  if (count > fits)
    out.text(
        p.light, p.word() * 0.85f, p.wide - p.edge(), bottom + p.line() * 0.8f,
        std::to_string(first + 1) + "-" + std::to_string(last) + " OF " + std::to_string(count),
        style.text_dim, Align::right);
  if (p.light.advance(kKeysLine, p.word()) > p.inner())
    st.faults.push_back("the keys are wider than the screen at " + std::to_string(out.width()) +
                        "x" + std::to_string(out.height()));
}

}  // namespace ge::browser
