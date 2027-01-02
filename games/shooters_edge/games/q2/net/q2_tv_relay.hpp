// OUR TV FOR QUAKE II, END TO END (docs/tv.md § Quake II's TV): a watcher of ours joins a
// server of Quake II (ours or an unmodified one) as a spectator; its recording is broadcast as a
// replay file version 2 (games/q2/net/q2_tv.hpp) into a TV node (engine/tv/node.hpp), which holds
// it back by the delay; the node's stream is read back into the recording's blocks and served by
// Quake II face (q2_tv_face.hpp) to unmodified clients of Quake II on the relay's port.
//
//   watcher (34) -> broadcast (replay v2) -> TV node (delay) -> face (34) -> viewers
//
// The watcher asks for a whole frame every `whole_every` seconds, so a viewer who joins late
// starts within that much of the delayed match. It is a camera: the server's own chase camera on
// one player at a time, 20 s each, or, where a server has none, a spectator flying free behind
// them. The relay redials a server that dropped it after 5 s.
//
// ge:summary Our TV for Quake II: a watcher's recording through a TV node to stock viewers
// ge:keywords tv q2 watcher spectator broadcast tv-node delay relay stock-viewer protocol-34
// ge:keywords q2_tv_relay_open q2_tv_relay_update q2_tv_relay_close
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_tv_face_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "net/transport.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_tv.hpp"
#include "shooters_edge/games/q2/net/q2_tv_face.hpp"
#include "shooters_edge/net/tv_delay.hpp"
#include "shooters_edge/net/tv_pages.hpp"
#include "shooters_edge/net/tv_seat.hpp"
#include "tv/node.hpp"

namespace shooters_edge::net {

struct Q2TvRelayConfig {
  Q2TvConfig face;                        // the viewers' side: the name, the password, the limits
  std::string watcher{kTvSeatNameShort};  // the watcher's name on the server
  std::string server_password;            // the server's, when it asks one
  double delay_s = kTvDelayS;             // the match held back this long
  double whole_every = 2;                 // s between whole frames asked of the server
  uint16_t first_qport = 0x7000;  // the first dial's qport, one more each (start_qport's when live)
};

struct Q2TvRelay {
  Q2TvRelayConfig cfg;
  gn::Address server;
  gn::Transport* watcher_port = nullptr;  // the caller's, to the server
  gn::Transport* face_port = nullptr;     // the caller's, the viewers'
  Q2ClientEnd watcher;
  std::unique_ptr<client::Q2Broadcast> broadcast;
  TvPages* pages = nullptr;  // the caller's node browsers join, in the node's and the face's place
  bool begun = false;        // the broadcast's header is written
  ge::tv::Node node;
  ge::tv::Watch watch;
  client::DemoUnpacker unpacker;
  std::vector<uint8_t> blocks;  // the delayed recording's bytes, unpacked, not yet served
  size_t taken = 0;             // of the watcher's recording, the bytes broadcast
  size_t served = 0;            // of `blocks`, the bytes handed to the face
  Q2TvFace face;
  double retry_at = 0, dialled_at = 0;
  int statuses_told = 0;  // of the watcher's, the status answers broadcast
  int64_t dials = 0;
  int target = 0;           // the camera's player (its entity number; 0: none yet)
  double target_since = 0;  // the watcher's second it was taken
  ge::shooter::Vec3f aim;   // the camera's move angles
  double pressed = -100;    // the second the chase key went down (jump, or attack)
  bool pressed_jump = false;
  double chase_wait = 2;  // seconds until the attack key is pressed again
  std::string error;      // the last thing that went wrong (the relay keeps going)
  std::vector<std::string> log;
};

// The relay started: the watcher dials `server` on `watcher_port`, the face serves on
// `face_port`. `now_us` is the caller's clock.
void q2_tv_relay_open(Q2TvRelay& r, gn::Transport& watcher_port, gn::Transport& face_port,
                      const gn::Address& server, const Q2TvRelayConfig& cfg, int64_t now_us);
// The match for browsers instead (`pages`, net/tv_pages.hpp, opened by the caller with the delay):
// the watcher's broadcast goes to that node, and there is no face. Its header waits for the
// watcher to be in the match, so the node says it plays only once it does.
void q2_tv_relay_open_pages(Q2TvRelay& r, gn::Transport& watcher_port, TvPages& pages,
                            const gn::Address& server, const Q2TvRelayConfig& cfg, int64_t now_us);
// Every millisecond or so: the watcher, the broadcast, the node, the face.
void q2_tv_relay_update(Q2TvRelay& r, int64_t now_us);
void q2_tv_relay_close(Q2TvRelay& r);

}  // namespace shooters_edge::net
