// DEMOS in Return to Castle Wolfenstein's look (rtcw/menu/rtcw_look.hpp): what its boxes do when
// pressed, that no two of them meet, the whole window used at any shape, the columns arranged, the
// scores beside the list and alone, and the folders.
//
// ge:summary Tests DEMOS in Wolfenstein's look: its boxes, the columns, the scores, the folders
// ge:keywords test rtcw rtcw_look_demos demos demo-browser search folders scoreboard own-look
// ge:skill ui replay testing
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"

namespace {

namespace menu = shooters_edge::menu;
namespace gr = ge::replay;

ge::gen3::MenuFonts letters() {
  ge::gen3::MenuFonts f;
  for (ge::gen3::MenuFontSheet* sheet : {&f.normal, &f.small, &f.big}) {
    sheet->scale = 1;
    for (ge::gen3::MenuGlyph& g : sheet->glyphs) g.height = g.top = g.advance = g.w = g.h = 20;
  }
  return f;
}

// Twenty matches, the newest first in the list: "m20" down to "m1".
struct Demos {
  ge::console::Console con;
  menu::DemosPage page;
  ge::gen3::MenuFonts fonts = letters();
  menu::RtcwDemosLook laid;
  menu::OwnLookFrame frame{.width = 1280, .height = 720};

  Demos() {
    page.add_cvars(con);
    std::vector<gr::RecordingFacts> rows;
    for (int k = 1; k <= 20; ++k) {
      gr::RecordingFacts f;
      f.name = f.path = "demos/m" + std::to_string(k) + ".dm_60";
      f.start_s = 1704110400 + 86400 * k;
      f.map = "mp_beach", f.mode = "objective", f.teamplay = true;
      f.teams = {{"Allies", 2}, {"Axis", 1}};
      f.players = {{.name = "Hans", .team = "Axis", .score = 30},
                   {.name = "Joe", .team = "Allies", .score = 12},
                   {.name = "Eve", .team = {}, .spectator = true}};
      f.read = gr::ReadState::ok;
      rows.push_back(std::move(f));
    }
    page.set_packed(std::move(rows));
    page.open();
    draw();
  }

  void draw() {
    laid = menu::rtcw_look_demos(page, fonts, frame);
    CHECK(laid.problems.empty());
    const float wide = static_cast<float>(frame.width) / laid.scale;
    const float high = static_cast<float>(frame.height) / laid.scale;
    for (const menu::DemosButton& b : laid.buttons)
      CHECK(b.box.x >= 0 && b.box.x + b.box.w <= wide && b.box.y + b.box.h <= high);
    page.set_boxes(laid.rows, laid.buttons, {});
    for (size_t a = 0; a < laid.buttons.size(); ++a)
      for (size_t b = a + 1; b < laid.buttons.size(); ++b) {
        const ge::ui::Rect &l = laid.buttons[a].box, &r = laid.buttons[b].box;
        CHECK(l.x + l.w <= r.x || r.x + r.w <= l.x || l.y + l.h <= r.y || r.y + r.h <= l.y);
      }
  }

  menu::DemosAction click(const ge::ui::Rect& box) {
    ge::ui::MenuInput in;
    in.pointer_x = box.x + box.w / 2, in.pointer_y = box.y + box.h / 2;
    in.pointer_moved = in.click = true;
    const menu::DemosAction did = page.input(in);
    draw();
    return did;
  }
  menu::DemosAction click(menu::DemosPress what) {
    const auto at = std::ranges::find(laid.buttons, what, &menu::DemosButton::press);
    CHECK(at != laid.buttons.end());
    return at == laid.buttons.end() ? menu::DemosAction::none : click(at->box);
  }
  const ge::gen3::MenuPiece* said(std::string_view words) const {
    const auto at = std::ranges::find_if(
        laid.pieces, [&](const ge::gen3::MenuPiece& p) { return p.text.text == words; });
    return at == laid.pieces.end() ? nullptr : &*at;
  }
};

}  // namespace

TEST(a_row_is_picked_then_played_and_the_corners_work) {
  Demos d;
  CHECK(d.laid.rows.size() == 20);  // the window is high enough for all of them
  CHECK(d.click(d.laid.rows[2]) == menu::DemosAction::none);
  CHECK(d.page.selection()->name == "demos/m18.dm_60");
  CHECK(d.click(d.laid.rows[2]) == menu::DemosAction::play);
  CHECK(d.page.chosen() == "demos/m18.dm_60");
  CHECK(d.click(menu::DemosPress::play) == menu::DemosAction::play);
  CHECK(d.click(menu::DemosPress::back) == menu::DemosAction::leave);
}

