// `secli map pack`: a map and the files it names gathered into its map pack
// (engine/vfs/map_pack.hpp, classic/content/map_pack_build.hpp), written beside where the map
// is: `maps/<name>.pak`.
//
//   map pack <name>        one map: the plan (packed, installed, missing), then the pack written
//   map pack --all         every map the game folders hold as a loose file
//   --dry-run              the plan alone, nothing written
//   --remove-loose         afterwards delete the loose files the packs took: with a name, the
//                          map's own (itself and the files beside it); with --all, every file a
//                          pack took, and only when every map packed
//
// Files of the game's own archives are never packed (they are installed content); a need no place
// holds is listed as missing and the pack is built without it.
//
// ge:summary secli map pack: a map and what it names packed beside it; a maps folder repacked
// ge:keywords secli map-pack map-pak repack maps-folder remove-loose dry-run run_map_pack
// ge:skill agent-interface classic vfs
// ge:test tests/shooters_edge_cli_map_pack_test.cpp
#pragma once

#include <string>

#include "cli/game/gamecli.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::cli {

// The command's body over the install `basedir`, its game folder `game` and the game's content
// row; the Spec's row finds those as the window does.
int run_map_pack(ge::gamecli::Ctx& ctx, const std::string& basedir, const std::string& game,
                 const ge::classic::content::Profile& content);

ge::gamecli::CommandFlags map_pack_flags();

}  // namespace shooters_edge::cli
