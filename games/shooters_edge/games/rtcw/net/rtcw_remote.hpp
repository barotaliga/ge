// THE WINDOW JOINED TO A SERVER OF RETURN TO CASTLE WOLFENSTEIN: the campaign's own
// (rtcw_dedicated.hpp, which the window itself runs) or a multiplayer match's anywhere. What this
// game hands the shared join (shooters_edge/net/gen3_remote.hpp), once a release.
//
// - **The release** is the campaign's for a server in this very program, which nobody else may
//   join, and a match's for every other.
// - **A move** is made of the shared controls and of this game's own keys
//   (client/rtcw_own_hands.hpp), with the weapon and the held item the player has chosen
//   (client/rtcw_select.hpp). At a mounted gun he only turns and fires.
// - **The choice** follows the weapon words, and what the snapshots say happened: a shot, an empty
//   weapon, a reload, a thing picked up. A new level starts it afresh, a match's new life takes up
//   what he comes back with.
// - **The zoom** follows the choice; the mouse turns slower in it (client/rtcw_zoom.hpp).
// - **The picture** is the stream's, drawn between two snapshots (client/rtcw_demo_play.hpp), with
//   the player's own eye, weapon and choice where his moves have brought him (rtcw_ahead.hpp). A
//   scripted scene's camera takes the eye over.
// - **Words for the server** a scene has (it is over, it starts a script) go out in their order.
// - The game over, the window leaves for the title.
//
// ge:summary The window's join to Return to Castle Wolfenstein's servers of either release
// ge:keywords rtcw remote join rtcwremote rtcw_remote_start rtcw_remote_step rtcw_remote_world
// ge:keywords rtcwjoined hands-move weapon-choice zoom scripted-camera run-ahead cg_autoactivate
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_zoom.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_ahead.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/net/gen3_remote.hpp"
#include "shooters_edge/net/remote.hpp"

namespace ge::bsp {
class BrushTracer;
struct Map;
}  // namespace ge::bsp

namespace shooters_edge::client {
struct RtcwDemoView;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

// What the player's hands and eye keep, whichever release he plays.
struct RtcwOwnHalf {
  client::RtcwSelect select;
  client::RtcwZoom zoom;
  client::RtcwZoomView lens;
  int32_t events_taken = -1;  // of the player's own events; below 0: none looked at yet
  int32_t lives = -1;         // a match's count of his lives in the last snapshot
  sh::Vec3f view_was;         // the hands' angles after the last step
  bool view_known = false;
  bool watches = false;                            // joined to watch
  std::vector<client::RtcwSwitch> heard;           // changes of weapon to be heard this frame
  std::shared_ptr<client::RtcwDemoView> view_own;  // the drawn view with the player's own part
  std::shared_ptr<ge::bsp::BrushTracer> tracer;    // the level the window loaded
};

template <RtcwRelease kRelease>
struct RtcwJoined : Gen3Remote<RtcwEndGame<kRelease>>, RtcwOwnHalf {
  RtcwSolids<kRelease> solids;  // what stands in the level
  RtcwAhead<kRelease> ahead;
};

// The join of the release the server speaks; the other half is idle.
struct RtcwRemote {
  RtcwRelease release = RtcwRelease::kSingle;
  RtcwJoined<RtcwRelease::kSingle> single;
  RtcwJoined<RtcwRelease::kMulti> multi;
  // Level ms at which the way into a level is next asked for (NetModule::serve_past_opening, which
  // sees the join as const); 0: nothing is in it.
  mutable int32_t past_opening_at = 0;
};

// `f` called on the half that is joined.
template <class R, class F>
decltype(auto) rtcw_joined(R& q, F&& f) {
  return q.release == RtcwRelease::kSingle ? f(q.single) : f(q.multi);
}

RtcwRemote& rtcw_remote(Remote& r);
const RtcwRemote& rtcw_remote(const Remote& r);

bool rtcw_remote_user_info(Remote& r);
void rtcw_remote_start(Remote& r, const JoinConfig& cfg);
RemoteStep rtcw_remote_step(Remote& r, double wall_s, std::vector<std::string>& said);
void rtcw_remote_world(Remote& r, const ge::bsp::Map* level);
void rtcw_remote_stop(Remote& r);

}  // namespace shooters_edge::net
