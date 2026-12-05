// A hosted client game's 2D layer drawn (q3_cgame_draw.hpp).
//
// ge:summary A hosted Quake III Arena client game's 2D pictures drawn on the 2D layer
// ge:keywords q3 cgame draw_q3_cgame_2d stretch-pic material-part tint
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp

#include "shooters_edge/q3/client/q3_cgame_draw.hpp"

#include <algorithm>
#include <cmath>
#include <string>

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

namespace {

float along(const ge::shooter::Vec3f& v, const ge::shooter::Vec3f& axis) {
  return v.x * axis.x + v.y * axis.y + v.z * axis.z;
}

constexpr float kDegrees = 57.2957795F;

}  // namespace

int draw_q3_cgame_figures(ge::ui::DrawList& dl, Q3HudFigures& figures, Q3HudArt& art,
                          const Q3Cgame& cg, const Q3CgameScene& scene, int& place) {
  if ((scene.flags & 1) == 0 || scene.h <= 0) return 0;
  int missing = 0;
  for (const Q3CgameThing& t : scene.things) {
    if (t.kind != 0) continue;
    hud::Q3HudOp op;
    op.kind = hud::Q3HudOp::Kind::figure;
    op.name = std::string(q3_cgame_name(cg, Q3CgameName::model, t.model));
    if (op.name.empty()) {
      ++missing;
      continue;
    }
    // A head's skin file names its skin: the flat picture the figure reads it off.
    const std::string_view skin = q3_cgame_name(cg, Q3CgameName::skin, t.skin);
    const size_t at = skin.rfind("/head_");
    if (at != std::string_view::npos && skin.ends_with(".skin"))
      op.fallback = std::string(skin.substr(0, at)) + "/icon_" +
                    std::string(skin.substr(at + 6, skin.size() - at - 11));
    // Where the eye sees the model stand, and its forward axis in the eye's axes.
    const ge::shooter::Vec3f d{t.origin.x - scene.origin.x, t.origin.y - scene.origin.y,
                               t.origin.z - scene.origin.z};
    op.away = along(d, scene.axis[0]);
    op.lift = along(d, scene.axis[2]);
    const float fx = along(t.axis[0], scene.axis[0]), fy = along(t.axis[0], scene.axis[1]),
                fz = along(t.axis[0], scene.axis[2]);
    op.yaw = std::atan2(fy, fx) * kDegrees;
    op.pitch = -std::asin(std::clamp(fz, -1.0F, 1.0F)) * kDegrees;
    const ge::ui::Image* image = q3_hud_figure(figures, art, op, place++, scene.h);
    if (image == nullptr) {
      ++missing;
      continue;
    }
    ge::ui::Box b;
    const float side = static_cast<float>(scene.h);
    b.rect = {static_cast<float>(scene.x) + 0.5F * (static_cast<float>(scene.w) - side),
              static_cast<float>(scene.y), side, side};
    b.fill = ge::ui::solid({1, 1, 1, 1});
    b.image = image;
    b.uv = {0, 0, static_cast<float>(image->width), static_cast<float>(image->height)};
    b.feather = 0;
    dl.box(b);
  }
  return missing;
}

int draw_q3_cgame_frame(ge::ui::DrawList& dl, Q3HudFigures& figures, Q3HudArt& art,
                        const Q3Cgame& cg, const Q3CgameFrame& frame) {
  int missing = 0, place = 0;
  size_t drawn = 0;
  const std::span<const Q3CgamePicture> all(frame.pictures);
  for (const Q3CgameScene& s : frame.scenes) {
    const size_t upto = std::clamp(s.pictures_before, drawn, all.size());
    missing += draw_q3_cgame_2d(dl, art, cg, all.subspan(drawn, upto - drawn));
    drawn = upto;
    missing += draw_q3_cgame_figures(dl, figures, art, cg, s, place);
  }
  return missing + draw_q3_cgame_2d(dl, art, cg, all.subspan(drawn));
}

}  // namespace shooters_edge::client
