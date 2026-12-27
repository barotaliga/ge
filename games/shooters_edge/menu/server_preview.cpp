// A server's map and scores over the whole window (server_preview.hpp).
//
// ge:summary Lays a server's preview out: the map covering the window, the board, the words
// ge:keywords server-preview map-picture cover scoreboard modern-letters
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/server_preview.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/servers_letters.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
namespace gn = ge::net;

namespace {

// How the match stands, in the words of the list's columns.
std::string stands(const gn::ServerInfo& in) {
  std::string out;
  for (const std::string& part : {in.map, in.mode, in.state})
    if (!part.empty()) out += (out.empty() ? "" : "   ") + part;
  return out;
}

}  // namespace

void draw_server_preview(ui::DrawList& list, ServersPage& page, const LetterKit& k, int width,
                         int height) {
  const LetterSheet s(list, k, width, height);
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const std::vector<int>& rows = page.rows();
  page.take_sheet({}, {}, {}, {});
  if (page.selected() >= static_cast<int>(rows.size())) {
    s.behind_board(nullptr);
    return;
  }
  const int index = rows[static_cast<size_t>(page.selected())];
  const gn::ServerEntry& e = page.list().entries[static_cast<size_t>(index)];

  const ui::Image* map = page.preview.picture ? page.preview.picture(e.info.map) : nullptr;
  const float band = s.behind_board(map);

  const std::string name = e.info.name.empty() ? gn::to_string(e.address) : e.info.name;
  const size_t across = s.chars(s.inner());
  const float under = s.title(cut_text(k.plain(name), s.chars(s.inner() * k.w / k.title_h)));
  s.put(cut_text(k.plain(stands(e.info)), across), s.left, under, LetterInk::value);
  const int bots = e.info.bots;
  std::string on =
      std::to_string(gn::people(e.info)) + "/" + std::to_string(e.info.max_players) + " playing";
  if (bots > 0) on += ", " + std::to_string(bots) + (bots == 1 ? " bot" : " bots");
  on += "   ping " + page.latency_text(index);
  // An earlier visit's answer stands at once, scores and all, until the server's next one comes.
  const bool known = e.answered || page.stale(index);
  if (page.stale(index)) on += e.silent ? "   as last seen, no answer now" : "   as last seen";
  s.to_right(k.plain(on), s.right, under, LetterInk::label);
  // Who UP and DOWN stand on, for N; the game's board has no mark of its own for it.
  std::string who;
  if (const int at = page.preview_player(); at >= 0) {
    const std::string& name_of = e.info.roster[static_cast<size_t>(at)].name;
    who = name_of + (page.is_friend(name_of) ? " is a friend" : "");
  }
  const std::string said = page.said();
  const float foot = s.foot(
      said.empty() ? cut_text(gn::to_string(e.address) + "   " + who, across) : said, !said.empty(),
      {"enter join", "t spectate", "up/down player", "left/right server", "n friend",
       "space back"});

  // Not all the way across a wide window: few players' letters would be larger than in the game.
  const float room = w > h ? s.inner() * 0.75f : s.inner();
  const ui::Rect box{(w - room) / 2, band + k.pitch, room, foot - band - 2 * k.pitch};
  if (known && page.preview.board && page.preview.board(list, page.record(index), box)) return;
  // No board of the game's: the players in rows, or why there are none.
  const float wide = std::min(s.inner(), s.wide(44));
  std::vector<SheetLine> lines;
  if (known)
    lines = server_players(k, e.info, s.chars(wide - 2 * k.w),
                           [&page](std::string_view of) { return page.is_friend(of); });
  if (lines.empty())
    lines.push_back(
        {k.plain(known ? "Nobody is on it." : "No answer from it yet."), LetterInk::value});
  const size_t fits = static_cast<size_t>(std::max(1.0f, box.h / k.pitch - 1));
  lines.resize(std::min(lines.size(), fits));
  const float tall = (static_cast<float>(lines.size()) + 1) * k.pitch;
  const ui::Rect panel{(w - wide) / 2, box.y + (box.h - tall) / 2, wide, tall};
  list.rect(panel, ui::hex(0x000000, 0.6f));
  float y = panel.y + k.pitch / 2;
  for (const SheetLine& l : lines) {
    if (!l.words.empty()) s.put(l.words, panel.x + k.w, y, l.ink);
    y += k.pitch;
  }
}

LetterKit modern_letters(ui::DrawList& list, const ui::MenuStyle& style, int width, int height) {
  const float s = std::max(static_cast<float>(std::min(width, height)) / 720.0f, 0.75f);
  const ui::Font* bold =
      style.title_font != nullptr ? style.title_font : &ui::ui_font(ui::Weight::semibold);
  const ui::Font* small =
      style.small_font != nullptr ? style.small_font : &ui::ui_font(ui::Weight::medium);
  const float word = style.small_size * s, title = style.title_size * s;
  LetterKit k;
  k.w = small->advance("0", word), k.h = word, k.pitch = word * 1.5f, k.title_h = title;
  k.plain = [](std::string_view text) {
    std::string out = ge::classic::plain_text(text);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
  };
  k.text = [&list, &style, small, word, cell = k.w](std::string_view text, float x, float y,
                                                    LetterInk ink) {
    const ui::Color c = ink == LetterInk::lit     ? style.accent_hi
                        : ink == LetterInk::value ? style.text
                                                  : style.text_dim;
    // Each run of words at its letter's place, so rows of figures stand in columns.
    for (size_t at = text.find_first_not_of(' '); at < text.size();) {
      const size_t gap = std::min(text.find("  ", at), text.size());
      const std::string_view run = text.substr(at, gap - at);
      list.text(*small, word, x + cell * static_cast<float>(at), y + word * 0.85f, run, c);
      at = std::min(text.find_first_not_of(' ', gap), text.size());
    }
  };
  k.title = [&list, &style, bold, title](std::string_view text, float x, float y) {
    list.text(*bold, title, x, y + title * 0.85f, text, style.text, ui::Align::left,
              style.tracking);
  };
  // The bar is faint: the row on it is written in the bright accent.
  k.mark = [&list, bar = style.accent](const ui::Rect& row, float) {
    list.rect(row, ui::with_alpha(bar, bar.a * 0.3f));
  };
  return k;
}

}  // namespace shooters_edge::menu
