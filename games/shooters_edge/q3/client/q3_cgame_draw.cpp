// A hosted client game's 2D layer drawn (q3_cgame_draw.hpp).
//
// ge:summary A hosted Quake III Arena client game's 2D pictures drawn on the 2D layer
// ge:keywords q3 cgame draw_q3_cgame_2d stretch-pic material-part tint
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp

#include "shooters_edge/q3/client/q3_cgame_draw.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <string>
#include <utility>

#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::client {

namespace {

std::string_view name_of(const Q3ScreenModule* module, Q3CgameName kind, int32_t handle) {
  return module != nullptr ? q3screen::name_of(*module, kind, handle) : std::string_view();
}

}  // namespace

int draw_q3_cgame_2d(ge::ui::DrawList& dl, Q3HudArt& art, const Q3ScreenModule* module,
                     std::span<const Q3CgamePicture> pictures) {
  int missing = 0;
  for (const Q3CgamePicture& p : pictures) {
    if (p.film >= 0) {  // a film's picture, untinted; nothing before its first is decoded
      const ge::ui::Image* frame =
          module != nullptr ? q3_film_picture(module->films, p.film) : nullptr;
      if (frame == nullptr) continue;
      ge::ui::Box b;
      b.rect = {p.x, p.y, p.w, p.h};
      b.fill = ge::ui::solid({1, 1, 1, 1});
      b.image = frame;
      b.uv = {0, 0, static_cast<float>(frame->width), static_cast<float>(frame->height)};
      b.feather = 0;
      dl.box(b);
      continue;
    }
    const std::string_view name = name_of(module, Q3CgameName::picture, p.material);
    const Q3HudPicture* pic = name.empty() ? nullptr : q3_hud_picture(art, name);
    if (pic == nullptr && server::q3_same_text(name, "white")) {  // the renderer's own plain white
      dl.rect({p.x, p.y, p.w, p.h}, ge::ui::Color{p.tint.r, p.tint.g, p.tint.b, p.tint.a});
      continue;
    }
    if (pic == nullptr) {
      ++missing;
      continue;
    }
    q3_hud_draw_picture(dl, art, *pic, {p.x, p.y, p.w, p.h}, p.s1, p.t1, p.s2, p.t2,
                        ge::ui::Color{p.tint.r, p.tint.g, p.tint.b, p.tint.a});
  }
  return missing;
}

namespace {

float along(const ge::shooter::Vec3f& v, const ge::shooter::Vec3f& axis) {
  return v.x * axis.x + v.y * axis.y + v.z * axis.z;
}

constexpr float kDegrees = 57.2957795F;
constexpr float kBright = 1.7F;  // the drawer's light is behind the figure: its front lifted
constexpr float kFar = 1.0e6F;   // where a point behind the eye is put

// `image` kept as the `place`th figure picture of the frame and laid over the view's square.
void show(ge::ui::DrawList& dl, Q3HudFigures& figures, const Q3CgameScene& scene,
          ge::ui::Image image, int& place) {
  std::deque<Q3HudFigures::Shown>& shown = figures.shown;
  while (shown.size() <= static_cast<size_t>(place)) shown.emplace_back();
  ge::ui::Image& kept = shown[static_cast<size_t>(place++)].image;
  const uint64_t revision = kept.revision + 1;  // a GPU copy is uploaded again
  kept = std::move(image);
  kept.revision = revision;
  ge::ui::Box b;
  b.rect = {static_cast<float>(scene.x), static_cast<float>(scene.y), static_cast<float>(scene.w),
            static_cast<float>(scene.h)};
  b.fill = ge::ui::solid({1, 1, 1, 1});
  b.image = &kept;
  b.uv = {0, 0, static_cast<float>(kept.width), static_cast<float>(kept.height)};
  b.feather = 0;
  dl.box(b);
}

// A thing's covering surfaces turned and lit as the HUD's figures are.
void draw_turned_thing(ge::ui::DrawList& dl, Q3HudFigures& figures,
                       const Q3HudFigures::Built& built, const Q3CgameScene& scene,
                       const Q3CgameThing& t, float half_tan, float squeeze, int& place) {
  // Every point placed by the thing's axes, then seen from the view's eye: ahead, to the left,
  // up; the eye's narrowing worked into the points for the flat drawer.
  ge::overview::Mesh seen;
  seen.st = built.mesh.st, seen.rect = built.mesh.rect, seen.idx = built.mesh.idx;
  seen.tex = built.mesh.tex, seen.tw = built.mesh.tw, seen.th = built.mesh.th;
  const std::vector<float>& pos = built.mesh.pos;
  seen.pos.resize(pos.size());
  for (size_t v = 0; v + 2 < pos.size(); v += 3) {
    const float x = pos[v], y = pos[v + 1], z = pos[v + 2];
    const ge::shooter::Vec3f d{
        t.origin.x + x * t.axis[0].x + y * t.axis[1].x + z * t.axis[2].x - scene.origin.x,
        t.origin.y + x * t.axis[0].y + y * t.axis[1].y + z * t.axis[2].y - scene.origin.y,
        t.origin.z + x * t.axis[0].z + y * t.axis[1].z + z * t.axis[2].z - scene.origin.z};
    const float depth = along(d, scene.axis[0]);
    if (depth < 1) {
      seen.pos[v] = seen.pos[v + 1] = seen.pos[v + 2] = kFar;
      continue;
    }
    seen.pos[v] = -along(d, scene.axis[1]) / depth;
    seen.pos[v + 1] = depth;
    seen.pos[v + 2] = squeeze * along(d, scene.axis[2]) / depth;
  }
  ge::overview::TurnView view;
  view.bright = kBright;
  view.width = scene.w, view.height = scene.h;
  view.elevation_deg = 0;
  view.px_per_unit = 0.5 * static_cast<double>(scene.w) / static_cast<double>(half_tan);
  show(dl, figures, scene, ge::overview::draw_turned(seen, view), place);
}

// A thing's surfaces that only add light, drawn as light at the view's clock: see-through where
// none falls, so the 2D layer under the view shows through as the game's added light lets it.
void draw_glow_thing(ge::ui::DrawList& dl, Q3HudFigures& figures, const menu::Q3Banner& glow,
                     const Q3CgameScene& scene, const Q3CgameThing& t, float half_tan,
                     float half_tan_y, int& place) {
  menu::Q3BannerPose pose;
  const ge::shooter::Vec3f d{t.origin.x - scene.origin.x, t.origin.y - scene.origin.y,
                             t.origin.z - scene.origin.z};
  for (size_t k = 0; k < 3; ++k) {
    pose.origin[k] = along(d, scene.axis[k]);
    for (size_t i = 0; i < 3; ++i) pose.axis[i][k] = along(t.axis[i], scene.axis[k]);
  }
  pose.reach_w = half_tan, pose.reach_h = half_tan_y;
  const double clock = 0.001 * static_cast<double>(scene.time) + t.material_time;
  ge::ui::Image image = menu::draw_q3_banner(glow, pose, scene.w, scene.h, clock);
  if (!image.empty()) show(dl, figures, scene, std::move(image), place);
}
}  // namespace

