// OUR TV FOR A GAME ON kits/gen3, END TO END (docs/tv.md): a match's broadcast (gen3/tv.hpp, in the
// replay file version 2 as the server core writes it) taken from a source, held back by a
// delay, and shown to the game's own clients through the face (gen3/tv_face.hpp).
//
//   our server's TV port -> the stream's blocks -> steps by their time + the delay -> face
//   a recording (.ged)   -> the same, round and round
//   a server of the game -> a spectator's snapshots as steps when they come + the delay -> face
//   a player's own       -> packed as a match of that one player, then the same
//
// A SERVER as the source is one of ours with its TV on (`sv_tvport`): the relay joins that node
// as a viewer on the engine's TV wire (engine/tv/net_link.hpp) and is sent the stream from the
// newest keyframe. What it adds to the server's own delay is `delay_s` (`setv`: nothing
// unless told, net/tv_delay.hpp). A link that closes, a stream that ends or a source silent for
// `quiet_s` is dialled again after `retry_s`; a stream that has not begun is not silent: the
// server holds its first block back by its own delay, and a dead link closes by itself.
//
// A SERVER OF THE GAME ITSELF as the source (`gen3_tv_relay_watch`) has no TV port: the relay joins
// it as a spectator on the game's own protocol and asks to follow a player, again every two
// seconds while it rides with nobody. Each snapshot it is sent is one eye, shown as a match of
// the player it is of (gen3/tv_demo.hpp), so every viewer rides where the relay rides; a
// viewer's fire, which asks the face for the next player, moves the relay's own ride on (once a
// second at most). A
// connection dropped or silent for `quiet_s` is joined again after `retry_s`.
//
// A RECORDING as the source is read whole; when its last step is shown it starts over as a new
// level, so viewers stay in. A player's own recording holds one eye: it is packed as a match
// whose one player is the recorder (gen3/tv_demo.hpp), so every viewer rides with them and
// sees what they were sent.
//
// OUR OWN WINDOWS: with `config.wire` every step the face is shown is written again as a
// broadcast on the engine's TV wire (gen3/tv_wire.hpp, `wire`), already behind by the delay, which
// the caller's node hands to game windows (`se -tv`) and the window plays through one player's
// eye of its choosing (client/tv/tv_live.hpp).
//
// EACH STEP is played when its time in the stream, anchored at the first one seen, has come on
// the relay's clock plus the delay, so a file read at once and a stream that comes in second-long
// blocks both run at the match's own pace. The face is shown the match only when a step moved
// it; the passes between cost nothing.
//
// THE GAME comes in as `C`: what the face asks (gen3/tv_face.hpp), and
//   static constexpr const char* kId, *kTitle;          // "q3", "Quake III Arena"
//   static constexpr std::string_view kRecordedGame;    // "quake3", the word a recording's header
//                                                       // names it by; left out, kId is that word
//   static constexpr std::string_view kHeartbeatWord;   // what its masters are sent
//   static constexpr std::string_view kFollowNext;      // a spectator's ask for the next player
//   static std::string seat_info(const std::string& name, const std::string& password);
//                                       // the user info of the relay's own seat: a spectator
//   static int rider(const Player&);    // the slot a snapshot's state is of
//   static bool riding(const Player&);  // it is a player followed, not the seat itself
//   static void eye(const ServerStream&, const Snapshot&, int player, TvState<Tv>& out);
//   static bool from_demo(recording, std::vector<uint8_t>& stream, std::string& error);
//                                       // the two of its gen3/tv_demo.hpp conversion
// The templates are defined in gen3_tv_relay_impl.hpp: a game includes it in one file and
// instantiates them.
//
// ge:summary Our TV for a game on gen3: a server's broadcast or a recording, delayed, to the face
// ge:keywords gen3 tv relay delay recording round-and-round tv-client stream blocks steps face
// ge:keywords gen3_tv_relay_open gen3_tv_relay_play gen3_tv_relay_watch gen3_tv_relay_update redial
// ge:keywords setv spectator follow stock-server single-view eye wire own-windows
// ge:skill gen3 net replay
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/browse.hpp"
#include "gen3/packs.hpp"
#include "gen3/tv_face.hpp"
#include "gen3/tv_wire.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/net/gen3_host.hpp"
#include "shooters_edge/net/tv_delay.hpp"
#include "shooters_edge/net/tv_pages.hpp"
#include "tv/net_link.hpp"

