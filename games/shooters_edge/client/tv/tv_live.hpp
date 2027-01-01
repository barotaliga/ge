// A LIVE BROADCAST PLAYED AS A GROWING DEMO (docs/hub.md § Watching in a browser; docs/tv.md § The
// watcher): a TV node's stream (engine/tv/node.hpp's `Watch`) turned into the recording the demo
// player reads, the web viewer's and the window's alike.
//
// THE STREAM is a replay file version 2 growing a block a second; each call unpacks the whole
// blocks it has not unpacked (demo_v2.hpp's `unpack_more`) onto the recording. The recording opens
// once `kLiveLead` blocks are in hand, so the player starts a little behind what has come and does
// not stall at once; after that each block grows the open demo. The player that runs out before
// the next block holds its last frame (`tv_live_hold`) until the broadcast ends.
//
// A MATCH OF EVERY PLAYER (a Quake III Arena server's broadcast, or its TV node's on the engine's
// wire) is no recording: the game module that knows the stream reads it as one player's eye
// (`ClientModule::live_eye`), written as the game's own recording as the blocks come, and the
// viewer changes the eye with `demo_track <slot>` or the track keys.
//
// THE WINDOW'S END (`TvWatch`): a UDP socket and a TV client (engine/tv/net_link.hpp) joined to
// the node, `se -tv <host:port>` (the hub's `<game>://tv/<node>/<stream>` link through the CLI).
//
//   TvWatch w{node};   every frame: tv_watch_feed(w, t, now_us, why) (or tv_watch_start, then
//   tv_watch_frame), then the paced player's step, held: tv_live_hold(w.live, w.client.watch, ...)
//
// ge:summary A live TV broadcast played as a growing demo: the web viewer's and the window's
// ge:keywords tv live broadcast watch growing-demo unpack_more lead hold tv_watch tv-client
// ge:keywords starts-in countdown waiting-line before-first-block
// ge:keywords se-tv open-in-the-game live-eye eye q3 demo_track
// ge:skill net replay
// ge:test tests/shooters_edge_tv_live_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/tv/live_commands.hpp"
#include "tv/net_link.hpp"
#include "tv/node.hpp"

namespace shooters_edge::client {

// Blocks in hand before a live broadcast starts playing (each one second of the match).
inline constexpr int64_t kLiveLead = 2;

struct TvLive {
  DemoUnpacker unpacker;
  // A broadcast that is no recording (Quake III Arena's match of every player): a game module's
  // reader of one player's eye in the unpacker's place (`ClientModule::live_eye`). The demo's
  // `track` (demo_track, the track keys) picks the eye; the change shows from the blocks not yet
  // in hand, a second or two on.
  std::unique_ptr<LiveEye> eye;
  LiveCommands commands;                     // its players' commands, when the server gives them
  const ClientModule* eye_module = nullptr;  // whose it is: asked first to read what the eye gives
  bool probed = false;                       // the modules were asked for an eye reader
  std::vector<uint8_t> opening;              // the recording before it opens (`kLiveLead` blocks)
  bool open = false;                         // the recording is the demo's and grows there
  int64_t opened = 0;  // which broadcast it is, a number no other opened here has (0: not open)
};

enum class TvLiveTake : uint8_t {
  waiting,  // not open yet: the header or the lead to come
  opened,   // opened this call: `t.demo` (and `t.start`) at its start, `t.active` set
  playing,  // open, grown by what came
  failed,   // `line` says why in a player's words, `error` the detail
};
// What `watch` holds that `live` has not taken, unpacked onto the demo (`t.demo` once open).
TvLiveTake tv_live_take(TvLive& live, const ge::tv::Watch& watch, Timedemo& t, std::string& line,
                        std::string& error);
// The paced player's step while live: an end before the broadcast ended holds the last frame (the
// next block has not come), so it is a frame; after the end it is the end.
TimedemoStep tv_live_hold(const TvLive& live, const ge::tv::Watch& watch, TimedemoStep step,
                          Timedemo& t);

// What a viewer with no picture yet is told, in the middle of the screen: when the broadcast starts
// (engine/tv/starts.hpp), what the node says keeps it (`tv_notice`), or what it waits for with a
// node that says nothing of it; "Starting" from the first block until the lead is in hand. "" once
// it is open, and when it failed (the caller says why). Called every frame, `now_ms` the viewer's
// own clock.
std::string tv_waiting_line(const TvLive& live, ge::tv::Watch& watch, int64_t now_ms);

// What the node last told the viewers who wait for a picture (a line of its own chat, with no one's
// name to it): why there is none yet. "": nothing.
std::string tv_notice(const ge::tv::Watch& watch);

// The window's end of a broadcast: `node` names it; the link opens on the first feed.
struct TvWatch {
  explicit TvWatch(std::string at = {}) : node(std::move(at)) {}
  std::string node;                                   // host:port ("": none)
  bool asked() const { return on || !node.empty(); }  // joined, or to be on the first feed
  ge::net::Transport socket;
  ge::tv::TvClient client;
  TvLive live;
  bool on = false;
};
// Joins the TV node at `node` ("host:port"; 27900 when no port). False with the reason when the
// address does not read or the socket does not open. `now_us` is the clock the frames go on with.
bool tv_watch_start(TvWatch& w, const std::string& node, int64_t now_us, std::string& error);
// One frame of the link, then what came onto the demo. `opened` hands the caller `t` to start
// playing (paced, heard, active).
TvLiveTake tv_watch_frame(TvWatch& w, Timedemo& t, int64_t now_us, std::string& line,
                          std::string& error);
// The window's whole frame of it: the link opened on the first call when `w.node` names one, the
// frame taken, the demo made paced, heard and smooth, named the broadcast. False with the player's
// words in `why` when the broadcast cannot be watched (the window ends the demo with them); true
// with nothing to do when no broadcast is asked for or after it stopped.
bool tv_watch_feed(TvWatch& w, Timedemo& t, int64_t now_us, std::string& why);
// The link let go; a later feed does nothing.
void tv_watch_stop(TvWatch& w);

}  // namespace shooters_edge::client
