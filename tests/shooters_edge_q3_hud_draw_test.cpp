// Tests: Quake III Arena's HUD drawn (games/shooters_edge/games/q3/client/q3_hud_draw.cpp): the
// field stretched over the screen each way by its own factor, a picture tinted or added as light, a
// fill, a figure drawn as its flat picture, a head the files lack, a line cut letter by letter from
// the sheet, names the files lack, and classic-enhance's copy read in the pack's place only while
// its cache is named.
//
// ge:summary Tests: Quake III Arena's HUD list drawn: stretch, tint, fills, letters off the sheet
// ge:keywords test q3 hud draw_q3_hud q3_hud_picture letters stretch fallback enhanced cache
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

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
  art.keep_shape = false;  // cg_widehud 0: the field as the original stretched it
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
  CHECK(b.blend == ui::Blend::over);
  // A picture white by its script takes no tint, and the gain.
  art.pictures["icons/quad"].own_colour = true;
  dl.begin(1280, 720);
  client::draw_q3_hud(dl, art, ops, 1280, 720);
  CHECK(dl.cmds().back().box.fill.stops[0].color.g == 2 &&
        dl.cmds().back().box.fill.stops[0].color.a == 1);
  // A picture its script adds onto what is below is drawn as added light, not paint.
  art.pictures["icons/quad"].adds = true;
  dl.begin(1280, 720);
  client::draw_q3_hud(dl, art, ops, 1280, 720);
  CHECK(dl.cmds().back().box.blend == ui::Blend::add);
}

// cg_widehud 1: a wide screen draws the field at its height's scale, each op against its edge.
TEST(a_wide_screen_keeps_the_field_s_shape_each_op_held_to_its_edge) {
  auto art = art_with({{"icons/quad", 64}, {"gfx/2d/colorbar.tga", 8}});
  std::vector<hud::Q3HudOp> ops{
      op(Kind::picture, 592, 384, 48, 48), op(Kind::picture, 592, 384, 48, 48),
      op(Kind::picture, 296, 216, 48, 48), op(Kind::picture, 0, 420, 640, 60)};
  for (int i = 0; i < 3; ++i) ops[size_t(i)].name = "icons/quad";
  ops[0].anchor = hud::Q3Anchor::right;
  ops[3].name = "gfx/2d/colorbar.tga";  // across the whole field: stretched whatever it names
  ui::DrawList dl;
  dl.begin(1280, 720);
  client::draw_q3_hud(dl, art, ops, 1280, 720);
  CHECK(dl.size() == 4);
  const auto box = [&](size_t i) { return dl.cmds()[i].box.rect; };
  // Held right: its right edge on the screen's, 48 field pixels at 1.5 each way.
  CHECK(box(0).x == 1208 && box(0).y == 576 && box(0).w == 72 && box(0).h == 72);
  // The middle's: the 960 pixels the field takes, centred in 1280.
  CHECK(box(1).x == 160 + 592 * 1.5F && box(1).w == 72);
  CHECK(box(2).x == 160 + 296 * 1.5F && box(2).y == 216 * 1.5F);
  CHECK(box(3).x == 0 && box(3).w == 1280 && box(3).y == 630 && box(3).h == 90);
  // Held left: from the screen's left edge.
  ops[0].anchor = hud::Q3Anchor::left;
  dl.begin(1280, 720);
  client::draw_q3_hud(dl, art, ops, 1280, 720);
  CHECK(dl.cmds()[0].box.rect.x == 592 * 1.5F);
  // At 4:3 every edge is the same, and the stretched field.
  dl.begin(1024, 768);
  client::draw_q3_hud(dl, art, ops, 1024, 768);
  CHECK(dl.cmds()[0].box.rect.x == 592 * 1.6F && dl.cmds()[1].box.rect.x == 592 * 1.6F);
  // A tall screen: the width's scale, an op in the lower half held to the bottom.
  dl.begin(640, 960);
  client::draw_q3_hud(dl, art, ops, 640, 960);
  CHECK(dl.cmds()[1].box.rect.y == 960 - 96 && dl.cmds()[1].box.rect.h == 48);
  CHECK(dl.cmds()[3].box.rect.y == 900 && dl.cmds()[3].box.rect.h == 60);  // its own height
}

// An upright video draws the HUD on a small screen whose middle is not where the eye looks.
TEST(the_crosshair_stands_where_the_screen_says_the_eye_looks) {
  auto art = art_with({{"icons/quad", 64}});
  std::vector<hud::Q3HudOp> ops{op(Kind::picture, 308, 228, 24, 24)};
  ops[0].name = "icons/quad", ops[0].square = true;
  art.aim_at = ui::Vec2{400, 500};
  ui::DrawList dl;
  dl.begin(640, 960);
  client::draw_q3_hud(dl, art, ops, 640, 960);
  const ui::Rect at = dl.cmds()[0].box.rect;
  CHECK(at.w == 24 && at.x == 388 && at.y == 488);
  // Told nothing: the middle of the screen, tall or wide, though a tall one holds the field's
  // halves apart.
  art.aim_at.reset();
  for (const auto& [w, h] : {std::pair{640, 960}, {320, 570}, {1280, 720}}) {
    dl.begin(w, h);
    client::draw_q3_hud(dl, art, ops, w, h);
    const ui::Rect mid = dl.cmds()[0].box.rect;
    CHECK(std::abs(mid.x + mid.w / 2 - float(w) / 2) < 0.01F);
    CHECK(std::abs(mid.y + mid.h / 2 - float(h) / 2) < 0.01F && mid.w == mid.h);
  }
}

