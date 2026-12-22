// A menu's pieces on the screen (kits/gen3/menu_show.hpp): fills, pictures and letters in the
// list's order, held to a side, and the game's own pieces handed over in their turn.
//
// ge:summary Tests a menu's pieces drawn in order on the 2D layer, the game's own handed to it
// ge:keywords test gen3 draw_menu_pieces menupiece letters owner-draw hook
// ge:skill gen3 ui testing
#include "gen3/menu_show.hpp"

#include <vector>

#include "check.hpp"

namespace {

namespace gn = ge::gen3;
namespace ui = ge::ui;
using Kind = gn::MenuPieceKind;

gn::MenuPiece piece(Kind kind, gn::MenuRect r) {
  gn::MenuPiece p;
  p.kind = kind;
  p.rect = r;
  return p;
}

}  // namespace

TEST(pieces_are_drawn_in_order_and_the_game_s_own_in_their_turn) {
  gn::PictureBook art;
  art.pictures["ui/a"].image = ui::make_image(4, 4, {1, 1, 1, 1});
  std::vector<gn::MenuPiece> pieces{
      piece(Kind::fill, {0, 0, 640, 480}), piece(Kind::owner, {10, 10, 20, 20}),
      piece(Kind::picture, {600, 10, 40, 40}), piece(Kind::picture, {0, 0, 10, 10})};
  pieces[2].picture = "ui/a";
  pieces[2].colour = {0, 1, 0, 0.5F};
  pieces[3].picture = "ui/nowhere";
  ui::DrawList dl;
  dl.begin(1280, 480);
  size_t before = 99;
  float at = 0;
  gn::draw_menu_pieces(dl, art, {}, pieces, {1280, 480}, gn::FieldSide::right,
                       [&](const gn::MenuPiece& p, const gn::FieldFit& fit) {
                         before = dl.size();
                         at = fit(gn::field_rect(p.rect)).x;
                       });
  CHECK(before == 1 && at == 650);
  CHECK(dl.size() == 2);  // a picture that is nowhere draws nothing
  CHECK(dl.cmds()[0].box.rect.w == 1280);
  const ui::Box& pic = dl.cmds()[1].box;
  CHECK(pic.rect.x == 1240 && pic.rect.w == 40 && pic.fill.stops[0].color.g == 1);
  // With nobody to take them, the game's own draw nothing.
  dl.begin(1280, 480);
  gn::draw_menu_pieces(dl, art, {}, pieces, {1280, 480});
  CHECK(dl.size() == 2);
}

TEST(a_page_ends_at_its_edge_and_its_backdrop_fills_the_screen) {
  gn::PictureBook art;
  art.pictures["ui/wall"].image = ui::make_image(8, 8, {1, 1, 1, 1});
  std::vector<gn::MenuPiece> pieces{piece(Kind::fill, {0, 0, 640, 480}),
                                    piece(Kind::picture, {500, 0, 400, 480})};
  pieces[1].picture = "ui/wall";
  ui::DrawList dl;
  dl.begin(1280, 480);
  gn::ScreenField page{1280, 480};
  page.split_tall = false;
  gn::draw_menu_pieces(dl, art, {}, pieces, page);
  CHECK(dl.size() == 2);
  if (dl.size() != 2) return;
  CHECK(dl.cmds()[0].box.rect.w == 1280 && dl.cmds()[0].clip.w == 1280);
  CHECK(dl.cmds()[1].box.rect.x == 820 && dl.cmds()[1].box.rect.w == 400);
  CHECK(dl.cmds()[1].clip.x == 320 && dl.cmds()[1].clip.w == 640);
}

TEST(a_picture_of_negative_size_is_mirrored_where_it_stands) {
  gn::PictureBook art;
  art.pictures["ui/fade"].image = ui::make_image(8, 16, {1, 1, 1, 1});
  std::vector<gn::MenuPiece> pieces{piece(Kind::picture, {0, 370, 640, -128}),
                                    piece(Kind::picture, {100, 10, -20, 30})};
  for (gn::MenuPiece& p : pieces) p.picture = "ui/fade";
  ui::DrawList dl;
  dl.begin(1280, 480);
  gn::draw_menu_pieces(dl, art, {}, pieces, {1280, 480});
  CHECK(dl.size() == 2);
  if (dl.size() != 2) return;
  const ui::Box &foot = dl.cmds()[0].box, &side = dl.cmds()[1].box;
  CHECK(foot.rect.x == 0 && foot.rect.w == 1280 && foot.rect.y == 370 && foot.rect.h == 128);
  CHECK(foot.uv.x == 0 && foot.uv.w == 8 && foot.uv.y == 16 && foot.uv.h == -16);
  CHECK(side.rect.x == 420 && side.rect.w == 20 && side.rect.h == 30);
  CHECK(side.uv.x == 8 && side.uv.w == -8 && side.uv.h == 16);
}

TEST(a_text_s_letters_are_cut_from_their_sheet_by_one_fit) {
  gn::PictureBook art;
  art.pictures["fonts/sheet"].image = ui::make_image(64, 64, {1, 1, 1, 1});
  gn::MenuFonts fonts;
  for (gn::MenuFontSheet* sheet : {&fonts.normal, &fonts.small, &fonts.big}) {
    sheet->scale = 1;
    auto& a = sheet->glyphs['a'];
    a.height = a.top = 8, a.advance = 10, a.w = a.h = 8;
    a.s1 = 0.25F, a.t1 = 0, a.s2 = 0.5F, a.t2 = 0.25F;
    a.picture = "fonts/sheet";
  }
  gn::MenuPiece p = piece(Kind::text, {});
  p.text.text = "aa";
  p.text.x = 100, p.text.y = 100, p.text.scale = 1, p.text.colour = {1, 0, 0, 1};
  ui::DrawList dl;
  dl.begin(1280, 960);
  gn::draw_menu_pieces(dl, art, fonts, std::vector{p}, {1280, 960});
  CHECK(dl.size() == 2);
  if (dl.size() != 2) return;
  const ui::Box &one = dl.cmds()[0].box, &two = dl.cmds()[1].box;
  CHECK(one.uv.x == 16 && one.uv.w == 16 && one.rect.w == 16 && one.rect.y == 184);
  CHECK(two.rect.x > one.rect.x && two.rect.y == one.rect.y);
}