int draw_q3_cgame_figures(ge::ui::DrawList& dl, Q3HudFigures& figures, Q3HudArt& art,
                          const Q3ScreenModule* module, const Q3CgameScene& scene, int& place) {
  if ((scene.flags & 1) == 0 || scene.w <= 0 || scene.h <= 0) return 0;
  int missing = 0;
  const float half_tan = std::tan(0.5F * scene.fov_x / kDegrees);
  const float half_tan_y = std::tan(0.5F * scene.fov_y / kDegrees);
  if (!(half_tan > 0) || !(half_tan_y > 0)) return 0;
  // The drawer has one scale: a view whose fields of view do not keep the square's shape has its
  // heights scaled to the width's.
  const float squeeze =
      (half_tan * static_cast<float>(scene.h)) / (half_tan_y * static_cast<float>(scene.w));
  for (const Q3CgameThing& t : scene.things) {
    if (t.kind != 0) continue;
    const std::string model(name_of(module, Q3CgameName::model, t.model));
    // A head's skin file names its skin: the flat picture the figure reads it off.
    std::string flat;
    const std::string_view skin = name_of(module, Q3CgameName::skin, t.skin);
    const size_t at = skin.rfind("/head_");
    if (at != std::string_view::npos && skin.ends_with(".skin"))
      flat = std::string(skin.substr(0, at)) + "/icon_" +
             std::string(skin.substr(at + 6, skin.size() - at - 11));
    const Q3HudFigures::Built* built =
        model.empty() ? nullptr : q3_figure_built(figures, art, model, flat);
    const menu::Q3Banner* glow = model.empty() ? nullptr : q3_figure_glow(figures, art, model);
    if (built == nullptr && glow == nullptr) {
      ++missing;
      continue;
    }
    if (built != nullptr)
      draw_turned_thing(dl, figures, *built, scene, t, half_tan, squeeze, place);
    if (glow != nullptr) draw_glow_thing(dl, figures, *glow, scene, t, half_tan, half_tan_y, place);
  }
  return missing;
}

void q3_cgame_widen(Q3CgameFrame& frame, float told_w, float screen_w) {
  if (!(told_w > 0) || told_w == screen_w) return;
  const float shift = (screen_w - told_w) / 2, across = screen_w / told_w;
  for (Q3CgamePicture& p : frame.pictures) {
    if (p.x <= 0.5F && p.x + p.w >= told_w - 0.5F) {
      p.x *= across, p.w *= across;
    } else {
      p.x += shift;
    }
  }
  for (Q3CgameScene& s : frame.scenes) s.x += static_cast<int32_t>(std::lround(shift));
}

int draw_q3_cgame_frame(ge::ui::DrawList& dl, Q3HudFigures& figures, Q3HudArt& art,
                        const Q3ScreenModule* module, const Q3CgameFrame& frame) {
  int missing = 0, place = 0;
  size_t drawn = 0;
  const std::span<const Q3CgamePicture> all(frame.pictures);
  for (const Q3CgameScene& s : frame.scenes) {
    const size_t upto = std::clamp(s.pictures_before, drawn, all.size());
    missing += draw_q3_cgame_2d(dl, art, module, all.subspan(drawn, upto - drawn));
    drawn = upto;
    missing += draw_q3_cgame_figures(dl, figures, art, module, s, place);
  }
  return missing + draw_q3_cgame_2d(dl, art, module, all.subspan(drawn));
}

}  // namespace shooters_edge::client