// crosshair_image: the player's own picture stands for every mark, over another game's too.
TEST(the_players_own_crosshair_picture_stands_for_every_mark) {
  client::Q3HudArt art;
  art.crosshair = {.game = "q1", .marks = {ui::make_image(8, 8, {1, 1, 1, 1})}, .density = 1};
  art.players_crosshair = {
      .game = "player", .marks = {ui::make_image(48, 32, {1, 0, 1, 1})}, .density = 2};
  for (const char* name : {"gfx/2d/crosshaira", "gfx/2d/crosshaire"}) {
    const client::Q3HudPicture* p = client::q3_hud_picture(art, name);
    CHECK(p != nullptr && p->image.width == 48 && p->image.height == 48);  // square: its shape kept
  }
}

// cr_crosshair: another game's marks stand for the game's own crosshairs by their letters, each at
// its own size in the middle of the square the crosshair is drawn over (24 of the field's pixels).
TEST(another_games_crosshair_marks_stand_in_the_middle_at_their_own_size) {
  client::Q3HudArt art;
  art.crosshair.game = "q1";
  art.crosshair.density = 1;
  art.crosshair.marks = {ui::make_image(8, 8, {1, 1, 1, 1})};
  const client::Q3HudPicture* a = client::q3_hud_picture(art, "gfx/2d/crosshaira");
  CHECK(a != nullptr && a->image.width == 24 && a->image.height == 24);
  const auto alpha = [&](int x, int y) {
    return a->image.rgba[(static_cast<size_t>(y) * 24 + static_cast<size_t>(x)) * 4 + 3];
  };
  CHECK(alpha(8, 8) == 255 && alpha(15, 15) == 255);  // the mark in the middle
  CHECK(alpha(7, 8) == 0 && alpha(16, 16) == 0 && alpha(0, 0) == 0);
  // Every letter is one of the marks, round their count; other pictures are still the packs'.
  CHECK(client::q3_hud_picture(art, "gfx/2d/crosshairj") != nullptr);
  CHECK(client::q3_hud_picture(art, "gfx/2d/crosshair") == nullptr);
  // A bigger mark (four pixels to the field's) fills a square as big as it needs.
  client::Q3HudArt big;
  big.crosshair.density = 4;
  big.crosshair.marks = {ui::make_image(32, 32, {1, 1, 1, 1})};
  CHECK(client::q3_hud_picture(big, "gfx/2d/crosshairb")->image.width == 96);
  // The one this game starts with is the other game's first, the next its second.
  client::Q3HudArt two;
  two.crosshair.game = "q2";
  two.crosshair.marks = {ui::make_image(24, 24, {1, 0, 0, 1}),
                         ui::make_image(24, 24, {0, 1, 0, 1})};
  CHECK(client::q3_hud_picture(two, "gfx/2d/crosshaire")->image.rgba[0] == 255);
  CHECK(client::q3_hud_picture(two, "gfx/2d/crosshairf")->image.rgba[0] == 0);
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

TEST(the_enhanced_sheet_is_read_in_the_packs_place_and_cut_at_the_same_shares) {
  namespace fs = std::filesystem;
  // The pack's sheet: 16 x 16, a letter a texel, grey.
  ge::assets::Image small{16, 16, std::vector<uint8_t>(size_t{16} * 16 * 4, 90)};
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files{
      {"gfx/2d/bigchars.tga", ge::assets::encode_tga(small)}};
  ge::classic::content::SearchPath path;
  std::string error;
  CHECK_MSG(
      ge::classic::content::add_archive(path, "pak0.pk3", ge::vfs::write_stored_zip(files), error),
      error);
  // Its enhanced copy at 4x, white.
  const fs::path cache = fs::temp_directory_path() / "shooters_edge_q3_hud_enhanced";
  ge::test::clear_dir(cache);
  fs::create_directories(cache / "upscaled/gfx/2d");
  CHECK(ge::lab::write_png((cache / "upscaled/gfx/2d" / "bigchars.png").string(),
                           {64, 64, std::vector<uint8_t>(size_t{64} * 64 * 4, 250)}));
  std::vector<hud::Q3HudOp> ops{op(Kind::text, 100, 50, 16, 16)};
  ops[0].text = "A";
  const auto drawn = [&](client::Q3HudArt& art) {
    ui::DrawList dl;
    dl.begin(640, 480);
    client::draw_q3_hud(dl, art, ops, 640, 480);
    CHECK(dl.size() == 1);
    return std::pair{dl.cmds()[0].box.image->width, dl.cmds()[0].box.uv};
  };
  client::Q3HudArt own;  // no cache named (r_quality 0): the pack's, as the original draws it
  own.files = &path;
  const auto [own_width, own_uv] = drawn(own);
  CHECK(own_width == 16 && own_uv.x == 1 && own_uv.y == 4 && own_uv.w == 1);
  CHECK(client::q3_hud_picture(own, "gfx/2d/bigchars")->image.rgba[0] == 90);
  client::Q3HudArt enhanced;
  enhanced.files = &path;
  enhanced.cache = cache;
  const auto [big_width, big_uv] = drawn(enhanced);
  CHECK(big_width == 64 && big_uv.x == 4 && big_uv.y == 16 && big_uv.w == 4);
  CHECK(client::q3_hud_picture(enhanced, "gfx/2d/bigchars")->image.rgba[0] == 250);
  // A cache without the picture, or with one of a size no multiple fits: the pack's own.
  ge::test::clear_dir(cache);
  client::Q3HudArt missing;
  missing.files = &path;
  missing.cache = cache;
  CHECK(drawn(missing).first == 16);
  ge::test::clear_dir(cache);
}

}  // namespace