TEST(the_window_is_used_at_any_shape) {
  Demos d;
  // Beside the list where the window is wide, under it where it is narrow.
  const auto board = [&] {
    return std::ranges::find(d.laid.buttons, menu::DemosPress::board, &menu::DemosButton::press)
        ->box;
  };
  CHECK(board().x > d.laid.rows[0].x + d.laid.rows[0].w);
  d.frame = {.width = 390, .height = 844};
  d.draw();
  CHECK(d.laid.rows.size() >= 8 && board().y > d.laid.rows.back().y);
  d.frame = {.width = 640, .height = 480};
  d.draw();
  CHECK(d.laid.rows.size() >= 18);
}

TEST(the_columns_stand_as_the_player_arranged_them) {
  Demos d;
  const auto before = [&](std::string_view a, std::string_view b) {
    const auto *l = d.said(a), *r = d.said(b);
    return l != nullptr && r != nullptr && l->text.x < r->text.x;
  };
  CHECK(before("Date", "Who") && before("Who", "Map Name") && before("Who", "Type"));
  CHECK(d.click(menu::DemosPress::columns) == menu::DemosAction::into && d.page.columns().up());
  CHECK(d.laid.rows.size() == menu::kDemosColumns && d.said("Columns") != nullptr);
  const auto map = std::ranges::find(d.page.columns().rows(), int{menu::DemosColumn::map},
                                     &menu::ListColumnRow::column);
  auto at = static_cast<size_t>(map - d.page.columns().rows().begin());
  d.click(d.laid.rows[at]);
  ge::ui::MenuInput left;
  left.left = true;
  for (; at > 1; --at) d.page.input(left);
  d.draw();
  CHECK(before("Map Name", "Who"));
  d.click(d.laid.rows[0]);
  d.click(d.laid.rows[0]);  // the date, hidden
  CHECK(d.said("hidden") != nullptr && d.said("2024-01-21") == nullptr);
  ge::ui::MenuInput back;
  back.back = true;
  d.page.input(back);
  d.draw();
  CHECK(!d.page.columns().up() && d.laid.rows.size() == 20 && d.said("Date") == nullptr);
}

TEST(the_scores_stand_beside_the_list_and_come_up_alone) {
  Demos d;
  const auto over = [&](std::string_view a, std::string_view b) {
    const auto *t = d.said(a), *u = d.said(b);
    return t != nullptr && u != nullptr && t->text.y < u->text.y;
  };
  CHECK(over("Allies", "Joe") && over("Joe", "Axis") && over("Axis", "Hans") &&
        over("Hans", "Eve"));
  CHECK(d.said("watching") != nullptr);
  CHECK(d.click(menu::DemosPress::board) == menu::DemosAction::into && d.page.board_up());
  const auto left_of = [&](std::string_view a, std::string_view b) {
    const auto *l = d.said(a), *r = d.said(b);
    return l != nullptr && r != nullptr && l->text.x + 100 < r->text.x;
  };
  CHECK(left_of("Allies", "Axis") && left_of("Joe", "Hans"));
  CHECK(d.said("Eve") != nullptr && d.said("watching") != nullptr);
  CHECK(d.laid.buttons.empty());
}

TEST(a_video_is_offered_and_then_shown) {
  Demos d;
  std::string file;
  d.page.set_videos({.words = [](const std::string&) { return std::string("no video yet"); },
                     .saved = [&](const std::string&) { return file; }});
  const auto offers = [&](std::string_view key) {
    d.page.input({});
    d.draw();
    return std::ranges::any_of(d.laid.pieces, [&](const ge::gen3::MenuPiece& p) {
      return p.text.text.find(key) != std::string::npos;
    });
  };
  CHECK(offers("V video") && !offers("E shows it") && offers("no video yet"));
  file = "m20.mkv";
  CHECK(offers("V video") && offers("E shows it"));
}

TEST(what_is_typed_is_searched_for) {
  Demos d;
  d.click(menu::DemosPress::search);
  CHECK(d.page.wants_text());
  ge::ui::MenuInput in;
  in.typed = "nowhere";
  d.page.input(in);
  d.draw();
  CHECK(d.laid.rows.empty());
  CHECK(d.said("No demo matches.") != nullptr);
  CHECK(d.said("nowhere_") != nullptr);  // the place typed at
}

TEST(the_folders_stand_in_the_same_window) {
  Demos d;
  d.page.set_own_folder("/games/main");
  d.click(menu::DemosPress::folders);
  CHECK(d.page.in_folders());
  CHECK(d.laid.rows.size() == d.page.folders().size());
  CHECK(d.said("ENTER adds a folder") != nullptr);
}
