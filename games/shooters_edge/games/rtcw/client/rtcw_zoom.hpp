// THE ZOOM OF RETURN TO CASTLE WOLFENSTEIN'S SCOPES AND BINOCULARS: how wide the view is, how much
// slower it turns, and how it drifts.
//
//   RtcwZoom zoom;                                       // once a level
//   rtcw_zoom_weapon(zoom, set, from, to, now_ms);       // for every change of weapon
//   rtcw_zoom_key(zoom, set, ps.weapon, in);             // `zoomin`, `zoomout`, or the wheel
//   const RtcwZoomView view = rtcw_zoom_view(zoom, set, ps, fov, aspect, now_ms);  // each frame
//
// Three weapons have a scope, each with its widest and narrowest view, the width it opens at and
// the step a key takes. The binoculars (held to the eyes while the player state says so) have
// their own, and open and close over 0.15 s; a scope is there at once. Lowering the binoculars with
// a scoped weapon in hand opens its scope again. Death lowers them all. Behind a mounted gun the
// view is 55 degrees wide.
//
// Each is a lens as any shooter's (shooter/lens.hpp: its range, its ease, the mouse slowed by how
// far it looks). Ours are the step, so many degrees and the player's to set, where a lens's own
// steps magnify alike; and the drift, which the server aims the shots by.
//
// The mouse turns slower the closer the zoom (`turn`), and the view drifts round its aim, more with
// the aim unsteady (`sway`; the shots go where it drifts, defs/rtcw_shots.hpp), but not behind a
// mounted gun.
//
// ge:summary Return to Castle Wolfenstein's scopes and binoculars: field of view, turn speed, sway
// ge:keywords rtcw rtcw_zoom zoom scope binoculars fov zoomin zoomout zoom-step zoom-sway
// ge:keywords mouse-sensitivity sniper snooper
// ge:skill shooter camera classic
// ge:test tests/rtcw_select_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

#include <cstdint>

namespace shooters_edge::client {

enum class RtcwLens : uint8_t { kNone, kBinoculars, kSniper, kSnooper, kFg42 };

// The player's settings: the width each opens at, in degrees, and a key's step.
struct RtcwZoomSettings {
  float open[5] = {0, 22.5f, 15, 40, 55};
  float step[5] = {0, 3, 2, 5, 10};
};

struct RtcwZoom {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;  // whose weapon numbers
  float width = 0;                                                       // degrees; 0: not zoomed
  bool binoculars = false;                                               // held to the eyes
  int32_t since = 0;                                                     // ms: the last change
  int32_t flash_ms = 0;   // how long the scope's flash lasts; 0: the usual
  float last_width = 90;  // the last zoomed view, where closing starts
};

struct RtcwZoomView {
  float fov_x = 90, fov_y = 0;
  float turn = 1;                      // times the mouse's speed
  float sway_pitch = 0, sway_yaw = 0;  // degrees added to the view
};

RtcwLens rtcw_lens(ge::classic::RtcwRelease release, int32_t weapon);
void rtcw_zoom_weapon(RtcwZoom& zoom, const RtcwZoomSettings& set, int32_t from, int32_t to,
                      int32_t now_ms);
void rtcw_zoom_key(RtcwZoom& zoom, const RtcwZoomSettings& set, int32_t weapon, bool closer);
// `fov` is the player's own width; `aspect` the picture's height over its width.
RtcwZoomView rtcw_zoom_view(RtcwZoom& zoom, const RtcwZoomSettings& set,
                            const ge::classic::RtcwPlayerState& ps, float fov, float aspect,
                            int32_t now_ms);

}  // namespace shooters_edge::client
