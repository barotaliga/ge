// A QUAKE III ARENA LEVEL OUT OF A MAP FILE: the map read once into what both a server and a
// client's hosted game module trace against: its collision (the map's brushes and curved patches
// swept by the game's own trace rules, each brush model in its entity's frame), its entity text,
// and its visibility (clusters, and the areas doors join). The level owns all three, so it must
// outlive whatever traces on it. A match served starts on it (games/q3/net/q3_serve_level.hpp); a
// mod's own client game traces through it (games/q3/client/q3_game_screen.hpp).
//
// ge:summary A Quake III Arena level read out of a map file: collision, entities, sight
// ge:keywords q3 level map-file bsp real-map collision entity-text visibility q3_read_map_level
// ge:keywords q3maplevel hosted-cgame-traces remix foreign-map
// ge:skill shooter bsp
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"

namespace shooters_edge::server {

struct Q3MapLevel {
  std::string name;           // as clients are told it: "q3dm17"
  bool remixed = false;       // another game's map, its entities made these rules'
  int32_t file_checksum = 0;  // the map file's, for whoever asks (the owner fills it)
  ge::bsp::Map map;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  Q3Collide collide;
};

// Reads the map file `bytes` as level `name`. False with the reason, in a player's words,
// when the bytes are no map, or a map of another game's family. With `remix` (classic remix) a
// Quake or Quake II map is taken too: given brushes where it has none and its entities made these
// rules' (q3_foreign_map.hpp); a Return to Castle Wolfenstein map too, with its own `script`.
bool q3_read_map_level(std::span<const uint8_t> bytes, std::string_view name, Q3MapLevel& out,
                       std::string& error, bool remix = false, std::string_view script = {});

}  // namespace shooters_edge::server
