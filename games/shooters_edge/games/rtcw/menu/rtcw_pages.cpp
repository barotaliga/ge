// The campaign's pages run: rtcw_pages.hpp.
//
// ge:summary Return to Castle Wolfenstein's pages: opened, turned, closed, and their own words
// ge:keywords rtcw menu pages rtcw_pages notebook briefing clipboard showpage levelshot
// ge:skill ui gen3
// ge:test tests/rtcw_pages_test.cpp
#include "shooters_edge/games/rtcw/menu/rtcw_pages.hpp"

#include <algorithm>
#include <utility>

#include "gen3/keys.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"

namespace shooters_edge::menu {

namespace gn = ge::gen3;

namespace {

constexpr int32_t kNotebookPages = 6;
constexpr int32_t kTurnLast = 999, kFirstReport = 501;
constexpr int32_t kLevelPicture = 260;  // the number of what the game draws behind a briefing
constexpr int32_t kEventClose = 139;
constexpr uint32_t kFirstPages = 0b11;
constexpr const char* kNoPicture = "menu/art/unknownmap";

bool is_held(uint32_t held, int32_t page) { return (held >> (page - 1) & 1U) != 0; }

// The held page after `at`, or before it, round the book; `at` when no other is held.
int32_t held_beside(uint32_t held, int32_t at, bool forward) {
  // Off the numbered pages, the book is entered from the end one is walking away from.
  int32_t page = at;
  if (page < 1 || page > kNotebookPages) page = forward ? kNotebookPages : 1;
  for (int32_t tried = 0; tried < kNotebookPages; ++tried) {
    page += forward ? 1 : -1;
    if (page > kNotebookPages) page = 1;
    if (page < 1) page = kNotebookPages;
    if (is_held(held, page)) return page;
  }
  return at;
}

gn::MenuWords words_of(const gn::ScriptOpen& open) {
  gn::MenuWords words = gn::later_menu_words(open);
  words.menu.push_back({"onROQDone", "{", {}});
  words.item.push_back({"textsavegame", "", {}});
  return words;
}

}  // namespace

void rtcw_notebook_begin(RtcwNotebook& book) {
  book.held = kFirstPages;
  book.at = 0;
}

int32_t rtcw_turn_page(uint32_t held, int32_t at, int32_t turn) {
  if (turn == kTurnLast) return held_beside(held, 0, false);
  if (turn == -kTurnLast) return 0;
  if (turn >= kFirstReport) return turn;
  if (turn == 0) return at != 0 ? at : held_beside(held, 0, true);
  return held_beside(held, at, turn > 0);
}

RtcwPages::RtcwPages(RtcwPagesHost host)
    : begin_(std::move(host.begin)),
      has_picture_(std::move(host.has_picture)),
      asked_(std::move(host.asked)),
      frame_(std::move(host.frame)),
      stage_(
          set_, frame_, host_of(std::move(host.menus)),
          {.star_names = true, .side_steps = true, .middle_enters = true, .outside_keeps = true}) {
  frame_.fonts = &fonts_;
  frame_.globals = &set_.globals;
}

gn::MenuHost RtcwPages::host_of(gn::MenuHost menus) {
  menus.word = [this](const std::string& w, gn::MenuArgs& args, gn::MenuSpot from) {
    return word(w, args, from);
  };
  return menus;
}

bool RtcwPages::read(const gn::ScriptOpen& open, const std::string& list, std::string* why) {
  set_ = {};
  fonts_ = {};
  gn::read_menu_list(list, open, words_of(open), set_);
  gn::open_menu_fonts(set_.globals, open, fonts_);
  if (why != nullptr && !set_.faults.empty()) *why = set_.faults.front();
  // The files write a page visible that is only laid out: none is open yet.
  for (gn::Menu& menu : set_.menus) menu.visible = false;
  stage_.reset();
  page_ = RtcwPage::none;
  return std::any_of(set_.menus.begin(), set_.menus.end(),
                     [](const gn::Menu& m) { return !m.items.empty(); });
}

bool RtcwPages::open(std::string_view name, RtcwPage page) {
  if (gn::find_menu(set_, name) == nullptr) return false;
  stage_.close_all();
  page_ = page;
  return stage_.open(name);
}

bool RtcwPages::open_menu(std::string_view name) { return open(name, RtcwPage::menu); }
bool RtcwPages::open_briefing() { return open("pregame", RtcwPage::briefing); }

bool RtcwPages::open_notebook() {
  if (!open("notebook", RtcwPage::notebook)) return false;
  notebook.news = 0;
  return true;
}

bool RtcwPages::open_book(int32_t number) {
  return open("hbook" + std::to_string(number), RtcwPage::book);
}

bool RtcwPages::open_paper(std::string_view name) {
  notebook.paper = name;
  return open("clipboard", RtcwPage::paper);
}

void RtcwPages::close() {
  stage_.close_all();
  page_ = RtcwPage::none;
}

bool RtcwPages::told(int32_t event, int32_t parameter, std::string_view text) {
  if (event == server::kRtcwSpEventPopup) {
    open_paper(text);
  } else if (event == server::kRtcwSpEventBook) {
    open_book(parameter);
  } else if (event == server::kRtcwSpEventGivePage) {
    notebook.held |= static_cast<uint32_t>(parameter);
    notebook.news = 1;
  } else if (event == kEventClose) {
    close();
  } else {
    return false;
  }
  return true;
}

void RtcwPages::turn(size_t menu, int32_t by) {
  notebook.at = rtcw_turn_page(notebook.held, notebook.at, by);
  stage_.show_items(menu, "cover", notebook.at == 0);
  for (int32_t page = 1; page <= kNotebookPages; ++page)
    stage_.show_items(menu, "page" + std::to_string(page), false);
  if (notebook.at != 0) stage_.show_items(menu, "page" + std::to_string(notebook.at), true);
}

bool RtcwPages::word(const std::string& word, gn::MenuArgs& args, gn::MenuSpot from) {
  if (gn::same_text(word, "clipboard")) {
    if (!notebook.paper.empty()) stage_.show_items(from.menu, notebook.paper, true);
    return true;
  }
  if (gn::same_text(word, "showpage")) {
    int32_t by = 0;
    if (args.whole(by)) turn(from.menu, by);
    return true;
  }
  std::string ask;
  if (!gn::same_text(word, "uiscript") || !args.text(ask)) return false;
  if (!gn::same_text(ask, "playerstart")) return asked_ && asked_(ask, args);
  close();
  if (begin_) begin_();
  return true;
}

void RtcwPages::pointer(float x, float y) { stage_.pointer(x, y); }

void RtcwPages::key(int32_t key, bool down, bool book_key) {
  const RtcwPage page = showing();
  if (page == RtcwPage::briefing && key != gn::kKeyyMouse1) return;
  const bool closes =
      key == gn::kKeyyEscape || page == RtcwPage::paper || (page == RtcwPage::notebook && book_key);
  if (closes && !stage_.any_full_screen()) {
    if (down) close();
    return;
  }
  stage_.key(key, down);
}

void RtcwPages::advance(int32_t now_ms) {
  frame_.time_ms = now_ms;
  stage_.advance();
}

void RtcwPages::draw(std::vector<gn::MenuPiece>& out) const {
  const size_t first = out.size();
  stage_.draw(out);
  picture_of_level(out, first);
}

bool RtcwPages::draw_loading(std::vector<gn::MenuPiece>& out) const {
  const auto page = std::ranges::find_if(
      set_.menus, [](const gn::Menu& m) { return gn::same_text(m.name, "briefing"); });
  if (page == set_.menus.end()) return false;
  gn::Menu shown = *page;
  shown.visible = true;
  const size_t first = out.size();
  gn::draw_menu(shown, frame_, {}, out);
  picture_of_level(out, first);
  return true;
}

// What the game itself draws of a page: the picture of the level.
void RtcwPages::picture_of_level(std::vector<gn::MenuPiece>& out, size_t first) const {
  for (size_t i = first; i < out.size(); ++i) {
    gn::MenuPiece& piece = out[i];
    if (piece.kind != gn::MenuPieceKind::owner || piece.item == nullptr ||
        piece.item->owner != kLevelPicture)
      continue;
    const std::string map = frame_.setting ? frame_.setting("mapname") : std::string();
    const std::string name = "levelshots/" + map + ".tga";
    const bool known = !map.empty() && (!has_picture_ || has_picture_(name));
    piece.kind = gn::MenuPieceKind::picture;
    piece.picture = known ? name : kNoPicture;
    piece.colour = {1, 1, 1, 1};
  }
}

}  // namespace shooters_edge::menu
