// QUAKE III ARENA'S LOADING PICTURE: while a level loads, the whole screen shows the level's own
// picture (`levelshots/<map>`; a level that has none shows the unknown map's, `menu/art/
// unknownmap`), stretched over the 640 by 480 field, with a grain laid over it that breaks up the
// blur of a small picture made large: the `levelShotDetail` material's picture (the files'
// `textures/sfx/detail` where no script names it) repeated two and a half times across the screen
// and twice down, each colour channel the picture's times the grain's, twice over (so a grain of
// middle grey leaves the picture as it is), clamped to full.
//
// The picture is put together once a level, at the field's size, and drawn stretched over the
// window like the HUD; the window's own spinner and caption go over it.
//
// ge:summary Quake III Arena's loading screen: the level's picture under its detail grain
// ge:keywords q3 loading load-screen levelshot levelshots unknownmap level-picture detail-grain
// ge:keywords levelshotdetail map-load draw_q3_loading q3_loading_compose q3_loading_map
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_loading_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/q3/client/q3_hud_draw.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

inline constexpr int kQ3LoadingWidth = 640, kQ3LoadingHeight = 480;
inline constexpr float kQ3GrainAcross = 2.5f, kQ3GrainDown = 2.0f;  // repeats over the screen

// The level a load names (`maps/q3dm17.bsp`, `q3dm17`): its bare name, `q3dm17`.
std::string q3_loading_map(std::string_view what);

// `shot` stretched to `width` by `height` (each pixel the blend of the four nearest), times
// `grain` repeated kQ3GrainAcross by kQ3GrainDown times over it, twice over and clamped; without
// a grain, the picture alone. Opaque.
ge::ui::Image q3_loading_compose(const ge::ui::Image& shot, const ge::ui::Image* grain, int width,
                                 int height);

// The picture of the level loading, kept until another level loads.
struct Q3Loading {
  std::string map;        // the level it is of ("" none yet)
  ge::ui::Image picture;  // empty: the files hold neither the level's nor the unknown map's
};

// The loading picture of the level `what` names over a `width` by `height` screen, from `art`'s
// files; false: no picture (no level named, or the files hold none), nothing drawn.
bool draw_q3_loading(ge::ui::DrawList& dl, Q3Loading& loading, Q3HudArt& art, std::string_view what,
                     int width, int height);

}  // namespace shooters_edge::client
