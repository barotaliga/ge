// JOIN A GAME over the whole window in a game's letters (servers_letters.hpp).
//
// ge:summary Lays out JOIN A GAME over the whole window: filters, columns, the players' panel
// ge:keywords server-browser servers full-screen letters layout columns players-panel filters foot
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_letters.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/server_list.hpp"

namespace shooters_edge::menu {

namespace {

namespace br = ge::browser;
namespace gn = ge::net;
namespace ui = ge::ui;

struct Line {
  std::string words;
  LetterInk ink = LetterInk::value;
};

std::string count_of(int n, std::string_view one) {
  return std::to_string(n) + " " + std::string(one) + (n == 1 ? "" : "s");
}

std::string mode_of(const ServersSheet& sheet, const gn::ServerInfo& in) {
  return sheet.mode ? sheet.mode(in) : in.mode;
}

std::string cell(const ServersPage& page, const ServersSheet& sheet, int index, int column) {
  const gn::ServerEntry& e = page.list().entries[static_cast<size_t>(index)];
  const gn::ServerInfo& in = e.info;
  switch (column) {
    case ServerColumn::name:
      return (in.locked ? "*" : "") + (in.name.empty() ? gn::to_string(e.address) : in.name);
    case ServerColumn::map:
      return in.map;
    case ServerColumn::mode:
      return mode_of(sheet, in);
    case ServerColumn::players:
      return std::to_string(in.players) + "/" + std::to_string(in.max_players);
    case ServerColumn::ping:
      return page.latency_text(index);
    case ServerColumn::mod:
      return in.game;
    case ServerColumn::state:
      return in.state;
    default:
      return gn::to_string(e.address);
  }
}

// The players of a server, the best first; by team, each under its sum, where they stand in teams.
std::vector<Line> player_lines(const LetterKit& k, const gn::ServerInfo& in, size_t n) {
  std::vector<const gn::ServerPlayer*> playing, watching;
  std::map<std::string, int> sums;
  for (const gn::ServerPlayer& p : in.roster) {
    (p.spectator ? watching : playing).push_back(&p);
    if (!p.spectator) sums[p.team] += p.frags;
  }
  std::ranges::stable_sort(playing, std::ranges::greater{}, &gn::ServerPlayer::frags);
  std::vector<Line> out;
  const auto put = [&](const gn::ServerPlayer& p, LetterInk ink) {
    out.push_back({cut_text(pad_left(std::to_string(p.frags), 5) +
                                pad_left(std::to_string(p.ping_ms), 5) + "  " + k.plain(p.name),
                            n),
                   ink});
  };
  const bool teams = sums.size() > 1 && sums.size() < playing.size() && !sums.contains("");
  if (teams) {
    std::vector<std::pair<std::string, int>> order(sums.begin(), sums.end());
    std::ranges::stable_sort(order, std::ranges::greater{}, &std::pair<std::string, int>::second);
    for (const auto& [team, sum] : order) {
      if (!out.empty()) out.push_back({});
      out.push_back({cut_text(pad_left(std::to_string(sum), 5) + "       " + k.plain(team), n),
                     LetterInk::lit});
      for (const gn::ServerPlayer* p : playing)
        if (p->team == team) put(*p, LetterInk::value);
    }
  } else {
    for (const gn::ServerPlayer* p : playing) put(*p, LetterInk::value);
  }
  if (!watching.empty()) {
    if (!out.empty()) out.push_back({});
    for (const gn::ServerPlayer* p : watching)
      out.push_back({cut_text("  watching  " + k.plain(p->name), n), LetterInk::faded});
  }
  return out;
}

// The selected server in `box`: its map and mode, its players, then what else it says of itself.
void server_panel(const LetterSheet& s, const ui::Rect& box, const gn::ServerEntry& e,
                  const ServersSheet& sheet) {
  const LetterKit& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + k.w, end = box.bottom() - k.pitch * 0.5f;
  const size_t n = s.chars(box.w - 2 * k.w);
  std::vector<Line> lines;
  const std::vector<Line> players = player_lines(k, e.info, n);
  lines.insert(lines.end(), players.begin(), players.end());
  if (players.empty()) lines.push_back({k.plain("nobody is on it"), LetterInk::faded});
  const size_t told = lines.size();
  if (!e.info.keys.empty()) lines.push_back({});
  for (const auto& [key, value] : e.info.keys)
    lines.push_back(
        {cut_text(k.plain(std::string(key).append(" ").append(value)), n), LetterInk::faded});

  float y = box.y + k.pitch * 0.5f;
  if (sheet.picture && box.h > 14 * k.pitch) {
    const float h = std::floor(std::min(box.h * 0.36f, (box.w - 2 * k.w) * 0.75f));
    const float w = std::floor(h * 4 / 3);
    if (sheet.picture(e.info, {std::floor(box.x + (box.w - w) / 2), y, w, h}))
      y += h + k.pitch * 0.75f;
  }
  std::string head = e.info.map;
  for (const std::string& more : {mode_of(sheet, e.info), e.info.state})
    if (!more.empty()) head += (head.empty() ? "" : "  ") + more;
  s.put(cut_text(k.plain(head.empty() ? "no answer yet" : head), n), x, y, LetterInk::lit);
  y += k.pitch * 1.5f;
  s.put(cut_text(k.plain("score ping  name"), n), x, y, LetterInk::label);
  y += k.pitch * 1.25f;
  for (size_t i = 0; i < lines.size() && y + k.h <= end; i++, y += k.pitch) {
    if (y + k.pitch + k.h > end && i + 1 < told) {
      const auto left = std::count_if(lines.begin() + static_cast<std::ptrdiff_t>(i),
                                      lines.begin() + static_cast<std::ptrdiff_t>(told),
                                      [](const Line& l) { return !l.words.empty(); });
      s.put(cut_text(k.plain("and " + std::to_string(left) + " more"), n), x, y, LetterInk::faded);
      return;
    }
    if (!lines[i].words.empty()) s.put(lines[i].words, x, y, lines[i].ink);
  }
}

// What is shown and in what order, each a button; wrapped where they do not fit. The next line.
float filter_line(const LetterSheet& s, const ServersPage& page, float y,
                  std::vector<br::LookButton>& buttons) {
  const LetterKit& k = s.k;
  struct Word {
    std::string label, value;
    bool on;  // it hides something, or is not at its start
    br::Press press;
    int filter = -1;
  };
  std::vector<Word> words = {
      {"full", page.hide_full() ? "hidden" : "shown", page.hide_full(), br::Press::full},
      {"empty", page.hide_empty() ? "hidden" : "shown", page.hide_empty(), br::Press::empty},
      {"mode", page.mode_shown().empty() ? "all" : page.mode_shown(), !page.mode_shown().empty(),
       br::Press::mode},
      {"ping", page.ping_bound() > 0 ? "under " + std::to_string(page.ping_bound()) : "any",
       page.ping_bound() > 0, br::Press::ping}};
  for (int i = 0; i < static_cast<int>(page.filters().size()); i++) {
    const std::string on = page.filter_words(i);
    words.push_back({std::to_string(i + 1) + " " + page.filters()[static_cast<size_t>(i)].name,
                     on.empty() ? "all" : on, !on.empty(), br::Press::filter, i});
  }
  words.push_back({"sort", page.sort_words(), false, br::Press::sort});
  float x = s.left;
  for (const Word& w : words) {
    const std::string label = k.plain(w.label + ": "), value = k.plain(w.value);
    const float across = s.wide(label.size() + value.size());
    if (x > s.left && x + across > s.right) {
      x = s.left;
      y += k.pitch * 1.25f;
    }
    s.put(label, x, y, LetterInk::label);
    s.put(value, x + s.wide(label.size()), y, w.on ? LetterInk::lit : LetterInk::value);
    buttons.push_back({w.press, {x, y - (k.pitch - k.h) / 2, across, k.pitch}, {}, w.filter});
    x += across + s.wide(3);
  }
  return y;
}

}  // namespace

void draw_servers_letters(ui::DrawList& list, ServersPage& page, ServersSheet sheet, int width,
                          int height) {
  const LetterKit& k = sheet.letters;
  const LetterSheet s(list, k, width, height);
  std::vector<ui::Rect> cells;
  std::vector<br::LookButton> buttons = std::move(sheet.more);
  const std::vector<int>& rows = page.rows();
  const int count = static_cast<int>(rows.size());
  const bool arranging = page.columns().up();
  const gn::ServerEntry* picked =
      page.selected() < count
          ? &page.list().entries[static_cast<size_t>(rows[static_cast<size_t>(page.selected())])]
          : nullptr;

  float y = s.title(sheet.title);
  const std::string said = page.said();
  const std::string facts = picked == nullptr ? std::string() : gn::to_string(picked->address);
  float foot = 0;
  if (arranging)
    foot = s.foot(said, true, {"left/right moves it", "enter hides or shows it", "esc done"});
  else
    foot = s.foot(said.empty() ? facts : said, !said.empty(),
                  {"enter joins", "f full", "e empty", "m mode", "p ping", "left/right sorts",
                   "o turns", "c columns", "r asks again", "esc back"});

  const bool going = page.refreshing();
  std::string state = count_of(gn::server_list_answered(page.list()), "server");
  if (page.hidden() > 0) state += ", " + std::to_string(page.hidden()) + " hidden";
  if (going) state += ", asking";
  s.to_right(k.plain(state), s.right, y - k.pitch * 0.75f - k.h, LetterInk::label);
  y = filter_line(s, page, y, buttons);

  const ListRoom room = s.room(y + k.pitch * 1.75f, foot - k.pitch * 0.75f, arranging);
  const int first = page.first_row(room.fits), last = std::min(count, first + room.fits);
  std::vector<PlacedColumn> columns;
  for (const ListColumnRow& c : page.columns().rows())
    if (c.shown) columns.push_back({c.column, page.columns().name(c.column).size(), 0});
  std::vector<std::vector<std::string>> lines;
  for (int r = first; r < last; r++) {
    std::vector<std::string>& line = lines.emplace_back();
    for (PlacedColumn& c : columns) {
      line.push_back(k.plain(cell(page, sheet, rows[static_cast<size_t>(r)], c.column)));
      const size_t most =
          c.column == ServerColumn::name ? room.chars : std::max<size_t>(10, room.chars / 4);
      c.n = std::max(c.n, std::min(line.back().size(), most));
    }
  }
  std::vector<int> order;  // each cell's column, as `lines` has them
  order.reserve(columns.size());
  for (const PlacedColumn& c : columns) order.push_back(c.column);
  place_columns(columns, room.chars, ServerColumn::name, 16,
                std::array{+ServerColumn::address, +ServerColumn::state, +ServerColumn::mod,
                           +ServerColumn::mode, +ServerColumn::map});
  const auto figures = [](int column) {
    return column == ServerColumn::players || column == ServerColumn::ping;
  };
  if (count > 0)
    for (const PlacedColumn& c : columns) {
      const std::string head = k.plain(page.columns().name(c.column));
      s.put(figures(c.column) ? pad_left(head, c.n) : head, s.left + s.wide(c.at), room.top,
            LetterInk::label);
    }
  y = room.rows;
  for (int r = first; r < last; r++, y += k.pitch) {
    const gn::ServerEntry& e =
        page.list().entries[static_cast<size_t>(rows[static_cast<size_t>(r)])];
    const bool on = r == page.selected();
    const ui::Rect box = s.row(s.left, y, room.w, on);
    if (!arranging) cells.push_back(box);
    for (const PlacedColumn& c : columns) {
      const auto at = static_cast<size_t>(std::ranges::find(order, c.column) - order.begin());
      const std::string words = cut_text(lines[static_cast<size_t>(r - first)][at], c.n);
      s.put(figures(c.column) ? pad_left(words, c.n) : words, s.left + s.wide(c.at), y,
            on            ? LetterInk::lit
            : !e.answered ? LetterInk::faded
            : c.column == ServerColumn::name ||
                    (c.column == ServerColumn::players && e.info.players > 0)
                ? LetterInk::value
                : LetterInk::label);
    }
  }
  if (count == 0) {
    const bool hid = page.hidden() > 0;
    s.put(k.plain(hid     ? "Every server is hidden."
                  : going ? "Looking for servers."
                          : "No servers found."),
          s.left, room.rows, LetterInk::value);
    s.put(cut_text(k.plain(hid                   ? "The words above say what hides them."
                           : going               ? "On your network and on the internet."
                           : page.asks_masters() ? "None answered; R asks again."
                                                 : "None on your network, and no master is named."),
                   room.chars),
          s.left, room.rows + 1.5f * k.pitch, LetterInk::label);
  }
  if (count > room.fits)
    s.to_right(k.plain(std::to_string(first + 1) + "-" + std::to_string(last) + " of " +
                       std::to_string(count)),
               s.left + room.w, room.range, LetterInk::faded);
  std::vector<ui::Rect> column_cells;
  if (arranging)
    s.columns_panel(room.panel, page.columns(), columns, column_cells);
  else if (picked != nullptr && room.panel.h > 0)
    server_panel(s, room.panel, *picked, sheet);
  page.take_sheet(
      std::move(cells), std::move(buttons),
      count > 0 && !arranging ? ui::Rect{s.left, room.top, room.w, k.pitch} : ui::Rect{},
      std::move(column_cells));
}

}  // namespace shooters_edge::menu
