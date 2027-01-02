// WATCHING IN A BROWSER (docs/hub.md § Watching in a browser): the Watch and Demo pages that hold
// the game's web viewer, and the viewer's own files served beside them.
//
// - `/watch/{tv-node}/{stream}`: one live broadcast. The viewer's canvas fed by the TV node's
//   WebSocket (the node's status record names its web port, key `web`); the match's scoreboard
//   from the game server whose record lists the stream; the other live broadcasts by interest;
//   the button that opens it in the game (`<scheme>://tv/...`). A node that takes no browser
//   viewers, or a hub without a built viewer, gets the same page with the reason where the picture
//   would be. A CHANNEL is a TV node that broadcasts a playlist of recordings on a shared clock
//   (its record says `playlist`, docs/tv.md § A playlist on the air): its Watch page is stream 0,
//   named by the node, and says how to share the moment on the screen; `channels_html` lists the
//   channels for the front page.
// - `/demo/{sha256}`: one archived demo in the viewer, read by hash from the hub's own `/d/...`
//   path; the demo's map, players and length, Play (opens the game), Download, and its Map
//   (radar.hpp).
// - `/content/{sha256}.pak.zst`: a demo's content pack (content.hpp), which the Demo page hands the
//   viewer in place of every pack when the game names a demo's files.
// - `/play` and `/play/{map}` (a game with `HubSpec::map_files`, docs/hub.md § Playing in a
//   browser): the maps the packs beside the viewer hold, and a match on one played in the page
//   against `kPlayBots` bots by the player build (`<id>_play.js`: the viewer with the game's server
//   in it), handed the map's own content pack (content.hpp's `map_content`).
// - `/join/{host:port}`: a live game server played in the page by the player build's join mode,
//   through the forwarder `poller_page_forward` picks (its WebTransport port and certificate hash
//   from its record: `--join=https://<forwarder>:<port>/play?to=<server>`, `--cert=<hash>`), with
//   the pack of the server's map. A server's card shows Play here when such a forwarder exists.
// - `/viewer/{file}`: the viewer's files (`<id>_viewer.js`, its `.wasm`, its data) from the hub's
//   `--viewer=<dir>`, the build's `ge_add_web_viewer` output, and the content packs (`.pak`,
//   `.pk3`) the hub's operator puts beside it for the viewer to draw from, handed to it by name
//   order (`--pack=/viewer/<name>`). A name with a slash, `..` or another extension is refused.
//
// Under every picture stand two glyph buttons: Theatre (the picture as wide as the page, the scores
// below it; the browser remembers it for every page) and Fullscreen (Escape leaves it).
//
// The page's script is the few lines that start the viewer: the canvas and the arguments handed
// to it (`--tv=ws://...`, `--stream=`, `--demo=/d/...`, `--pack=`), the status line the viewer
// writes (`#viewer-status`: what is loading, or why there is no picture), then the viewer's
// loader. Every other part of the page is plain HTML, so the page reads the same with script off.
//
//   watch_path(node, stream)            the Watch page's path for a broadcast
//   viewer_built(site, spec)            the hub serves a viewer for this game
//   watch_answer(p, spec, target, now_us, site, out)   a Watch, Demo or viewer path answered
//
// ge:summary The hub's Watch, Demo and Play pages around the web viewer, and its files served
// ge:keywords hub watch demo page web-viewer canvas websocket tv viewer-files wasm loader
// ge:keywords theatre fullscreen
// ge:keywords watch_answer watch_path viewer_built player_built play-page play_page join-page
// ge:keywords join_page play-here channel playlist channels_html
// ge:skill net
// ge:test tests/hub_watch_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "hub/api.hpp"
#include "hub/pages.hpp"
#include "hub/poller.hpp"
#include "hub/spec.hpp"
#include "hub/waiting.hpp"

namespace ge::hub {

// The status key a TV node's record carries its WebSocket port in (tv/net_link.hpp writes it).
inline constexpr std::string_view kWebPortKey = "web";
// The status key a TV node that broadcasts a playlist carries its entries' count in.
inline constexpr std::string_view kPlaylistKey = "playlist";
// The status key a TV node carries the count of its playlists to browse in.
inline constexpr std::string_view kPlaylistsKey = "playlists";
// The bots a Play page's match seats beside the player.
inline constexpr int kPlayBots = 3;
// A pack beside the viewer is kept this long; its own files are asked about each time (ETag).
inline constexpr int kViewerMaxAgeS = 3600;

std::string watch_path(const net::Address& node, uint32_t stream);
// The channels (TV nodes with a playlist on the air) as a heading and a list of links to their
// Watch pages; "" when there is none.
std::string channels_html(const Poller& p);
// True when `site.viewer_dir` holds `<id>_viewer.js`.
bool viewer_built(const Site& site, const HubSpec& spec);
// True when `site.viewer_dir` holds `<id>_play.js`, the player.
bool player_built(const Site& site, const HubSpec& spec);
// The picture's place on a page (film_page.hpp's too): the viewer started with `args`, or
// `no_viewer`, the reason there is none (HTML). `content`: the only pack handed on (what a demo or
// a map needs, content.hpp); else every pack beside the viewer, then `last` ("" none) over them all
// (a live match's map from a folder). `play`: the player build.
std::string viewer_slot(const Site& site, const HubSpec& spec, const std::vector<std::string>& args,
                        const LoadingLook& look, const std::string& no_viewer,
                        const std::string& content = "", bool play = false,
                        const std::string& last = "");
// The viewer alone, started with `args` and drawing from the pack at `content`: the Settings page's
// preview of `game`'s `map` (settings_preview.hpp).
std::string preview_viewer(const Site& site, const HubSpec& spec, std::vector<std::string> args,
                           const std::string& game, const std::string& map,
                           const std::string& content);
// `/watch/...`, `/demo/...`, `/play...` or `/viewer/...` answered into `out`; false for any other
// path.
bool watch_answer(const Poller& p, const HubSpec& spec, std::string_view target, int64_t now_us,
                  const Site& site, Answer& out);

}  // namespace ge::hub
