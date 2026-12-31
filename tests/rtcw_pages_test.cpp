// Return to Castle Wolfenstein's pages (rtcw_pages.hpp): small pages of our own read and run: the
// notebook turned, papers and books opened by the player's events, the briefing closed.
//
// ge:summary Tests: Return to Castle Wolfenstein's notebook, papers, books and briefing run
// ge:keywords rtcw menu pages rtcw_pages notebook briefing clipboard showpage test
// ge:skill ui testing
#include "shooters_edge/games/rtcw/menu/rtcw_pages.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/keys.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"

namespace gn = ge::gen3;
namespace menu = shooters_edge::menu;
namespace server = shooters_edge::server;
using menu::RtcwPage;

namespace {

constexpr const char* kList = "{ loadMenu { \"ui/all.menu\" } }";
constexpr const char* kPages = R"({
  menuDef { name "ingame" visible 1 rect 0 0 640 480
    itemDef { name a type 1 rect 10 10 50 20 visible 1 text "a" action { uiScript leave } } }
  menuDef { name "notebook" visible 0 rect 0 0 640 480
    onOpen { hide "page*"; hide report; showpage 0 }
    itemDef { name next type 1 rect 500 400 50 50 visible 1 style 1 action { showpage 1 } }
    itemDef { name last type 1 rect 400 400 50 50 visible 1 style 1 action { showpage 999 } }
    itemDef { name cover rect 0 0 9 9 visible 0 decoration text "cover" }
    itemDef { name page1 rect 0 0 9 9 visible 0 decoration text "one" }
    itemDef { name page2 rect 0 0 9 9 visible 0 decoration text "two" }
    itemDef { name page4 rect 0 0 9 9 visible 0 decoration text "four" } }
  menuDef { name "clipboard" visible 0 rect 100 100 300 300 outOfBoundsClick
    onOpen { hide "clip_*"; clipboard }
    itemDef { name clip_a group clip_a rect 0 0 9 9 visible 0 decoration text "paper a" }
    itemDef { name clip_b group clip_b rect 0 0 9 9 visible 0 decoration text "paper b" } }
  menuDef { name "hbook2" visible 0 rect 0 0 640 480
    itemDef { name t rect 0 0 9 9 visible 1 decoration text "a book" } }
  menuDef { name "briefing" visible 1 rect 0 0 640 480
    itemDef { name back rect 0 0 640 480 style 3 ownerdraw 260 visible 1 decoration }
    itemDef { name one rect 10 40 200 20 text "off to the first" textscale 0.3 visible 1
      cvarTest "mapname" showCvar { "first" } decoration }
  }
  menuDef { name "pregame" visible 1 fullscreen 1 rect 0 0 640 480
    itemDef { rect 0 0 640 480 style 3 ownerdraw 260 visible 1 decoration }
    itemDef { name go type 1 rect 500 400 50 50 visible 1 style 1
              action { uiScript playerstart } } }
})";

struct Campaign {
  std::string map = "first";
  int32_t begun = 0;
  std::vector<std::string> asked;
  menu::RtcwPages pages;
  bool read = false;
  Campaign() : pages(host()) {
    read = pages.read(
        [](const std::string& path, std::string& out) {
          out = path == menu::kRtcwIngamePages ? kList : kPages;
          return path == menu::kRtcwIngamePages || path == "ui/all.menu";
        },
        menu::kRtcwIngamePages, nullptr);
  }
  menu::RtcwPagesHost host() {
    menu::RtcwPagesHost h;
    h.frame.setting = [this](std::string_view n) { return n == "mapname" ? map : ""; };
    h.begin = [this] { ++begun; };
    h.has_picture = [](const std::string& n) { return n == "levelshots/first.tga"; };
    h.asked = [this](const std::string& w, gn::MenuArgs&) {
      asked.push_back(w);
      return true;
    };
    return h;
  }
  std::vector<gn::MenuPiece> pieces() {
    std::vector<gn::MenuPiece> out;
    pages.draw(out);
    return out;
  }
  // Whether an item with these words shows.
  bool says(const std::string& words) {
    const std::vector<gn::MenuPiece> all = pieces();
    return std::any_of(all.begin(), all.end(), [&](const gn::MenuPiece& p) {
      return p.kind == gn::MenuPieceKind::text && p.text.text == words;
    });
  }
  void click(float x, float y) {
    pages.pointer(x, y);
    pages.key(gn::kKeyyMouse1, true);
    pages.key(gn::kKeyyMouse1, false);
  }
};

}  // namespace

TEST(rtcw_pages_turn_round_the_held_ones) {
  struct Case {
    uint32_t held;
    int32_t at, turn, want;
  };
  const Case cases[] = {
      {0b001011, 1, 1, 2},      // the next one
      {0b001011, 2, 1, 4},      // over one not held
      {0b001011, 4, 1, 1},      // round the end
      {0b001011, 1, -1, 4},     // and back
      {0b000100, 3, 1, 3},      // the only one
      {0, 0, 1, 0},             // none held
      {0, 0, 0, 0},             // opened with none: the cover
      {0b000010, 0, 0, 2},      // opened at the cover with one: that one
      {0b000011, 2, 0, 2},      // opened where it was left
      {0b010011, 1, 999, 5},    // the last
      {0b010011, 5, -999, 0},   // the cover
      {0b000011, 1, 503, 503},  // a report
      {0b000011, 503, 1, 1},
      {0b000011, 503, -1, 2},
  };
  for (const Case& c : cases) CHECK(menu::rtcw_turn_page(c.held, c.at, c.turn) == c.want);
}

