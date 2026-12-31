// A QUAKE III ARENA BROADCAST IN THE HUB'S PAGE: the readers of one player's eye, handed to the
// demo reader (gen3_demo_eyes.hpp's hand-over). The window and `setv` get them with the game's
// network row (games/q3/net/q3_module.cpp), which a page has no use for, so the web viewer compiles
// this file into itself: every built game's `<id>/web/*.cpp` (../../CMakeLists.txt). Without it the
// page takes the broadcast for a server's record it has no reader for.
//
// ge:summary Quake III Arena's live eye readers linked into the hub's web viewer
// ge:keywords web viewer q3 live-eye hand_over broadcast watch page
// ge:skill net replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_demo_convert.hpp"

namespace shooters_edge::net {

namespace {

const bool kEyesHandedOver = client::Q3DemoEyes::hand_over(&q3_replay_eye, &q3_live_eye);

}  // namespace

}  // namespace shooters_edge::net
