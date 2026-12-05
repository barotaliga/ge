// A hosted client game's 2D layer drawn (q3_cgame_draw.hpp).
//
// ge:summary A hosted Quake III Arena client game's 2D pictures drawn on the 2D layer
// ge:keywords q3 cgame draw_q3_cgame_2d stretch-pic material-part tint
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp

#include "shooters_edge/q3/client/q3_cgame_draw.hpp"

#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::client {

int draw_q3_cgame_2d(ge::ui::DrawList& dl, Q3HudArt& art, const Q3Cgame& cg,
                     std::span<const Q3CgamePicture> pictures) {
  int missing = 0;
  for (const Q3CgamePicture& p : pictures) {
    const std::string_view name = q3_cgame_name(cg, Q3CgameName::picture, p.material);
    const Q3HudPicture* pic = name.empty() ? nullptr : q3_hud_picture(art, name);
    if (pic == nullptr && server::q3_same_text(name, "white")) {  // the renderer's own plain white
      dl.rect({p.x, p.y, p.w, p.h}, ge::ui::Color{p.tint.r, p.tint.g, p.tint.b, p.tint.a});
      continue;
    }
    if (pic == nullptr) {
      ++missing;
      continue;
    }
    const auto iw = static_cast<float>(pic->image.width);
    const auto ih = static_cast<float>(pic->image.height);
    ge::ui::Box b;
    b.rect = {p.x, p.y, p.w, p.h};
    const float g = art.white_gain;
    b.fill = ge::ui::solid(pic->own_colour ? ge::ui::Color{g, g, g, 1}
                                           : ge::ui::Color{p.tint.r, p.tint.g, p.tint.b, p.tint.a});
    b.image = &pic->image;
    b.uv = {p.s1 * iw, p.t1 * ih, (p.s2 - p.s1) * iw, (p.t2 - p.t1) * ih};
    b.feather = 0;
    dl.box(b);
  }
  return missing;
}

}  // namespace shooters_edge::client
