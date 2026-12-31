// The letters Return to Castle Wolfenstein's menu look lends the engine's own pages
// (games/rtcw/menu/rtcw_sheet.hpp `rtcw_page_letters`, ui/list_page.hpp), as DEMOS is drawn with
// them: a text is as wide as it is drawn, no words leave the window or stand over others at any
// shape, and what a player's name holds beside letters is left out; BACK and PLAY stand in the
// foot's corners.
//
// ge:summary Tests Wolfenstein's menu letters on the engine's list page: widths, shapes, names
// ge:keywords test rtcw rtcw_page_letters page-letters demos list-page own-look proportional
// ge:skill ui testing
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_sheet.hpp"
#include "ui/list_page.hpp"

namespace {

namespace menu = shooters_edge::menu;
namespace ui = ge::ui;
using ge::gen3::MenuPiece;

// Letters of different widths, a narrow i and a wide M among them.
ge::gen3::MenuFonts letters() {
  ge::gen3::MenuFonts f;
  for (ge::gen3::MenuFontSheet* sheet : {&f.normal, &f.small, &f.big}) {
    sheet->scale = 1;
    for (ge::gen3::MenuGlyph& g : sheet->glyphs) g.height = g.top = g.advance = g.w = g.h = 23;
    sheet->glyphs['i'].advance = sheet->glyphs['i'].w = 9;
    sheet->glyphs['M'].advance = sheet->glyphs['M'].w = 37;
  }
  return f;
}

struct Lent {
  ge::gen3::MenuFonts fonts = letters();
  std::vector<MenuPiece> pieces;
  menu::OwnLookFrame frame{.width = 1280, .height = 720};
  ui::DrawList list;

  ui::PageLetters take() {
    pieces.clear();
    return menu::rtcw_page_letters(fonts, frame, [&](const MenuPiece& p) { pieces.push_back(p); });
  }

  ui::PageBoxes draw() {
    const ui::PageLetters l = take();
    ui::ListPage p;
    p.frame = {0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)};
    p.title = "DEMOS";
    p.standing = {"20 demos"};
    p.hint = "map, player, side, score or date";
    p.columns = {{.id = "date", .head = "Date", .goes = 1},
                 {.id = "who", .head = "Who", .rests = true},
                 {.id = "score", .head = "Score", .right = true}};
    p.rows = 20;
    p.row = [](size_t i) {
      return ui::PageRow{.cells = {"2024-01-21", "^1Mimmi^7 vs MMMMMMMMMMMM", std::to_string(i)}};
    };
    p.side = [](ui::PagePen& pen, const ui::Rect& box) {
      pen.lines(box, {{.left = "Allies", .right = "2"}, {.left = "Mimmi", .right = "12"}});
    };
    p.keys = {"ENTER PLAY", "SPACE SCORES", "ESC BACK"};
    p.check = true;
    return ui::draw_list_page(list, l, p);
  }

  const MenuPiece* said(std::string_view words) const {
    const auto at = std::ranges::find_if(
        pieces, [&](const MenuPiece& p) { return p.text.text.find(words) != std::string::npos; });
    return at == pieces.end() ? nullptr : &*at;
  }
};

}  // namespace

TEST(a_text_is_as_wide_as_it_is_drawn) {
  Lent d;
  const float px = menu::rtcw_sheet_scale(d.frame);
  const ui::PageLetters l = d.take();
  for (const std::string_view text : {"i", "M", "0", "Mimmi vs MiM", "2024-01-21"}) {
    l.words(d.list, {30, 40}, text, ui::LetterRole::value);
    std::vector<ge::gen3::MenuLetter> drawn;
    ge::gen3::menu_letters(d.fonts, d.pieces.back().text, drawn);
    const float end = (drawn.back().rect.x + drawn.back().rect.w) * px;
    CHECK(std::abs(30 + l.width(text) - end) < 0.1f * px);
  }
  CHECK(l.width("iii") < l.width("MMM"));
}

TEST(the_page_fits_the_window_at_any_shape) {
  Lent d;
  for (const auto& [wide, high] :
       {std::pair{1280, 720}, {640, 480}, {390, 844}, {844, 390}, {3440, 1440}}) {
    d.frame.width = wide, d.frame.height = high;
    const ui::PageBoxes at = d.draw();
    CHECK(at.faults.empty());
    CHECK(at.rows.size() >= 5);
    CHECK(d.said("DEMOS") != nullptr && d.said("Date") != nullptr);
  }
}

TEST(a_names_colour_marks_are_left_out) {
  Lent d;
  d.draw();
  CHECK(d.said("Mimmi vs") != nullptr && d.said("^1") == nullptr);
}

TEST(titles_and_heads_are_told_in_the_language_picked) {
  shooters_edge::hud::rtcw_language_files([] {
    return ge::gen3::ScriptOpen([](const std::string& path, std::string& text) {
      text = R"({ english "Score" german "Punktzahl" } { english "Demos" german "AUFNAHMEN" })";
      return path == "scripts/translation.cfg";
    });
  });
  shooters_edge::hud::rtcw_language_is(shooters_edge::hud::kRtcwGerman);
  Lent d;
  CHECK(d.draw().faults.empty());
  CHECK(d.said("Punktzahl") != nullptr && d.said("AUFNAHMEN") != nullptr);
  CHECK(d.said("Score") == nullptr && d.said("DEMOS") == nullptr && d.said("Who") != nullptr);
  shooters_edge::hud::rtcw_language_is(shooters_edge::hud::kRtcwEnglish);
}

TEST(back_and_play_stand_in_the_foots_corners_clear_of_the_keys) {
  menu::RtcwLookArt art;
  art.fonts = letters();
  art.book.materials = &art.materials;
  art.book.open = [](const std::string&) { return std::optional<ui::Image>(); };
  ui::DrawList list;
  menu::LentCorners corners{.plays = true, .back = {}, .play = {}};
  menu::OwnLookFrame frame{.width = 1280, .height = 720};
  const ui::PageLetters bare = menu::rtcw_look().letters(&art, list, frame);
  CHECK(bare.corner_left == 0 && bare.corner_high == 0);
  frame.corners = &corners;
  const ui::PageLetters lent = menu::rtcw_look().letters(&art, list, frame);
  CHECK(corners.back.w > 0 && corners.back.x >= 0 && corners.back.right() < corners.play.x);
  CHECK(corners.play.right() <= 1280 && corners.play.bottom() <= 720);
  CHECK(lent.corner_left == corners.back.w && lent.corner_right == corners.play.w);
  CHECK(lent.corner_high >= 720 - corners.back.y);
  corners = {};
  menu::rtcw_look().letters(&art, list, frame);
  CHECK(corners.back.w > 0 && corners.play.w == 0);  // nothing to play: no PLAY
}
