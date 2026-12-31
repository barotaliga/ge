// THE HUB'S WATCH, THE GAME'S HALF (docs/hub.md § Live broadcasts): which servers `setv` can put on
// a page, and what it is started with for one (engine/hub/relays.hpp).
//
// - **A relay carries the match**: `setv` takes the relay's stream and broadcasts it on our TV wire
//   and to browsers as the match of that server (games/q1/net/qw_relay_web.hpp), with no delay of
//   its own: the relay holds the match back. A relay named by its host's name is looked up by
//   `setv` as it starts, never by the hub.
// - **None does** (`RelayAsk::direct`): `setv` joins the server itself as a spectator and
// broadcasts
//   what it sees, behind the match by our TV's delay (net/tv_delay.hpp). That takes a game whose TV
//   node shows a watched server to browsers (`NetModule::tv_watch_web`), and a
//   server open to all (no password). A server that checks its players' files is shown those of the
//   install the hub draws from (`--content`, net/gen3_tv_packs.hpp).
//
// ge:summary How the hub starts setv to show a match in a page, and which servers it can watch
// ge:keywords hub watch relay_args hub_watches watch-server direct spectator setv broadcast relay
// ge:skill net
// ge:test tests/shooters_edge_hub_watch_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "hub/relays.hpp"
#include "net/status.hpp"

namespace shooters_edge::hub {

// Where a server's map is found, for the `setv` that watches it and is asked for its checksum: the
// home game's fetched folder, the packs beside it, and the web sources (`hub_map_backends_<game>`).
struct WatchMapPlaces {
  std::vector<std::string> folders;
  std::string sources;
};
// The places from one game's map backend, handed over as the hub starts; another game's is no use.
void watch_map_places(WatchMapPlaces& p, std::string_view game, std::string_view sources,
                      const std::string& fetched_dir);
// `setv`'s arguments for `ask`; none when it cannot carry the match.
std::vector<std::string> relay_args(const ge::hub::RelayAsk& ask, const WatchMapPlaces& maps = {});
// Whether `setv` can join the server of this record and show it in the page
// (`HubSpec::watch_server`).
bool hub_watches(const ge::net::Status& s);

}  // namespace shooters_edge::hub
