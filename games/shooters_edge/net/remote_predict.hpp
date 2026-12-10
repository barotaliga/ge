// THE PREDICTION SETTINGS of a server joined: whether your moves, your weapon, your missiles, the
// pushes and teleporters, the movers and the other players are shown ahead of the server's word,
// how a correction is eased out, and whether missiles and movers are drawn between frames
// (`cl_lerp`). Each one is bound to the remote's own field, read every frame.
//
// - `add_remote_predict_cvars`: those settings on `con`, bound to `r` (add_remote_commands calls
//   it).
//
// ge:summary The prediction settings of a server joined, bound to the remote
// ge:keywords add_remote_predict_cvars cl_predict cl_lerp prediction remote-settings
// ge:skill classic net console
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

namespace ge::console {
class Console;
}

namespace shooters_edge::net {

struct Remote;

void add_remote_predict_cvars(ge::console::Console& con, Remote& r);

}  // namespace shooters_edge::net