namespace shooters_edge::net {

struct Gen3TvRelayConfig {
  ge::gen3::TvFaceConfig face;
  double delay_s = kTvDelayS;  // added to whatever the source already holds back
  double retry_s = 5;          // a source lost is dialled again after this long
  double quiet_s = 15;         // a source that sends nothing this long counts as lost
  uint64_t seed = 1;
  std::string server_password;  // a server of the game that asks for one
  // The seat's packs for the level a server that checks files tells (gen3_tv_packs.hpp); none: it
  // has none to prove.
  std::function<void(std::string_view system_info, ge::gen3::PackList& packs)> packs_for;
  // The game's masters the face is listed with: a heartbeat to each when the face opens, when
  // its viewers go between none, some and full, on the game's own interval, and at the close.
  std::vector<ge::net::Address> masters;
  // What the face shows also written as a broadcast on the engine's TV wire (`Gen3TvRelay::wire`,
  // gen3/tv_wire.hpp), for our own game windows; set by `gen3_tv_relay_serve_wire`.
  bool wire = false;
};

template <class C>
struct Gen3TvRelay {
  Gen3TvRelayConfig config;
  ge::net::Transport* up_port = nullptr;    // the caller's, to the server's TV port (a server)
  ge::net::Transport* face_port = nullptr;  // the caller's, the viewers' (unopened: pages alone)
  ge::net::Address server;
  std::unique_ptr<ge::tv::TvClient> up;
  std::vector<uint8_t> file;  // a recording played round and round (empty: a server)
  // A server of the game itself: the relay's own seat on it, and the eye's match as last told.
  std::unique_ptr<Gen3Join<typename C::End>> watch;
  ge::gen3::TvState<typename C::Tv> eye_last, eye_now;
  std::vector<ge::gen3::TvLine> eye_lines;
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

  ge::gen3::TvState<typename C::Tv> state;  // the match as the viewers see it
  bool started = false;
  ge::gen3::TvFace<C> face;
  ge::gen3::TvWire
      wire;  // with `config.wire`: the match as the face shows it, on the engine's wire
  std::unique_ptr<ge::tv::TvHost> wire_host;  // the node our windows join (`serve_wire`)
  TvPages* pages = nullptr;                   // the caller's node browsers join (`serve_pages`)
  TvNotice wire_notice;                       // what our windows wait for (the pages': theirs)
  std::string wire_error;                     // why one of those nodes stopped taking the broadcast
  ge::gen3::Beats beats;

  int64_t now_us = 0;  // this frame's clock
  int64_t last_bytes_us = 0, retry_at_us = -1;
  int64_t dials = 0, steps_shown = 0, shows = 0;
  int64_t rounds = 0;            // times a recording was played to its end
  std::string error;             // the source cannot be shown: why
  std::vector<std::string> log;  // what happened, in the operator's words; the caller clears
};

// A relay of the TV node at `server`, its face on `face_port`.
template <class C>
void gen3_tv_relay_open(Gen3TvRelay<C>& relay, ge::net::Transport& up_port,
                        ge::net::Transport& face_port, const ge::net::Address& server,
                        const Gen3TvRelayConfig& config, int64_t now_us);
// A relay of a server of the game itself at `server` (its game port), watched as a spectator.
template <class C>
void gen3_tv_relay_watch(Gen3TvRelay<C>& relay, ge::net::Transport& up_port,
                         ge::net::Transport& face_port, const ge::net::Address& server,
                         const Gen3TvRelayConfig& config, int64_t now_us);
// A recording played round and round on `face_port`. False with `error` when the bytes are not
// a recording of a match of the game, one of our servers' or a player's own.
template <class C>
bool gen3_tv_relay_play(Gen3TvRelay<C>& relay, ge::net::Transport& face_port,
                        std::span<const uint8_t> recording, const Gen3TvRelayConfig& config,
                        std::string& error);
// Our own game windows served too, on `port` (the engine's TV wire, `se -tv`): every step the
// face is shown, broadcast again (gen3/tv_wire.hpp). After the open, play or watch.
template <class C>
void gen3_tv_relay_serve_wire(Gen3TvRelay<C>& relay, ge::net::Transport& port, int max_viewers);
// The same broadcast to browsers and our windows through `pages` (net/tv_pages.hpp), which holds
// the match back itself, so a page says how long is left before it starts.
template <class C>
void gen3_tv_relay_serve_pages(Gen3TvRelay<C>& relay, TvPages& pages) {
  relay.config.wire = true;
  relay.pages = &pages;
}
// One frame: the source, the steps due, the viewers.
template <class C>
void gen3_tv_relay_update(Gen3TvRelay<C>& relay, int64_t now_us);
// The masters told the face is going (one last heartbeat; they ask and get no answer).
template <class C>
void gen3_tv_relay_close(Gen3TvRelay<C>& relay, int64_t now_us);
// A line for the operator: the source, the match's time, the viewers.
template <class C>
std::string gen3_tv_relay_status(const Gen3TvRelay<C>& relay);

}  // namespace shooters_edge::net
