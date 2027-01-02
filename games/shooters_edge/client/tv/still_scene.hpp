// A PLAYER STOOD STILL ON A REAL MAP: what a hub's Settings page draws every choice on, both the
// pictures in its windows for picking one (hub/setting_pictures.hpp) and its live preview
// (web/preview.cpp), so the two look alike. No match and no recording: a map, an eye, and a player
// as a recording would show him (`ClientModule::still_player`: hurt a little, armoured, a rocket
// launcher in his hands), so his weapon, his bar and his crosshair are drawn by the code that draws
// them on a page that watches.
//
//   StillPlace at = still_place("q2", "q2dm1", map);   // one of still_places("q2"), read off it
//   DemoState s = still_state(at, adapter);
//   world = create_world_draw(..., demo_models(s, made), adapter);   // player.weapons() in it
//   player.level();
//   ...each frame: f = still_frame(player, s, view, t, dt, w, h, overlay);
//                  draw_world(device, *world, view, f.fx, f.hand, dt, overlay, target);
//
// A NEW GAME adds a row to `kStillPlaces` (the best first: the first one the files hold is used)
// and its module's `still_player`; without the hook its map is drawn with the page's crosshair and
// nothing in hand.
//
// ge:summary A player stood on a map, for the Settings page's pictures and its live preview
// ge:keywords still-scene still_places still_state still_frame still_player settings preview picker
// ge:skill net render ui
// ge:test tests/shooters_edge_still_scene_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "render/view.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/tv/watched_player.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// Where he stands: his eye in the map's own units, his look in degrees (pitch down positive).
struct StillPlace {
  std::string_view game, map;
  // The kind of start he stands on; none: the spot the map's own still is taken from. A row says no
  // more than this: `still_place` reads the eye and the look off the map.
  std::string_view start = {};
  float eye[3] = {0, 0, 0};
  float pitch = 0, yaw = 0;
};
// Every place, and those of `game`, the best first; none for a game with no row.
std::span<const StillPlace> all_still_places();
std::vector<StillPlace> still_places(std::string_view game);
// The place on `map` (`bsp`): its row, or for a map with none the spot its own still is taken from
// (client/content/map_still.hpp). The names are the caller's to keep.
StillPlace still_place(std::string_view game, std::string_view map, const ge::bsp::Map& bsp);

// What the scene on `map` is read from, by content path, for a page that fetches only that: what
// any picture of the game needs, the weapons and the player's own figure, no sound. What the map's
// materials name in turn is the caller's (`content_needs`).
std::vector<std::string> still_files(const GameAdapter& game, std::string_view map);

// The player at `at`, as a recording's frame of `game` would show him. Nothing in hand and no
// health of his own when the game's module has no `still_player`.
DemoState still_state(const StillPlace& at, const GameAdapter& game);
// Whether his weapon and his bar are drawn: the module filled him in.
bool still_has_player(const DemoState& s);

// One frame of him at `t` seconds, `dt` after the last one: what is drawn with the world behind
// `view` (`draw_world`'s), his bar and his crosshair in `overlay` (`w` by `h`, begun here), and the
// view lifted over the bar he has.
struct StillFrame {
  FxFrame fx;
  const view::HandFrame* hand = nullptr;  // the player's own, until the next frame
};
StillFrame still_frame(WatchedPlayer& player, const DemoState& s, ge::render::FrameView& view,
                       double t, double dt, int w, int h, ge::ui::DrawList& overlay);

}  // namespace shooters_edge::client
