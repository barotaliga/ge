// THE PLAYERS SEEN THROUGH WALLS, for whoever watches (render/xray.hpp draws them): a match on TV,
// a recording played back, a spectator's seat on a server. A player in a live match never sees
// them: the window hands its settings to the frame only while it is watching (`FxFrame::xray`).
//
// | Setting | What |
// | --- | --- |
// | `demo_xray 0|1|2|3` | nothing (the default), outlines, wireframes, or both |
// | `demo_xray_color "R G B"` | the line's colour, each 0 to 255 (one number: a grey); white by
// default | | `demo_xray_range <units>` | the farthest a player is drawn, in map units (2000); 0:
// no limit |
//
// Only what the walls hide is drawn: a player in the open is left as he is. The outline is one
// pixel round the hidden part of his silhouette; the wireframe is his model's triangles.
//
// ge:summary Watchers' settings for players seen through walls: demo_xray, its colour and range
// ge:keywords demo_xray demo_xray_color demo_xray_range xray through-walls outline wireframe
// ge:keywords spectator tv watcher bind_xray_cvars xray_read
// ge:skill render shooter
// ge:test tests/shooters_edge_xray_test.cpp
#pragma once

#include <string>

#include <cstdint>

#include "console/console.hpp"

namespace shooters_edge::client {

struct XraySettings {
  int mode = 0;                        // render/xray.hpp's bits: 1 outline, 2 wireframe
  std::string colour = "255 255 255";  // demo_xray_color
  double range = 2000;                 // map units; 0 no limit
};

// demo_xray, demo_xray_color and demo_xray_range bound to `s`.
void bind_xray_cvars(ge::console::Console& console, XraySettings& s);

// What the frame draws with (render/xray.hpp's XrayLook): the mode, the colour read (sRGB 0..1; a
// grey from one number, white from text that does not read) and the range in metres.
struct XrayRead {
  uint32_t mode = 0;
  float colour[4] = {1, 1, 1, 1};
  double range_m = 0;
};
XrayRead xray_read(const XraySettings& s);

}  // namespace shooters_edge::client
