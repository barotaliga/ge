// ge:summary The places a Settings page is drawn on, and one frame of the player stood there
// ge:keywords still-scene still_places still_state still_frame settings preview picker
// ge:skill net render ui
// ge:test tests/shooters_edge_still_scene_test.cpp
#include "shooters_edge/client/tv/still_scene.hpp"

#include <algorithm>
#include <iterator>
#include <set>

#include "hud/crosshair.hpp"
#include "shooters_edge/client/content/map_still.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace {

// The player's own start where it shows more than the map's still does.
constexpr StillPlace kStillPlaces[] = {
    {"q1", "e1m1", "info_player_start"},
    {"q2", "q2dm1"},
    {"q2", "base1", "info_player_start"},
    {"q2", "demo1", "info_player_start"},
    {"q3", "q3dm1"},
    {"q3", "q3dm17", "info_player_deathmatch"},
    {"rtcw", "mp_village"},
};

}  // namespace

std::span<const StillPlace> all_still_places() { return kStillPlaces; }

std::vector<StillPlace> still_places(std::string_view game) {
  std::vector<StillPlace> out;
  std::ranges::copy_if(kStillPlaces, std::back_inserter(out),
                       [&](const StillPlace& p) { return p.game == game; });
  return out;
}

StillPlace still_place(std::string_view game, std::string_view map, const ge::bsp::Map& bsp) {
  std::string_view start;
  for (const StillPlace& p : kStillPlaces)
    if (p.game == game && p.map == map) start = p.start;
  const std::vector<StillView> spots = still_views(bsp);  // never empty, the map's own still first
  const auto named = std::ranges::find(spots, start, &StillView::from);
  const StillView& v = named != spots.end() ? *named : spots.front();
  return {game,    map,  v.from == start ? start : "", {v.origin[0], v.origin[1], v.origin[2]},
          v.pitch, v.yaw};
}

DemoState still_state(const StillPlace& at, const GameAdapter& game) {
  DemoState s;
  s.eye = {at.eye[0], at.eye[1], at.eye[2]};
  s.angles = {at.pitch, at.yaw, 0};
  s.map = at.map;
  const ClientModule* module = client_module(game.game->id);
  if (module == nullptr || module->still_player == nullptr) return s;
  s.module = module;
  module->still_player(s);
  return s;
}

std::vector<std::string> still_files(const GameAdapter& game, std::string_view map) {
  std::vector<std::string> found;
  game_basics(game, found);
  if (game.page_files != nullptr && game.page_files->recorded != nullptr)
    game.page_files->recorded(still_state({game.game->id, map}, game), found);
  std::set<std::string> out{"maps/" + std::string(map) + ".bsp"};
  for (std::string& name : found)
    if (!name.starts_with("sound/")) out.insert(std::move(name));
  return {out.begin(), out.end()};
}

bool still_has_player(const DemoState& s) { return s.stats[kStatHealth] > 0; }

StillFrame still_frame(WatchedPlayer& player, const DemoState& s, ge::render::FrameView& view,
                       double t, double dt, int w, int h, ge::ui::DrawList& overlay) {
  StillFrame out;
  overlay.begin(w, h);
  if (still_has_player(s)) {
    demo_frame_things(s, out.fx);
    out.hand = player.hand(s, view, t, dt);
    player.bar(overlay, s, s, t, w, h);
    view.shift_y = player.view_rise();
  } else if (const ge::hud::CrosshairSettings& c = player.hud().crosshair; c.style > 0) {
    ge::hud::draw_crosshair_style(overlay, c, ge::hud::crosshair_tint(c, {}),
                                  static_cast<float>(w) / 2, static_cast<float>(h) / 2,
                                  static_cast<float>(h));
  }
  return out;
}

}  // namespace shooters_edge::client
