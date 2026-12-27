// THE FILES A DEMO DRAWS FROM (docs/hub.md § Watching in a browser): what the hub's content pack
// for a demo holds (engine/hub/content.hpp, `HubSpec::demo_files`). The demo is read through once:
// every level's map (`maps/<map>.bsp`, and its coloured light `maps/<map>.lit` when a pack has
// one), every model and sound its precache lists name (the map's own inline models left out), and
// what any picture of this game needs whatever the demo holds: the palette and colour map, the
// player's head and gibs, the thrown and fired models the effects draw, and the particle effects.
//
// WHAT EACH GAME'S PICTURE READS is its own row (page_files.hpp): the files every picture needs,
// and what its recordings' lists stand for (a model's folder with its skins, a player's figure).
//
// A MAP NAMES FILES IN TURN (`content_needs`), asked when the hub has found the map in its packs:
// a map that keeps its textures outside names each one's file (`textures/<name>.wal`); one whose
// surfaces name materials, every picture its game's scripts draw them with; and a map of an earlier
// game, its own sky box's six faces (`env/<sky><side>`).
//
// ge:summary The content paths a demo needs: its maps, precached models and sounds, the basics
// ge:keywords demo content files precache models sounds map hub content-pack demo_files
// ge:keywords q2 dm2 wal textures content_needs file_needs
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "vfs/search.hpp"

namespace shooters_edge::client {

// `demo` (a recording, packed or a replay file) read into the names it needs, lower case and
// sorted. False with the reason when it does not open.
bool demo_files(std::span<const uint8_t> demo, std::vector<std::string>& names, std::string& error);

struct GameAdapter;

// What any picture of `game` needs whatever is shown (its row's basics, page_files.hpp, and every
// weapon a player may hold), appended to `out`.
void game_basics(const GameAdapter& game, std::vector<std::string>& out);

// The files `name` (its `bytes`, read from `files`) draws from in turn, appended to `more`
// (`HubSpec::file_needs`; above).
void content_needs(std::string_view name, std::span<const uint8_t> bytes,
                   const ge::vfs::SearchPath& files, std::vector<std::string>& more);

}  // namespace shooters_edge::client
