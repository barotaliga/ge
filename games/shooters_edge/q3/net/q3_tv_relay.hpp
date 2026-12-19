// OUR TV FOR QUAKE III ARENA, END TO END (docs/tv.md): a match's broadcast (q3_tv.hpp, in the
// replay file version 2 as the server core writes it) taken from a source, held back by a
// delay, and shown to the game's own clients through the face (q3_tv_face.hpp).
//
//   our server's TV port -> the stream's blocks -> steps by their time + the delay -> face
//   a recording (.ged)   -> the same, round and round
//   a server of the game -> a spectator's snapshots as steps when they come + the delay -> face
//   a player's (.dm_68)  -> packed as a match of that one player, then the same
//
// A SERVER as the source is one of ours with its TV on (`sv_tvport`): the relay joins that node
// as a viewer on the engine's TV wire (engine/tv/net_link.hpp) and is sent the stream from the
// newest keyframe. What it adds to the server's own delay is `delay_s`. A link that closes, a
// stream that ends or a source silent for `quiet_s` is dialled again after `retry_s`.
//
// A SERVER OF THE GAME ITSELF as the source (`q3_tv_relay_watch`) has no TV port: the relay joins
// it as a spectator on the game's own protocol and asks to follow a player, again every two
// seconds while it rides with nobody. Each snapshot it is sent is one eye, shown as a match of
// the player it is of (q3_demo_convert.hpp), so every viewer rides where the relay rides; a
// viewer's fire, which asks the face for the next player, moves the relay's own ride on (once a
// second at most). A
// connection dropped or silent for `quiet_s` is joined again after `retry_s`.
//
// A RECORDING as the source is read whole; when its last step is shown it starts over as a new
// level, so viewers stay in. A player's own recording holds one eye: it is packed as a match
// whose one player is the recorder (q3_demo_convert.hpp), so every viewer rides with them and
// sees what they were sent.
//
// OUR OWN WINDOWS: with `config.wire` every step the face is shown is written again as a
// broadcast on the engine's TV wire (q3_tv_wire.hpp, `wire`), already behind by the delay, which
// the caller's node hands to game windows (`se -tv`) and the window plays through one player's
// eye of its choosing (client/tv_live.hpp).
//
// EACH STEP is played when its time in the stream, anchored at the first one seen, has come on
// the relay's clock plus the delay, so a file read at once and a stream that comes in second-long
// blocks both run at the match's own pace. The face is shown the match only when a step moved
// it; the passes between cost nothing.
//
// ge:summary Our TV for Quake III Arena: a server's broadcast or a recording, delayed, to the face
// ge:keywords q3 tv relay delay recording round-and-round tv-client stream blocks steps face
// ge:keywords q3_tv_relay_open q3_tv_relay_play q3_tv_relay_watch q3_tv_relay_update redial setv
// ge:keywords spectator follow stock-server single-view eye wire own-windows
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"
#include "shooters_edge/q3/net/q3_tv_face.hpp"
#include "shooters_edge/q3/net/q3_tv_wire.hpp"
#include "tv/net_link.hpp"

