// A WOLFENSTEIN BROADCAST IN THE HUB'S PAGE. The page's viewer reads a match as one player's eye,
// and the makers of that eye live with the network half (../net/rtcw_tv_eye.hpp), which the window
// links through the game's network row and a page does not. Naming them here brings them in.
//
// ge:summary Return to Castle Wolfenstein's eye makers brought into the hub's web viewer
// ge:keywords web viewer rtcw live-eye broadcast watch page hub
// ge:skill net replay
// ge:test tests/rtcw_tv_node_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_match_eyes.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"

namespace {

[[maybe_unused]] const bool g_page_reads = shooters_edge::client::RtcwDemoEyes::hand_over(
    &shooters_edge::net::rtcw_replay_eye, &shooters_edge::net::rtcw_live_eye);

}  // namespace
