// THE VIEWER'S ARGUMENTS (docs/hub.md § Watching in a browser): what the hub's Watch and Demo
// pages hand a game's web viewer as `Module.arguments` (engine/hub/watch.hpp writes them), read
// into one struct. The same words on every platform, so the reading is tested natively.
//
//   --demo=<url>      a demo to play, fetched from the hub (`/d/ab/<sha256>.ger`)
//   --run=<url>       a run of a game on the play contract watched again (M56j): its input log
//                     (`.inputs` text, play/inputs.hpp), played off the game's own simulation
//   --film=<url>      a film (movie/pack.hpp): its `.gesz`, fetched whole and drawn live, with the
//                     files its games need in the page's pack (`guest_prefix` below)
//   --view=<name>     with --run, the camera it is watched from (a view the game names)
//   --tv=ws://h:p/    a live broadcast's TV node, its WebSocket (with --stream)
//   --stream=<n>      the broadcast's stream on that node
//   --play=<map>      a game played on the page on that map (M56i): the game's own server runs in
//                     the viewer, the player at the canvas's keys and mouse
//   --bots=<n>        with --play, the bots that join the player, 0..15 (3 by default)
//   --join=<url>      a game server played on from the page (M56i2): the WebTransport endpoint's
//                     URL (`https://h:p/play?to=<server host:port>`), whose datagrams the
//                     forwarder sends on to that server as UDP; or its WebSocket's
//                     (`ws://h:p/play?to=...`, M56i5), the way in for a browser without
//                     WebTransport; both may be given, to the same server, WebTransport first
//   --cert=<hex>      with --join, the endpoint's certificate by its SHA-256 (64 hex digits)
//   --preview         the game stands still on a map, drawn with the visitor's settings (the hub's
//                     Settings page, hub/settings_preview.hpp); takes no keys and no mouse
//   --map=<map>       with --preview, the map
//   --pack=<url>      a content pack the world is drawn from, fetched; repeated, in mount order
//   --game=<id>       which of the hub's games this is ("q2"), from a hub that shows several: the
//                     viewer opens that game's own files and asks for its maps under its name
//   --finer           the pack's finer files taken too (web/finer.hpp): the page starts on the
//                     plain ones and these replace them as they come
//   --speed=<x>       the demo's pace, 0..20 (1 by default)
//
// One of --demo, --run, --film, --tv, --play, --join and --preview is needed. A word the viewer
// does not know is refused with its name, so a hub that hands a newer viewer's words to an older
// one says which.
//
// ge:summary The web viewer's arguments from the hub's page: the demo, the broadcast, a map to
// ge:summary play, the packs
// ge:keywords web viewer arguments module-arguments demo tv stream pack speed parse_viewer_args
// ge:keywords film gesz guest_prefix guest-game mixed-games
// ge:keywords preview settings-preview map
// ge:keywords run input-log view watch-again game-id
// ge:keywords play bots play-in-browser join join-ws cert webtransport server-certificate-hashes
// ge:skill net
// ge:test tests/web_viewer_args_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::web {

inline constexpr double kMostSpeed = 20;
inline constexpr int kMostBots = 15;

// A film may borrow figures from other games than the one it is played in. Their files lie in the
// page's pack under this, each game's in a folder of its own: `guests/q3/models/...`.
inline std::string guest_prefix(std::string_view game) {
  return "guests/" + std::string(game) + "/";
}

struct ViewerArgs {
  std::string demo;                // the demo's URL ("": none)
  std::string run;                 // a run's input log's URL ("": none)
  std::string film;                // a film's pack's URL ("": none)
  std::string view;                // with `run`: the view it is watched from ("": the game's first)
  std::string tv;                  // the TV node's WebSocket URL ("": none)
  uint32_t stream = 0;             // with `tv`
  std::string play;                // the map a game is played on ("": none)
  int bots = 3;                    // with `play`
  std::string join;                // the endpoint's URL a server is played through ("": none)
  std::string join_ws;             // the forwarder's WebSocket URL to the same server ("": none)
  std::string join_to;             // the server they name (`to=`), "host:port"
  std::string cert;                // with `join`: the certificate's hash, 64 hex digits
  bool preview = false;            // the settings' preview, on `map`
  std::string map;                 // with `preview`
  std::vector<std::string> packs;  // the content packs' URLs, in mount order
  std::string game;                // the game's id ("": the page's hub shows one)
  bool finer = false;              // the pack's finer files wanted
  double speed = 1;
};

// `args` (argv without the program's name) read into `out`. False with the word at fault and what
// the viewer takes.
bool parse_viewer_args(std::span<const std::string_view> args, ViewerArgs& out, std::string& error);

}  // namespace ge::web
