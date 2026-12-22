// THE WINDOW JOINED TO THE CAMPAIGN'S SERVER (rtcw_dedicated.hpp, which the window itself runs):
// what this game hands the shared join (shooters_edge/net/gen3_remote.hpp).
//
// - **A move** is made of the shared controls and of this game's own keys
//   (client/rtcw_own_hands.hpp), with the weapon and the held item the player has chosen
//   (client/rtcw_select.hpp). At a mounted gun he only turns and fires.
// - **The choice** follows the weapon words, and what the snapshots say happened: a shot, an empty
//   weapon, a reload, a thing picked up. A new level starts it afresh.
// - **The zoom** follows the choice; the mouse turns slower in it (client/rtcw_zoom.hpp).
// - **The picture** is the stream's, drawn between two snapshots (client/rtcw_demo_play.hpp), with
//   the player's own eye, weapon and choice where his moves have brought him (rtcw_ahead.hpp). A
//   scripted scene's camera takes the eye over.
// - **Words for the server** a scene has (it is over, it starts a script) go out in their order.
// - The game over, the window leaves for the title.
//
// ge:summary The window's join to Return to Castle Wolfenstein's campaign: moves, choice, eye
// ge:keywords rtcw remote join rtcwremote rtcw_remote_start rtcw_remote_step rtcw_remote_world
// ge:keywords hands-move weapon-choice zoom scripted-camera run-ahead cg_autoactivate
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gen3/packs.hpp"
#include "shooters_edge/net/gen3_remote.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/rtcw/client/rtcw_zoom.hpp"
#include "shooters_edge/rtcw/net/rtcw_ahead.hpp"
#include "shooters_edge/rtcw/net/rtcw_net.hpp"

namespace ge::brush {
class BrushTracer;
struct Map;
}  // namespace ge::brush

namespace shooters_edge::client {
struct RtcwDemoView;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct RtcwRemote : Gen3Remote<RtcwSpEndGame> {
  client::RtcwSelect select;
  client::RtcwZoom zoom;
  client::RtcwZoomView lens;
  int32_t events_taken = -1;  // of the player's own events; below 0: none looked at yet
  sh::Vec3f view_was;         // the hands' angles after the last step
  bool view_known = false;
  std::vector<client::RtcwSwitch> heard;           // changes of weapon to be heard this frame
  std::shared_ptr<client::RtcwDemoView> view_own;  // the drawn view with the player's own part
  std::shared_ptr<ge::brush::BrushTracer> tracer;  // the level the window loaded
  RtcwSolids solids;                               // and what stands in it
  RtcwAhead ahead;
};

RtcwRemote& rtcw_remote(Remote& r);
const RtcwRemote& rtcw_remote(const Remote& r);

// The game's packs, as the kit's lists of them need it.
extern const ge::gen3::PackGame kRtcwPackGame;

bool rtcw_remote_user_info(Remote& r);
void rtcw_remote_start(Remote& r, const JoinConfig& cfg);
RemoteStep rtcw_remote_step(Remote& r, double wall_s, std::vector<std::string>& said);
void rtcw_remote_world(Remote& r, const ge::brush::Map* level);
void rtcw_remote_stop(Remote& r);

}  // namespace shooters_edge::net
