// The list pages in the classic look (classic_pages.hpp): the frame they share, and JOIN A GAME
// laid out on it (servers_page.hpp).
//
// ge:summary Draws the classic list pages' frame, and JOIN A GAME in the game's glyph sheet
// ge:keywords menu classic server-browser list glyph-rows cursor footer draw_classic
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/classic_pages.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "shooters_edge/menu/servers_page.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
namespace gn = ge::net;

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// Text a server sent: the high-bit letters folded to plain ones, control bytes dropped.
std::string printable(const std::string& s) {
  std::string out;
  for (char ch : s) {
    auto c = static_cast<unsigned char>(ch & 0x7f);
    if (c >= 0x12 && c <= 0x1b) c = static_cast<unsigned char>('0' + (c - 0x12));
    if (c < 0x20 || c == 0x7f) continue;
    out += static_cast<char>(c);
  }
  return out;
}

// `s` right-aligned to end at glyph column `end` (classic px) on row y.
void text_right(const ClassicPen& pen, std::string_view s, float end, float y, bool alt) {
  pen.text(s, end - pen.art.glyph_width * static_cast<float>(s.size()), y, alt);
}

// The filters' keys as a line names them: `shared`, then `mark` and the game's ("1-3").
std::string filter_keys(const ServersPage& page, std::string_view shared, std::string_view mark) {
  std::string out(shared);
  const size_t n = std::min<size_t>(page.filters().size(), 9);
  if (n == 0) return out;
  out += mark;
  out += n == 1 ? "1" : "1-" + std::to_string(n);
  return out;
}

}  // namespace

std::string glyph_safe(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7f) c = '?';
  return out;
}

std::string fit_chars(std::string_view s, size_t n, bool left) {
  if (s.size() <= n) return std::string(s);
  if (n <= 2) return std::string(s.substr(0, n));
  if (left) return ".." + std::string(s.substr(s.size() - (n - 2)));
  return std::string(s.substr(0, n - 2)) + "..";
}

void two_rows(const ClassicPen& pen, std::string_view note, float x, float y, size_t n, bool alt) {
  const std::string s = glyph_safe(note);
  if (s.size() <= n) {
    pen.text(s, x, y, alt);
    return;
  }
  size_t cut = s.rfind(' ', n);
  if (cut == std::string::npos || cut < n / 2) cut = n;
  pen.text(s.substr(0, cut), x, y, alt);
  pen.text(fit_chars(s.substr(cut == n ? cut : cut + 1), n), x, y + 8, alt);
}

void classic_list_frame(const ClassicPen& pen, std::string_view page, std::string_view carved,
                        std::string_view words) {
  pen.dl.rect({0, 0, static_cast<float>(pen.dl.width()), static_cast<float>(pen.dl.height())},
              ui::hex(0x000000, 0.6f));
  for (const ClassicArt::Decor& d : pen.art.decor)
    if (d.page == page) pen.picture(pen.art.find(d.picture), d.x, d.y);
  classic_title(pen, {.page = page, .words = words, .carved = carved, .list = true});
}

void classic_cursor(const ClassicPen& pen, float y, double t) {
  pen.glyph(static_cast<uint8_t>(12 + (static_cast<int>(std::floor(t * 4)) & 1)), kListLeft, y);
}

// --- JOIN A GAME ---

