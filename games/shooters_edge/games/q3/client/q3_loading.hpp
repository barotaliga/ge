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
// THE LINES OVER IT (`q3_loading_lines`), from what a joined server told of the level, centred
// in the packs' proportional capitals at three quarters' size with a shadow 2 px down and right,
// a line every 27 px of the field from 148 down: for another machine's server its name, `Pure
// Server` when it holds clients to its packs and its message of the day, then 10 px more; the
// level's long name; `CHEATS ARE ENABLED`; the game type; `timelimit <n>`; `fraglimit <n>` below
// Capture The Flag, `capturelimit <n>` from it on (each only when set).
//
// ge:summary Quake III Arena's loading screen: the level's picture under its detail grain
// ge:keywords q3 loading load-screen levelshot levelshots unknownmap level-picture detail-grain
// ge:keywords levelshotdetail map-load draw_q3_loading q3_loading_compose q3_loading_map
// ge:keywords q3_loading_lines q3_loading_told motd pure-server cheats-are-enabled
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_loading_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/join/join_greeting.hpp"
#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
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

// What a joined server told of the level loading: its name, greeting and the level's long name
// (client/join/join_greeting.hpp), and its info strings; `local` for the window's own server, whose
// lines are left out.
struct Q3LoadingTold {
  std::string map;  // the level it is of ("" none told)
  JoinGreeting greeting;
  std::string server_info, system_info;
  bool local = false;
};
// The last a join was told, set by the join as the level's game state comes.
Q3LoadingTold& q3_loading_told();

// A line over the picture, at its row of the 640 by 480 field.
struct Q3LoadingLine {
  std::string text;
  float y = 0;
};
std::vector<Q3LoadingLine> q3_loading_lines(const Q3LoadingTold& told);

// The picture of the level loading, kept until another level loads.
struct Q3Loading {
  std::string map;        // the level it is of ("" none yet)
  ge::ui::Image picture;  // empty: the files hold neither the level's nor the unknown map's
  // The capitals the lines are drawn in, read once; null: the files do not carry them.
  std::shared_ptr<const menu::Q3MenuArt> letters;
  bool letters_read = false;
};

// The menus' capitals (and the emblem) out of `art`'s files, read on the first ask and kept in
// `loading`; null: the files do not carry them.
const menu::Q3MenuArt* q3_loading_letters(Q3Loading& loading, const Q3HudArt& art);

// The loading picture of the level `what` names over a `width` by `height` screen, from `art`'s
// files; false: no picture (no level named, or the files hold none), nothing drawn.
bool draw_q3_loading(ge::ui::DrawList& dl, Q3Loading& loading, Q3HudArt& art, std::string_view what,
                     int width, int height);

}  // namespace shooters_edge::client