namespace shooters_edge::net {

struct Q3TvRelayConfig {
  Q3TvFaceConfig face;
  double delay_s = 15;  // added to whatever the source already holds back
  double retry_s = 5;   // a source lost is dialled again after this long
  double quiet_s = 15;  // a source that sends nothing this long counts as lost
  uint64_t seed = 1;
  std::string server_password;  // a server of the game that asks for one
  // The game's masters the face is listed with: a heartbeat to each when the face opens, when
  // its viewers go between none, some and full, on the game's own interval, and at the close.
  std::vector<ge::net::Address> masters;
  // What the face shows also written as a broadcast on the engine's TV wire (`Q3TvRelay::wire`,
  // q3_tv_wire.hpp), for our own game windows; set by `q3_tv_relay_serve_wire`.
  bool wire = false;
};

struct Q3TvRelay {
  Q3TvRelayConfig config;
  ge::net::Transport* up_port = nullptr;    // the caller's, to the server's TV port (a server)
  ge::net::Transport* face_port = nullptr;  // the caller's, the viewers'
  ge::net::Address server;
  std::unique_ptr<ge::tv::TvClient> up;
  std::vector<uint8_t> file;  // a recording played round and round (empty: a server)
  // A server of the game itself: the relay's own seat on it, and the eye's match as last told.
  std::unique_ptr<Q3Join> watch;
  Q3TvState eye_last, eye_now;
  std::vector<Q3TvLine> eye_lines;
  int64_t follow_asked_us = 0, moved_us = 0;
  int64_t eye_snapshots = 0, follow_asks = 0;
  uint64_t switches_seen = 0;  // the face's count of viewers' asks for another player, as acted on

  // The stream so far and how much of it is read into steps.
  std::vector<uint8_t> stream;
  bool have_header = false;
  bool eye_keyed = false;           // the seat's first snapshot went out as a keyframe
  ge::replay::StreamHeader header;  // the stream's tracks, kept from its first bytes
  size_t at = 0;
  struct Step {
    int64_t time_ms = 0;
    bool keyframe = false;
    std::vector<uint8_t> bytes;
  };
  std::deque<Step> steps;
  bool anchored = false;
  int64_t anchor_stream_ms = 0, anchor_clock_ms = 0;

  Q3TvState state;  // the match as the viewers see it
  bool started = false;
  Q3TvFace face;
  Q3TvWire wire;  // with `config.wire`: the match as the face shows it, on the engine's wire
  std::unique_ptr<ge::tv::TvHost> wire_host;  // the node our windows join (`serve_wire`)
  std::string wire_error;                     // why that node stopped taking the broadcast
  ge::gen3::Beats beats;

  int64_t now_us = 0;  // this frame's clock
  int64_t last_bytes_us = 0, retry_at_us = -1;
  int64_t dials = 0, steps_shown = 0, shows = 0;
  int64_t rounds = 0;            // times a recording was played to its end
  std::string error;             // the source cannot be shown: why
  std::vector<std::string> log;  // what happened, in the operator's words; the caller clears
};

// A relay of the TV node at `server`, its face on `face_port`.
void q3_tv_relay_open(Q3TvRelay& relay, ge::net::Transport& up_port, ge::net::Transport& face_port,
                      const ge::net::Address& server, const Q3TvRelayConfig& config,
                      int64_t now_us);
// A relay of a server of the game itself at `server` (its game port), watched as a spectator.
void q3_tv_relay_watch(Q3TvRelay& relay, ge::net::Transport& up_port, ge::net::Transport& face_port,
                       const ge::net::Address& server, const Q3TvRelayConfig& config,
                       int64_t now_us);
// A recording played round and round on `face_port`. False with `error` when the bytes are not
// a recording of a Quake III Arena match, one of our servers' or a player's own.
bool q3_tv_relay_play(Q3TvRelay& relay, ge::net::Transport& face_port,
                      std::span<const uint8_t> recording, const Q3TvRelayConfig& config,
                      std::string& error);
// Our own game windows served too, on `port` (the engine's TV wire, `se -tv`): every step the
// face is shown, broadcast again (q3_tv_wire.hpp). After the open, play or watch.
void q3_tv_relay_serve_wire(Q3TvRelay& relay, ge::net::Transport& port, int max_viewers);
// One frame: the source, the steps due, the viewers.
void q3_tv_relay_update(Q3TvRelay& relay, int64_t now_us);
// The masters told the face is going (one last heartbeat; they ask and get no answer).
void q3_tv_relay_close(Q3TvRelay& relay, int64_t now_us);
// A line for the operator: the source, the match's time, the viewers.
std::string q3_tv_relay_status(const Q3TvRelay& relay);

}  // namespace shooters_edge::net