TEST(rtcw_pages_none_is_open_when_read) {
  Campaign c;
  CHECK(c.read);
  CHECK(!c.pages.up());
  CHECK(c.pages.showing() == RtcwPage::none);
  CHECK(c.pieces().empty());
}

TEST(rtcw_pages_notebook_opens_turns_and_closes) {
  Campaign c;
  menu::rtcw_notebook_begin(c.pages.notebook);
  CHECK(c.pages.told(server::kRtcwSpEventGivePage, 0b1000, ""));
  CHECK(c.pages.notebook.held == 0b1011U);
  CHECK(c.pages.notebook.news == 1);
  CHECK(!c.pages.up());
  CHECK(c.pages.open_notebook());
  CHECK(c.pages.notebook.news == 0);
  CHECK(c.pages.holds_the_world());
  CHECK(c.says("one"));
  c.click(525, 425);
  CHECK(c.says("two"));
  CHECK(!c.says("one"));
  c.click(425, 425);
  CHECK(c.says("four"));
  c.pages.key('n', true, true);
  CHECK(!c.pages.up());
  CHECK(c.pages.open_notebook());
  CHECK(c.says("four"));  // where it was left
  c.pages.key(gn::kKeyyEscape, true);
  CHECK(!c.pages.up());
}

TEST(rtcw_pages_paper_shows_the_one_found_and_any_key_closes) {
  Campaign c;
  CHECK(c.pages.told(server::kRtcwSpEventPopup, 3, "clip_b"));
  CHECK(c.pages.showing() == RtcwPage::paper);
  CHECK(c.says("paper b"));
  CHECK(!c.says("paper a"));
  c.pages.key('w', false);  // let go of as it opened
  CHECK(c.pages.up());
  c.pages.key('w', true);
  CHECK(!c.pages.up());
  c.pages.told(server::kRtcwSpEventPopup, 1, "clip_a");
  CHECK(c.says("paper a"));
  CHECK(!c.says("paper b"));
}

TEST(rtcw_pages_book_is_read_while_the_game_goes_on) {
  Campaign c;
  CHECK(c.pages.told(server::kRtcwSpEventBook, 2, ""));
  CHECK(c.says("a book"));
  CHECK(!c.pages.holds_the_world());
  CHECK(c.pages.told(server::kRtcwSpEventBook, 7, ""));  // the packs hold none: it stays
  CHECK(c.says("a book"));
  CHECK(!c.pages.told(server::kRtcwSpEventSound, 2, ""));
}

TEST(rtcw_pages_briefing_waits_for_its_button) {
  Campaign c;
  CHECK(c.pages.open_briefing());
  c.pages.pointer(525, 425);
  c.pages.key(gn::kKeyyEnter, true);
  c.pages.key(gn::kKeyyEscape, true);
  CHECK(c.pages.up());
  CHECK(c.begun == 0);
  c.click(20, 20);
  CHECK(c.pages.up());
  c.click(525, 425);
  CHECK(!c.pages.up());
  CHECK(c.begun == 1);
}

TEST(rtcw_pages_level_picture_or_the_unknown_one) {
  Campaign c;
  c.pages.open_briefing();
  const auto behind = [&] {
    for (const gn::MenuPiece& p : c.pieces())
      if (p.kind == gn::MenuPieceKind::picture) return p.picture;
    return std::string();
  };
  CHECK(behind() == "levelshots/first.tga");
  c.map = "other";
  CHECK(behind() == "menu/art/unknownmap");
}

TEST(rtcw_pages_a_level_loads_behind_its_briefing) {
  Campaign p;
  p.map = "first";
  std::vector<gn::MenuPiece> out;
  CHECK(p.pages.draw_loading(out));
  CHECK(p.pages.showing() == menu::RtcwPage::none);
  CHECK(
      std::ranges::any_of(out, [](const auto& q) { return q.picture == "levelshots/first.tga"; }));
  const auto told = [&] {
    return std::ranges::any_of(out,
                               [](const auto& q) { return q.text.text == "off to the first"; });
  };
  CHECK(told());
  out.clear();
  p.map = "other";
  CHECK(p.pages.draw_loading(out) && !told());
}

TEST(rtcw_pages_other_words_are_the_games) {
  Campaign c;
  CHECK(c.pages.open_menu("INGAME"));
  c.click(20, 20);
  CHECK(c.asked == std::vector<std::string>{"leave"});
  CHECK(c.pages.up());
  CHECK(!c.pages.open_menu("nothing"));
  CHECK(c.pages.up());
}
