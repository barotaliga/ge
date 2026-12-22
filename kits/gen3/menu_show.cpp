// A menu's pieces on the screen (menu_show.hpp).
//
// ge:summary A gen3 menu's or HUD's pieces drawn on the 2D layer, each by its kind
// ge:keywords gen3 draw_menu_pieces draw_menu_text menupiece letters
// ge:skill gen3 ui
// ge:test tests/gen3_menu_show_test.cpp
#include "gen3/menu_show.hpp"

#include <cmath>
#include <vector>

namespace ge::gen3 {

void draw_menu_text(ui::DrawList& dl, PictureBook& art, const MenuFonts& fonts,
                    const MenuTextRun& run, const FieldFit& fit) {
  std::vector<MenuLetter> letters;
  menu_letters(fonts, run, letters);
  for (const MenuLetter& l : letters)
    if (const NamedPicture* sheet = named_picture(art, l.picture))
      draw_named_picture(dl, art, *sheet, fit(field_rect(l.rect)), l.s1, l.t1, l.s2, l.t2,
                         screen_colour(l.colour));
}

void draw_menu_pieces(ui::DrawList& dl, PictureBook& art, const MenuFonts& fonts,
                      std::span<const MenuPiece> pieces, const ScreenField& field, FieldSide side,
                      const MenuPieceHook& hook) {
  // What slides or reaches past a page's edge is off the field, however much screen lies there.
  const bool page = field.keep_shape && !field.split_tall;
  const ui::Rect edge = field.place({0, 0, kFieldWide, kFieldHigh}, side);
  for (const MenuPiece& p : pieces) {
    const ui::Rect r = field_rect(p.rect);
    const bool backdrop = p.kind == MenuPieceKind::fill && field.spans(r, true);
    if (page && !backdrop) dl.push_clip(edge);
    switch (p.kind) {
      case MenuPieceKind::fill:
        dl.rect(field.place(r, side, true), screen_colour(p.colour));
        break;
      case MenuPieceKind::picture:
        if (const NamedPicture* pic = named_picture(art, p.picture)) {
          const bool mirrored = r.w < 0, upturned = r.h < 0;
          const ui::Rect over{r.x, r.y, std::fabs(r.w), std::fabs(r.h)};
          draw_named_picture(dl, art, *pic, field.place(over, side, field.split_tall),
                             mirrored ? 1.0F : 0.0F, upturned ? 1.0F : 0.0F, mirrored ? 0.0F : 1.0F,
                             upturned ? 0.0F : 1.0F, screen_colour(p.colour));
        }
        break;
      case MenuPieceKind::text:
        draw_menu_text(dl, art, fonts, p.text, field.fit({p.text.x, p.text.y, 0, 0}, side));
        break;
      case MenuPieceKind::film:
      case MenuPieceKind::model:
      case MenuPieceKind::owner:
        if (hook) hook(p, field.fit(r, side, field.split_tall && p.kind == MenuPieceKind::film));
        break;
    }
    if (page && !backdrop) dl.pop_clip();
  }
}

}  // namespace ge::gen3