void ServersPage::draw_classic(ui::DrawList& list, const ClassicArt& art, int width, int height,
                               double t) {
  std::vector<ui::Rect> cells;
  const gn::ServerList& found = this->list();
  const std::string sort = sort_words();
  const ClassicLayout l = classic_screen(art, width, height);
  const ClassicPen pen{list, art, l};
  classic_list_frame(pen, "servers", "", "SERVERS");
  const float x = kListLeft + 8;

  // The columns: the name, the map, players over slots and the ping; the sorted one's head lit.
  constexpr size_t kName = 12, kMap = 8;
  constexpr float kMapX = kListLeft + 8 + 8 * (kName + 1);
  constexpr float kPlayersEnd = kListRight - 8 * 4;
  const bool going = refreshing();
  pen.text("name", x, kListTop, !sort.starts_with("name"));
  pen.text("map", kMapX, kListTop, !sort.starts_with("map"));
  text_right(pen, "plyr", kPlayersEnd, kListTop, !sort.starts_with("players"));
  text_right(pen, "ms", kListRight, kListTop, !sort.starts_with("ping"));
  pen.glyph(29, x, kListTop + 8);
  for (int c = 1; c < kListChars - 1; c++)
    pen.glyph(30, x + 8 * static_cast<float>(c), kListTop + 8);
  pen.glyph(31, x + 8 * (kListChars - 1), kListTop + 8);

  constexpr float kRowsTop = kListTop + 18;
  constexpr int kFits = 13;
  const int n = static_cast<int>(rows().size());
  const int first = first_row(kFits);
  for (int r = first; r < n && r < first + kFits; r++) {
    const gn::ServerEntry& e = found.entries[static_cast<size_t>(rows()[static_cast<size_t>(r)])];
    const gn::ServerInfo& in = e.info;
    const float y = kRowsTop + 8 * static_cast<float>(r - first);
    cells.push_back(pen.at(kListLeft, y, kListRight - kListLeft, 8));
    if (r == selected()) classic_cursor(pen, y, t);
    const std::string name = (in.locked ? "*" : "") + glyph_safe(printable(in.name));
    pen.text(fit_chars(name, kName), x, y, rows_alt(art));
    pen.text(fit_chars(glyph_safe(printable(in.map)), kMap), kMapX, y, true);
    const bool full = in.max_players > 0 && in.players >= in.max_players;
    text_right(pen, std::to_string(in.players) + "/" + std::to_string(in.max_players), kPlayersEnd,
               y, !full);
    text_right(pen, latency_text(rows()[static_cast<size_t>(r)]), kListRight, y, rows_alt(art));
  }
  if (n == 0) {
    const float y = kRowsTop + 16;
    pen.text(hidden() > 0 ? "Every server filtered out."
             : going      ? "Looking for servers..."
                          : "No servers found.",
             x, y, false);
    two_rows(pen,
             hidden() > 0 && filters().empty() ? std::string("f, e, m and p change the filters")
             : hidden() > 0    ? filter_keys(*this, "f, e, m, p", " and ") + " change the filters"
             : going           ? "on the LAN and at the masters"
             : !asks_masters() ? "none on the LAN; name masters with sb_masters"
                               : "none on the LAN or at the masters; R asks again",
             x, y + 12, kListChars, true);
  }

  // The foot: how the refresh stands, the selected server's address and players, the keys.
  const int answered = gn::server_list_answered(found);
  const std::string state = std::to_string(answered) + (answered == 1 ? " server" : " servers") +
                            (hidden() > 0 ? ", " + std::to_string(hidden()) + " hidden" : "") +
                            (going ? ", refreshing" : "");
  text_right(pen, state, kListRight, kRowsTop + 8 * kFits + 2, true);
  constexpr float kNoteY = 168;
  const gn::ServerEntry* e =
      selected() < n ? &found.entries[static_cast<size_t>(rows()[static_cast<size_t>(selected())])]
                     : nullptr;
  const std::string said = note();
  if (!said.empty()) {
    two_rows(pen, said, kFootLeft, kNoteY, kFootChars, false);
  } else if (e != nullptr) {
    std::string facts = gn::to_string(e->address);
    if (!e->info.mode.empty()) facts += "  " + lower(printable(e->info.mode));
    pen.text(fit_chars(glyph_safe(facts), kFootChars), kFootLeft, kNoteY, true);
    std::string who;
    for (const gn::ServerPlayer& p : e->info.roster) {
      if (p.spectator) continue;
      if (!who.empty()) who += ", ";
      who += printable(p.name) + " " + std::to_string(p.frags);
    }
    pen.text(fit_chars(glyph_safe(who.empty() ? "nobody playing" : who), kFootChars), kFootLeft,
             kNoteY + 10, false);
  }
  pen.text("enter joins  " + filter_keys(*this, "f/e/m/p", "/") + " filters  esc back", kFootLeft,
           190, true);
  take_layout(std::move(cells), {});
}

}  // namespace shooters_edge::menu
