// THE BOT MAP A MATCH PLAYS ON (M83c phase 4b): the one the game's files hold beside the map when
// it was made from that very map file, otherwise one built from the map file itself and kept, so
// the bots play every map, shipped bot map or not.
//
// - **Which file fits**: a bot map names the checksum of the map file it was made from
//   (`Q3Aas::map_checksum`, `md4_word` of the whole file). One whose checksum is not the map's is
//   out of date (the map was rebuilt since), and is never taken.
// - **Built**: the space, the areas, the ways and the clusters in turn (q3_botmap_space.hpp,
//   q3_botmap_areas.hpp, q3_botmap_ways.hpp), from the map file as the game reads it, with the
//   bots' own movement settings and blast gear: a few seconds on a large map in a release build.
// - **Kept** under the key `botmaps/<map>-<checksum>-<recipe>.aas`: the recipe is a word over the
//   builder's version (`kQ3BotMapRecipe`, raised whenever a change makes other bot maps) and every
//   setting the build reads (the `phys_` and `rs_` ones) and the blast's reach, so a map rebuilt,
//   a builder changed or other movement settings make a new file, never take an old one.
// - **Read back**: what the match plays on is always the file's bytes read back, so a bot map
//   built now and the same one kept from before are one map, bit for bit.
//
// ge:summary The bot map a match plays on: the shipped one when it fits the map file, else one
// ge:summary built from the map and kept by its checksum
// ge:keywords q3 bot-map aas-build botmap map-start bot-map-cache map-checksum out-of-date
// ge:keywords q3_botmap_for q3_botmap_build q3_botmap_key m83c
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_botmap_movers.hpp"

namespace shooters_edge::server {

// The builder's version: raise it in any change that makes other bot maps from the same map, so
// the bot maps kept from before are built again.
<<<<<<< HEAD
inline constexpr int32_t kQ3BotMapRecipe = 3;
=======
inline constexpr int32_t kQ3BotMapRecipe = 2;
>>>>>>> origin/main

// Where a match's bot map comes from: the game's files by path, and the bot maps kept from
// earlier matches by key (no `keep_read`: nothing kept; no `keep_write`: nothing is kept).
struct Q3BotMapFiles {
  std::function<bool(const std::string& path, std::string& bytes)> read;
  std::function<bool(const std::string& key, std::string& bytes)> keep_read;
  std::function<bool(const std::string& key, const std::string& bytes)> keep_write;
};

// The game's files through `read`, with the bot maps kept as files under `folder` (empty: none
// kept), each written whole or not at all.
Q3BotMapFiles q3_botmap_files(std::function<bool(const std::string& path, std::string& bytes)> read,
                              const std::string& folder);

// How a match's bot map was found.
enum class Q3BotMapFrom : uint8_t {
  none,     // no map file to build from and no bot map that fits it
  shipped,  // the game's own beside the map, made from this map file
  kept,     // built in an earlier match and kept
  built,    // built now
};

// The key a bot map built from map `name` (its file's checksum `checksum`) with `settings` and
// `gear` is kept under.
std::string q3_botmap_key(std::string_view name, int32_t checksum, const Q3BotSettings& settings,
                          const Q3BotBlastGear& gear);

// The bot map of `map` (its file's checksum `checksum`) built into `out`, as its file's bytes in
// `bytes`; false with why when no space or no areas can be made of it.
bool q3_botmap_build(const ge::brush::Map& map, int32_t checksum, const Q3BotSettings& settings,
                     const Q3BotBlastGear& gear, Q3Aas& out, std::string& bytes,
                     std::string& error);

// The bot map map `name` plays on into `out`, found as the header says; `said` gets the lines a
// server prints about it (a bot map out of date, one built, one that could not be kept). Answers
// `none` with why in `error` when there is none.
Q3BotMapFrom q3_botmap_for(std::string_view name, const Q3BotMapFiles& files,
                           const Q3BotSettings& settings, const Q3BotBlastGear& gear, Q3Aas& out,
                           std::vector<std::string>& said, std::string& error);

}  // namespace shooters_edge::server
