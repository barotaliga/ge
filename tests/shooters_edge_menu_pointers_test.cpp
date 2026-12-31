// The mouse pointers a game's menus offer (menu/pointers.hpp): cut and turned about, picked by
// `m_pointer`, named on its row, held at the system's arrow in classic mode, and read with the
// menu's pictures.
//
// ge:summary Tests the games' mouse pointers: the cuts, m_pointer's choice, its row, classic mode
// ge:keywords test pointer cursor m_pointer cut_pointer pointer_at load_pointers menu vid_classic
// ge:skill ui testing
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_look.hpp"
#include "shooters_edge/games/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/pointers.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#include "ui/pointer.hpp"

namespace {

namespace sm = shooters_edge::menu;
namespace ui = ge::ui;

uint8_t red(const ui::Image& i, int x, int y) {
  return i
      .rgba[(static_cast<size_t>(y) * static_cast<size_t>(i.width) + static_cast<size_t>(x)) * 4];
}
uint8_t alpha(const ui::Image& i, int x, int y) {
  return i
      .rgba[(static_cast<size_t>(y) * static_cast<size_t>(i.width) + static_cast<size_t>(x)) * 4 +
            3];
}

// A picture whose every pixel says where it is.
ui::Image numbered(int w, int h) {
  ui::Image i = ui::make_image(w, h, {0, 0, 0, 255});
  for (size_t p = 0; p < i.rgba.size(); p += 4) i.rgba[p] = static_cast<uint8_t>(p / 4);
  return i;
}

std::optional<ui::Image> bar_picture(std::string_view) { return numbered(24, 24); }

}  // namespace

TEST(a_pointer_is_its_kept_columns_turned_about) {
  static constexpr ui::CellSpan kKeep[] = {{0, 1, 3}, {2, 0, 1}, {9, 0, 4}, {1, 3, 90}};
  const sm::PointerRow plain{.name = "A", .picture = "a", .keep = kKeep};
  const ui::Image cut = sm::cut_pointer(plain, numbered(4, 3)).picture;
  CHECK(alpha(cut, 0, 0) == 0 && alpha(cut, 1, 0) == 255 && alpha(cut, 3, 0) == 0);
  CHECK(red(cut, 0, 2) == 8 && alpha(cut, 1, 2) == 0);
  CHECK(red(cut, 3, 1) == 7);  // a span past the edge stops at it
  sm::PointerRow turned = plain;
  turned.mirrored = turned.flipped = true;
  const ui::Image back = sm::cut_pointer(turned, numbered(4, 3)).picture;
  CHECK(red(back, 2, 2) == 1 && red(back, 3, 0) == 8 && red(back, 0, 1) == 7);
  CHECK(!sm::cut_pointer(plain, numbered(4, 3)).tip);
  turned.tip = ui::CellPoint{3.5, 1};
  const std::optional<ui::CellPoint> tip = sm::cut_pointer(turned, numbered(4, 3)).tip;
  CHECK(tip && tip->x == 0.5 && tip->y == 2);
  sm::PointerRow whole = plain;
  whole.keep = {};
  CHECK(alpha(sm::cut_pointer(whole, numbered(4, 3)).picture, 0, 0) == 255);
}

TEST(each_game_offers_what_its_files_hold) {
  for (const std::span<const sm::PointerRow> rows :
       {sm::q1_pointers(), sm::q2_pointers(), sm::q3_pointers()}) {
    CHECK(rows.size() == static_cast<size_t>(sm::kPointerChoices));
    const std::vector<sm::OfferedPointer> all = sm::load_pointers(rows, bar_picture);
    CHECK(all.size() == rows.size());
    for (const sm::OfferedPointer& p : all) CHECK(!ui::make_pointer(p.art).empty());
    const std::vector<sm::OfferedPointer> some =
        sm::load_pointers(rows, [&](std::string_view name) {
          return name == rows[0].picture ? std::nullopt : bar_picture(name);
        });
    CHECK(some.size() == rows.size() - 1 && some[0].name == rows[1].name);
    CHECK(sm::pointer_at(all, 0) == nullptr && sm::pointer_at(all, -1) == nullptr);
    CHECK(sm::pointer_at(all, 2) == &all[1] && sm::pointer_at(some, 3) == &some[1]);
  }
  CHECK(sm::pointer_at({}, 1) == nullptr);
  CHECK(sm::pointer_size(1080) == 58 && sm::pointer_size(9000) == ui::kMaxPointerSize);
}

TEST(a_game_that_draws_its_own_keeps_it_at_0) {
  ge::console::Console con;
  sm::GameMenu g;
  g.add_cvars(con);
  sm::Host host{.console = &con, .pointers = &g.pointers()};
  g.set_pointers({sm::load_pointers(sm::q3_pointers(), bar_picture), true});
  g.show(host, "options");
  const ui::Item* row = g.main().page("options")->find("m_pointer");
  CHECK(row->choices[0] == "ORIGINAL" && row->choices[1] == "ROCKET");
}

TEST(the_row_names_them_and_classic_mode_keeps_the_systems) {
  ge::console::Console con;
  sm::GameMenu g;
  g.add_cvars(con);
  sm::Host host{.console = &con, .pointers = &g.pointers()};
  g.show(host, "options");
  const auto row = [&] { return g.main().page("options")->find("m_pointer"); };
  CHECK(row() != nullptr && row()->disabled);  // a game that offers none
  CHECK(g.pointer() == nullptr);

  g.set_pointers({sm::load_pointers(sm::q1_pointers(), bar_picture)});
  g.show(host, "options");
  CHECK(!row()->disabled && row()->choices.size() == 4);
  CHECK(row()->choices[0] == "SYSTEM" && row()->choices[1] == "ROCKET" && row()->choice == 1);
  CHECK(g.pointer() == &g.pointers().offered[0]);
  CHECK(g.main().focus("m_pointer"));
  ui::MenuInput right;
  right.right = true;
  g.update(right, false, host, 0.016);
  CHECK(con.cvars().find("m_pointer")->value == "2");
  CHECK(row()->choice == 2 && g.pointer() == &g.pointers().offered[1]);

  ge::classic::hold_classic_mode(con.cvars(), true);
  CHECK(g.pointer() == nullptr);
  ge::classic::hold_classic_mode(con.cvars(), false);
  CHECK(g.pointer() == &g.pointers().offered[1]);
}
