// JOIN A GAME over the whole window in a game's letters (servers_letters.hpp).
//
// ge:summary Lays out JOIN A GAME over the whole window: filters, columns, the players' panel
// ge:keywords server-browser servers full-screen letters layout columns players-panel filters foot
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/server_list.hpp"

namespace shooters_edge::menu {

namespace {

namespace br = ge::serverlist;
namespace gn = ge::net;
namespace ui = ge::ui;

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
      return (page.is_favourite(index) ? "+" : "") + std::string(in.locked ? "*" : "") +
             (in.name.empty() ? gn::to_string(e.address) : in.name);
    case ServerColumn::map:
      return in.map;
    case ServerColumn::mode:
      return mode_of(sheet, in);
    case ServerColumn::players:
      return std::to_string(gn::people(in)) + "/" + std::to_string(in.max_players);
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

// The selected server in `box`: its map and mode, its players, then what else it says of itself.
void server_panel(const LetterSheet& s, const ui::Rect& box, const gn::ServerEntry& e,
                  const ServersSheet& sheet, const FriendTest& friends, const ui::Image* apart) {
  const LetterKit& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + k.w, end = box.bottom() - k.pitch * 0.5f;
  const size_t n = s.chars(box.w - 2 * k.w);
  std::vector<SheetLine> lines;
  const std::vector<SheetLine> players = server_players(k, e.info, n, friends);
  lines.insert(lines.end(), players.begin(), players.end());
  if (players.empty()) lines.push_back({k.plain("nobody is on it"), LetterInk::faded});
  const size_t told = lines.size();
  if (!e.info.keys.empty()) lines.push_back({});
  // Its settings, without what the list and the head above say and its program's own marks.
  constexpr std::array<std::string_view, 6> kSaid = {"hostname", "sv_hostname", "map",
                                                     "mapname",  "maxclients",  "sv_maxclients"};
  for (const auto& [key, value] : e.info.keys)
    if (!key.starts_with("*") && std::ranges::count(kSaid, key) == 0)
      lines.push_back(
          {cut_text(k.plain(std::string(key).append(" ").append(value)), n), LetterInk::faded});

  float y = box.y + k.pitch * 0.5f;
  if (sheet.picture && box.h > 14 * k.pitch) {
    const float h = std::floor(std::min(box.h * 0.36f, (box.w - 2 * k.w) * 0.75f));
    const float w = std::floor(h * 4 / 3);
    const ui::Rect at{std::floor(box.x + (box.w - w) / 2), y, w, h};
    if (apart != nullptr) {
      ui::Box b;
      b.rect = at;
      b.image = apart;
      b.uv = {0, 0, static_cast<float>(apart->width), static_cast<float>(apart->height)};
      b.feather = 0;
      s.list.box(b);
    }
    if (apart != nullptr || sheet.picture(e.info, at)) y += h + k.pitch * 0.75f;
  }
  std::string head = e.info.map;
  for (const std::string& more : {mode_of(sheet, e.info), e.info.state})
    if (!more.empty()) head += (head.empty() ? "" : "  ") + more;
  s.put(cut_text(k.plain(head.empty() ? "no answer yet" : head), n), x, y, LetterInk::lit);
  y += k.pitch * 1.5f;
  s.put(cut_text(k.plain("score ping  name"), n), x, y, LetterInk::label);
  y += k.pitch * 1.25f;
  s.lines(lines, x, y, end, n, told);
}

// Every filter with what it says now, in `box`; the box of each row in sight is added to `cells`.
void filters_panel(const LetterSheet& s, const ui::Rect& box, ServersPage& page,
                   std::vector<ui::Rect>& cells) {
  const LetterKit& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + 2.5f * k.w;
  float y = box.y + k.pitch * 0.5f;
  s.put(k.plain("filters"), x, y, LetterInk::label);
  y += k.pitch * 1.75f;
  const std::vector<br::FilterRow> rows = page.filter_rows();
  const int fits = std::max(1, static_cast<int>((box.bottom() - y) / k.pitch));
  const int first = page.first_row(fits);
  for (int i = first; i < std::min(first + fits, static_cast<int>(rows.size())); i++) {
    const br::FilterRow& row = rows[static_cast<size_t>(i)];
    const bool at = i == page.filter_selected();
    const ui::Rect r{box.x + k.w, y - (k.pitch - k.h) / 2, box.w - 2 * k.w, k.pitch};
    if (at) k.mark(r, x);
    cells.push_back(r);
    const LetterInk ink = at ? LetterInk::lit : row.on ? LetterInk::value : LetterInk::label;
    const size_t n = s.chars(r.right() - k.w - x);
    const std::string value = k.plain(row.value);
    s.put(cut_text(k.plain(row.name), n > value.size() + 1 ? n - value.size() - 1 : 1), x, y, ink);
    s.to_right(value, r.right() - k.w, y, ink);
    y += k.pitch;
  }
}

// What is known of joining the selected server, after its address.
std::string facts_line(const ServersPage& page, int index) {
  std::string out = gn::to_string(page.list().entries[static_cast<size_t>(index)].address);
  if (const std::string by = page.route_words(index); !by.empty()) out += "   " + by;
  const br::ServerFacts f = page.facts(index);
  if (f.locked) out += "   wants a password";
  if (f.map_missing) out += "   map not here yet";
  for (const std::string& need : f.needs) out += "   " + need;
  return out;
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
  for (int i = 0; i < static_cast<int>(page.saved_filters().size()); i++) {
    const br::SavedFilter& f = page.saved_filters()[static_cast<size_t>(i)];
    if (f.words.empty()) continue;
    words.push_back({std::to_string(i + 1) + " " + (f.name.empty() ? f.words : f.name),
                     f.on ? "on" : "off", f.on, br::Press::saved, i});
  }
  for (int i = 0; i < static_cast<int>(page.filters().size()); i++) {
    const std::string on = page.filter_words(i);
    words.push_back({page.filters()[static_cast<size_t>(i)].name, on.empty() ? "all" : on,
                     !on.empty(), br::Press::filter, i});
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
    if (w.press == br::Press::saved) s.put(label.substr(0, 1), x, y, LetterInk::value);  // its key
    s.put(value, x + s.wide(label.size()), y, w.on ? LetterInk::lit : LetterInk::value);
    buttons.push_back({w.press, {x, y - (k.pitch - k.h) / 2, across, k.pitch}, {}, w.filter});
    x += across + s.wide(3);
  }
  return y;
}

// The keys of the list, a word or two each; those that mean nothing now are left out.
std::vector<std::string_view> list_keys(const ServersPage& page, const gn::ServerEntry* picked) {
  std::vector<std::string_view> out = {"enter join", "t spectate", "space look", "f search"};
  if (!page.search().empty()) out.emplace_back("k keep");
  out.insert(out.end(), {"v filters", "l favourite"});
  if (picked != nullptr && gn::people(picked->info) >= picked->info.max_players)
    out.emplace_back("q wait");
  out.insert(out.end(), {"j quick join", "left/right sort", "o order", "x routes", "c columns",
                         "r refresh", "esc back"});
  return out;
}

}  // namespace

std::vector<SheetLine> server_players(const LetterKit& k, const gn::ServerInfo& in, size_t n,
                                      const FriendTest& friends) {
  std::vector<const gn::ServerPlayer*> playing, watching;
  std::map<std::string, int> sums;
  for (const gn::ServerPlayer& p : in.roster) {
    (p.spectator ? watching : playing).push_back(&p);
    if (!p.spectator) sums[p.team] += p.frags;
  }
  std::ranges::stable_sort(playing, std::ranges::greater{}, &gn::ServerPlayer::frags);
  std::vector<SheetLine> out;
  const auto put = [&](const gn::ServerPlayer& p, LetterInk ink) {
    out.push_back(
        {cut_text(pad_left(std::to_string(p.frags), 5) + pad_left(std::to_string(p.ping_ms), 5) +
                      "  " + k.plain(p.name) + (p.bot ? "  bot" : ""),
                  n),
         p.bot                        ? LetterInk::faded
         : friends && friends(p.name) ? LetterInk::lit
                                      : ink});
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
  const std::string facts = picked == nullptr ? std::string() : facts_line(page, page.picked());
  float foot = 0;
  if (arranging)
    foot = s.foot(said, true, {"left/right move", "enter hide", "c done"});
  else if (page.filtering())
    foot = s.foot(said, true, {"left/right change", "v done"});
  else if (page.wants_text())
    foot = s.foot(said.empty() ? facts : said, !said.empty(), {"enter list", "esc clear"});
  else
    foot = s.foot(said.empty() ? facts : said, !said.empty(), list_keys(page, picked));

  const bool going = page.refreshing();
  std::string state = count_of(gn::server_list_answered(page.list()), "server");
  if (page.hidden() > 0) state += ", " + std::to_string(page.hidden()) + " hidden";
  if (going) state += ", asking";
  s.to_right(k.plain(state), s.right, y - k.pitch * 0.75f - k.h, LetterInk::label);
  buttons.push_back(
      {br::Press::find,
       s.search_box(page.search(), page.wants_text(), "player, map, mod, mode or ping:<60", s.left,
                    y, s.inner(), static_cast<double>(page.clock_us()) * 1e-6),
       {},
       -1});
  y = filter_line(s, page, y + k.pitch * 1.5f, buttons);

  const ListRoom room =
      s.room(y + k.pitch * 1.75f, foot - k.pitch * 0.75f, arranging || page.filtering());
  // While the filters are up the rows and their first one are the panel's: the list stands still.
  const int first = page.filtering() ? std::clamp(page.selected() - room.fits / 2, 0,
                                                  std::max(0, count - room.fits))
                                     : page.first_row(room.fits);
  const int last = std::min(count, first + room.fits);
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
    // A line between the favourites, the friends' servers, the recent ones and the rest.
    if (r > first &&
        page.group(rows[static_cast<size_t>(r)]) != page.group(rows[static_cast<size_t>(r - 1)]))
      list.rect({s.left, box.y, room.w, std::max(1.0f, k.pitch / 12)}, ui::hex(0xffffff, 0.25f));
    if (!arranging && !page.filtering()) cells.push_back(box);
    for (const PlacedColumn& c : columns) {
      const auto at = static_cast<size_t>(std::ranges::find(order, c.column) - order.begin());
      const std::string words = cut_text(lines[static_cast<size_t>(r - first)][at], c.n);
      s.put(figures(c.column) ? pad_left(words, c.n) : words, s.left + s.wide(c.at), y,
            on                                                        ? LetterInk::lit
            : page.stale(rows[static_cast<size_t>(r)]) || !e.answered ? LetterInk::faded
            : c.column == ServerColumn::name ||
                    (c.column == ServerColumn::players && gn::people(e.info) > 0)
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
    const std::array<std::string_view, 2> why =
        hid     ? std::array<std::string_view, 2>{"The words above say", "what hides them."}
        : going ? std::array<std::string_view, 2>{"On your network", "and on the internet."}
        : page.asks_masters() ? std::array<std::string_view, 2>{"None answered.", "R asks again."}
                              : std::array<std::string_view, 2>{"None on your network.",
                                                                "sb_masters names a list of them."};
    // On one line where it fits, else on two.
    const std::string both = k.plain(std::string(why[0]) + " " + std::string(why[1]));
    const float under = room.rows + 1.5f * k.pitch;
    if (both.size() <= room.chars) {
      s.put(both, s.left, under, LetterInk::label);
    } else {
      s.put(cut_text(k.plain(why[0]), room.chars), s.left, under, LetterInk::label);
      s.put(cut_text(k.plain(why[1]), room.chars), s.left, under + k.pitch, LetterInk::label);
    }
  }
  if (count > room.fits)
    s.to_right(k.plain(std::to_string(first + 1) + "-" + std::to_string(last) + " of " +
                       std::to_string(count)),
               s.left + room.w, room.range, LetterInk::faded);
  std::vector<ui::Rect> column_cells;
  if (arranging)
    s.columns_panel(room.panel, page.columns(), columns, column_cells);
  else if (page.filtering())
    filters_panel(s, room.panel, page, cells);
  else if (picked != nullptr && room.panel.h > 0)
    server_panel(
        s, room.panel, *picked, sheet,
        [&page](std::string_view name) { return page.is_friend(name); },
        page.preview.apart ? page.preview.apart(picked->info.map) : nullptr);
  page.take_sheet(std::move(cells), std::move(buttons),
                  count > 0 && !arranging && !page.filtering()
                      ? ui::Rect{s.left, room.top, room.w, k.pitch}
                      : ui::Rect{},
                  std::move(column_cells));
}

}  // namespace shooters_edge::menu
