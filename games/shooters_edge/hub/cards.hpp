// THE HUB'S MATCH CARDS, THE GAME'S HALF (docs/hub.md § Match cards): what Shooter's Edge's hub
// gives the engine's card (engine/hub/card.hpp) and its stills (engine/hub/stills.hpp) to draw a
// classic game's match the way the game shows it:
//
// - **the game** of a record: the server's `*game` key (q1/net/qw_game.cpp: `q1` or `q2`). A server
//   found by the browse seldom sends one, so `hub_browse_query` writes the game its masters list;
// - **the content**: the hub's `--content` folder holds each game's install under its id, laid out
//   as the game's own folder is (`<content>/q1/id1/pak0.pak`, `<content>/q2/baseq2/pak0.pak`),
//   opened through the game's own search path (client/files.hpp);
// - **the board's look**: the game's own glyph sheet (`conchars`, from the packs, never enhanced)
//   and its board: Quake's frags on a box of the player's colour with the words in the plain set,
//   Quake II's frags bare with the words in its second (green) set;
// - **the still's camera** (`still_view`): the map's intermission spot as the game's rules pick it
//   (Quake's `info_intermission` by its `mangle`, Quake II's `info_player_intermission` by its
//   `angles`; the first one, so the still is the same every time), turned to the entity it names
//   as its `target` when it names one (a camera with no angles of its own, as many of Quake III
//   Arena's are), else the first deathmatch spawn, else the player's start, at the eye's height
//   over it, looking the way it faces;
// - **maps from elsewhere** (`hub_also_reads`): a map the content lacks is looked for in the folder
//   the hub's fetched maps of that game come into (map_fetch.hpp), loose or as its own pack.
//
// ge:summary Shooter's Edge's half of the hub's match cards: the game, its content, charset, camera
// ge:keywords hub match-card still intermission info_intermission info_player_intermission mangle
// ge:keywords conchars charset card-look game-of content hub_game_of still_view hub_card_look
// ge:keywords hub_browse_query browse hub_games
// ge:keywords camera-target target-position fetched-maps hub_also_reads open_hub_map also_read
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_cards_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "hub/card.hpp"
#include "net/server_list.hpp"
#include "net/status.hpp"
#include "shooters_edge/client/files.hpp"

namespace shooters_edge::hub {

using client::SearchPath;

// The classic game a record's match is of (its `*game`: "q1", "q2"); "" when it names none
// this program plays.
std::string hub_game_of(const ge::net::Status& s);

// The home game's server query for the hub's browse (`HubSpec::browse`), each status answer that
// names no game this program plays told as the home game's: a `*game` put before the answer's own
// keys, so a record made of the first of them keeps it. A query of no functions when this build's
// home game has none.
ge::net::ServerQuery hub_browse_query();

// The folder of `game`'s mode content (`HubLook::mode_folder`) mounted over `files`, for a file
// its own packs lack; false when the content has none.
bool add_hub_modes(std::string_view content, std::string_view game, SearchPath& files);
// `game`'s install under `content` opened into `out`. False with the reason.
bool open_hub_content(std::string_view content, std::string_view game, SearchPath& out,
                      std::string& error);

// `folder` holds maps of `game` too (`<folder>/maps/<map>.bsp`, or the map's own pack there): the
// engine's `HubStills::also_read`. The folder may be filled later. Any thread.
void hub_also_reads(std::string_view game, std::string_view folder);

// The file of `map` of `game`, out of its install under `content`, else out of the folder told of;
// `files` is what the map draws from. Empty with the reason when neither holds it.
std::vector<uint8_t> open_hub_map(std::string_view content, std::string_view game,
                                  std::string_view map, SearchPath& files, std::string& error);

// The board's look for `game` from its packs under `content`. False with the reason.
bool hub_card_look(std::string_view content, std::string_view game, ge::hub::CardLook& out,
                   std::string& error);

// Where a map's still is taken from, in the map's own frame (units, z up; degrees, pitch down
// positive), and which entity gave it.
struct StillView {
  float origin[3] = {0, 0, 0};
  float pitch = 0, yaw = 0;
  std::string from;  // "info_intermission", "info_player_deathmatch", ... ("" none: the centre)
};
StillView still_view(const ge::brush::Map& map);

}  // namespace shooters_edge::hub
