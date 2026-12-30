// MAPS THE HUB LACKS (docs/hub.md § Watching in a browser, MAPS THE HUB LACKS): a demo, a live
// match, a join or a Play page needs `maps/<map>.<ending>` and nothing mounted beside the viewer
// holds it. The game may fetch it from the web map sources it is set up with (`HubSpec::
// map_backends`, `map_wanted`, `map_step`); the engine says where the fetched maps go, asks for a
// lacking map and lays a notice on the page while it comes.
//
// THE SETTINGS: `hub_map_backends_<game>` for each game the hub plays (`HubSpec::games`), or
// `hub_map_backends` for a hub of one game: a text the engine hands the game unread at start, with
// the folder it writes the maps into, `<viewer>/fetched-<game>` (`fetched` for a hub of one game),
// made here. That folder is a subfolder of the viewer's, so the content packs mount it
// (content.hpp).
//
// THE NOTICE (`map_gate`): for the maps a pack lacks, the game is asked in turn; a map on its way
// makes the page wait ("Fetching the map <map> from <source>: <k> kB so far") and refresh each
// second; a map that came makes the caller build the pack again; one that failed, or a game with
// no source, leaves the page as it was with a line saying the hub does not have the map and why. A
// record that does not say which game it is of is asked of every game the hub plays, in order.
//
// Only a map's own name reaches the game: letters, digits, '_', '-', '+' and '.', no folder.
//
// ge:summary Maps the hub lacks: the game's web map sources started, asked, and the page's notice
// ge:keywords hub map-backends map-fetch fetched missing-map map_wanted map_step map_gate
// ge:keywords hub_map_backends fetched-folder lacking-map map_fetch_lines map-fetch-log
// ge:keywords map_asked asks-cap
// ge:skill net
// ge:test tests/hub_map_backends_test.cpp
#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "hub/spec.hpp"

namespace ge::hub {

// The folder a game's fetched maps are written into: `<viewer>/fetched-<game>`, or
// `<viewer>/fetched` when `game` is "".
std::string fetched_dir(const std::string& viewer_dir, std::string_view game);
// Whether `map` is a name the game may be handed: 1 to 64 letters, digits, '_', '-', '+', '.',
// not starting with '.'.
bool map_fetch_name_ok(std::string_view map);
// The map a content path names (`maps/<map><ending>` for one of the spec's `map_endings`, any
// case), or "" when it names none or the name is not one to hand on.
std::string map_of_path(const HubSpec& spec, std::string_view path);

// Each game's text handed to `HubSpec::map_backends` with its folder (made here); one line a game
// that refused, or whose folder could not be made, and one for a text naming no game of the hub.
// `texts` is keyed by game ("" for a hub of one game). Nothing when the game has no such hook.
std::vector<std::string> map_backends_start(const HubSpec& spec,
                                            const std::map<std::string, std::string>& texts,
                                            const std::string& viewer_dir);

struct MapGate {
  MapWant state = MapWant::none;  // the first lacking map's: fetching wins, then ready
  std::string map;                // ... its name
  std::string html;               // the page's notice ("" none); fetching: the loading line
  int refresh_s = 0;              // fetching: the page asks again after this
  int64_t bytes = 0, total = 0;   // fetching: the bytes come, and the file's (0 unknown)
};

// The notice for the maps a pack lacks (`missing`, map names), the game asked for each in turn.
// `ready` when every one has come (the caller makes the pack again); `fetching` when one is on its
// way; else the line for the first one the hub does not have (failed with its reason, or none).
MapGate map_gate(const HubSpec& spec, std::string_view game,
                 const std::vector<std::string>& missing);

// THE SAME FOR A PAGE THAT ASKS BY ADDRESS (`/content/map/<map>.files`, content.hpp): what the game
// says of `map`, no notice made. The name is the visitor's own, so the sources are asked for at
// most `kAsksEach` maps new to the hub in `kAsksEveryS` seconds; past that `failed`, with why.
inline constexpr size_t kAsksEach = 30;
inline constexpr int64_t kAsksEveryS = 600;
MapWanted map_asked(const HubSpec& spec, std::string_view game, const std::string& map,
                    int64_t unix_s);

// THE PICTURES' MAPS: a match on the front page shows its map's picture, which is drawn from the
// map, so the map of a live match that the content lacks is fetched before anyone opens the page:
// one at a time, each asked for once. Called every turn of the hub's loop.
class Stills;   // stills.hpp
struct Poller;  // poller.hpp
struct MapsAhead {
  std::string game, map;        // on its way ("" none)
  std::set<std::string> asked;  // "<game>/<map>"
  int64_t next_us = 0;
};
void maps_ahead(MapsAhead& a, const HubSpec& spec, const Poller& p, const Stills& stills,
                int64_t now_us);

// THE LOG: every map `map_gate` finds on its way is followed until it is in or has failed, one
// line each for the hub's log ("fetching the map aerowalk of q1 from maps.example.org", "the map
// aerowalk of q1 fetched: 1234 kB", "the map x of q1 could not be fetched: why"). `map_fetch_lines`
// asks the game again for each map still on its way (at most once a second) and hands over the
// lines made since the last call; the hub's loop prints them. One log for the process.
std::vector<std::string> map_fetch_lines(const HubSpec& spec, int64_t now_us);
// The log emptied (tests).
void map_fetch_log_reset();

}  // namespace ge::hub
