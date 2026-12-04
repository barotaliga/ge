// Tests: Quake III Arena's HUD drawn (games/shooters_edge/q3/client/q3_hud_draw.cpp): the field
// stretched over the screen each way by its own factor, a picture tinted, a fill, a figure drawn
// as its flat picture, a head the files lack, a line cut letter by letter from the
// sheet, and names the files lack.
//
// ge:summary Tests: Quake III Arena's HUD list drawn: stretch, tint, fills, letters off the sheet
// ge:keywords test q3 hud draw_q3_hud q3_hud_picture letters stretch fallback
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/client/q3_hud_draw.hpp"

namespace {

namespace hud = shooters_edge::hud;
namespace client = shooters_edge::client;
namespace ui = ge::ui;
using Kind = hud::Q3HudOp::Kind;

hud::Q3HudOp op(Kind kind, float x, float y, float w, float h) {
  hud::Q3HudOp o;
  o.kind = kind;
  o.x = x, o.y = y, o.w = w, o.h = h;
  return o;
}

// Art with pictures already in hand, as if read: no files are opened.
client::Q3HudArt art_with(std::initializer_list<std::pair<const char*, int>> sized) {
  client::Q3HudArt art;
  for (const auto& [name, size] : sized)
    art.pictures[name].image = ui::make_image(size, size, {1, 1, 1, 1});
  return art;
}

TEST(the_field_stretches_each_way_by_its_own_factor_and_a_picture_takes_its_tint) {
  auto art = art_with({{"icons/quad", 64}});
  std::vector<hud::Q3HudOp> ops{op(Kind::picture, 592, 384, 48, 48)};
  ops[0].name = "icons/quad";
  ops[0].tint = {1, 0.5F, 0.25F, 0.5F};
  ui::DrawList dl;
  dl.begin(1280, 720);
  client::draw_q3_hud(dl, art, ops, 1280, 720);
  CHECK(dl.size() == 1);
  const ui::Box& b = dl.cmds()[0].box;
  CHECK(b.rect.x == 1184 && b.rect.y == 576 && b.rect.w == 96 && b.rect.h == 72);
  CHECK(b.image == &client::q3_hud_picture(art, "icons/quad")->image && b.uv.w == 64);
  CHECK(b.fill.stops[0].color.g == 0.5F && b.fill.stops[0].color.a == 0.5F);
  // A picture white by its script takes no tint, and the gain.
  art.pictures["icons/quad"].own_colour = true;
  dl.begin(1280, 720);
  client::draw_q3_hud(dl, art, ops, 1280, 720);
  CHECK(dl.cmds().back().box.fill.stops[0].color.g == 2 &&
        dl.cmds().back().box.fill.stops[0].color.a == 1);
}

TEST(a_fill_is_a_plain_box_a_figure_its_flat_picture_and_a_name_not_there_nothing) {
  auto art = art_with({{"icons/iconr_yellow", 32}});
  std::vector<hud::Q3HudOp> ops{op(Kind::fill, 600, 404, 40, 24),
                                op(Kind::figure, 470, 432, 48, 48),
                                op(Kind::picture, 0, 0, 10, 10)};
  ops[1].name = "models/powerups/armor/armor_yel.md3";
  ops[1].fallback = "icons/iconr_yellow";
  ops[2].name = "gfx/2d/nowhere";
  ui::DrawList dl;
  dl.begin(640, 480);
  client::draw_q3_hud(dl, art, ops, 640, 480);
  CHECK(dl.size() == 2);
  CHECK(dl.cmds()[0].box.image == nullptr && dl.cmds()[0].box.rect.w == 40);
  CHECK(dl.cmds()[1].box.image != nullptr && dl.cmds()[1].box.rect.x == 470);
  CHECK(client::q3_hud_picture(art, "gfx/2d/nowhere") == nullptr);
}

TEST(a_head_the_files_lack_is_the_default_figure_s) {
  auto art = art_with({{"models/players/visor/icon_red", 64},
                       {"models/players/sarge/icon_default", 64},
                       {"icons/iconr_yellow", 32}});
  using client::q3_figure_picture;
  CHECK(q3_figure_picture(art, "models/players/visor/icon_red") == "models/players/visor/icon_red");
  CHECK(q3_figure_picture(art, "models/players/visor/icon_gorre") ==
        "models/players/sarge/icon_default");
  CHECK(q3_figure_picture(art, "models/players/nobody/icon_default") ==
        "models/players/sarge/icon_default");
  // Only a player's head falls back: another figure's picture is its own name, there or not.
  CHECK(q3_figure_picture(art, "icons/iconr_yellow") == "icons/iconr_yellow");
  CHECK(q3_figure_picture(art, "icons/nowhere") == "icons/nowhere");
  CHECK(q3_figure_picture(art, "models/players/visor/head.md3") == "models/players/visor/head.md3");
  // Drawn: the head of a skin not there is the default figure's picture.
  std::vector<hud::Q3HudOp> ops{op(Kind::figure, 296, 432, 48, 48)};
  ops[0].name = "models/players/visor/head.md3";
  ops[0].fallback = "models/players/visor/icon_gorre";
  ui::DrawList dl;
  dl.begin(640, 480);
  client::draw_q3_hud(dl, art, ops, 640, 480);
  CHECK(dl.size() == 1);
  CHECK(dl.cmds()[0].box.image ==
        &client::q3_hud_picture(art, "models/players/sarge/icon_default")->image);
}

TEST(a_line_is_cut_from_the_sheet_a_letter_a_cell_sixteen_a_row) {
  auto art = art_with({{"gfx/2d/bigchars", 256}});
  std::vector<hud::Q3HudOp> ops{op(Kind::text, 100, 50, 16, 16)};
  ops[0].text = "A z";
  ui::DrawList dl;
  dl.begin(640, 480);
  client::draw_q3_hud(dl, art, ops, 640, 480);
  CHECK(dl.size() == 2);  // the space draws nothing
  const ui::Box& a = dl.cmds()[0].box;
  const ui::Box& z = dl.cmds()[1].box;
  CHECK(a.rect.x == 100 && a.uv.x == 16 && a.uv.y == 64 && a.uv.w == 16);  // 0x41
  CHECK(z.rect.x == 132 && z.uv.x == 160 && z.uv.y == 112);                // 0x7a
  // No sheet: no line.
  client::Q3HudArt bare;
  ui::DrawList none;
  none.begin(640, 480);
  client::draw_q3_hud(none, bare, ops, 640, 480);
  CHECK(none.size() == 0);
}

}  // namespace
