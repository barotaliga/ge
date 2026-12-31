// A LEVEL FOR QUAKE III ARENA SERVED, OUT OF A MAP FILE: the map read once into the three things
// a served match is started on (q3_serve.hpp's `q3_serve_level`): its collision (the map's
// brushes and curved patches swept by the game's own trace rules, each brush model in its
// entity's frame), its entity text, and its visibility (clusters, and the areas doors join).
// The level owns all three, so it must outlive the match served on it.
//
// ge:summary A served Quake III Arena level read out of a map file: collision, entities, sight
// ge:keywords q3 serve level map-file bsp real-map collision entity-text visibility
// ge:keywords q3_serve_read_level q3_serve_start q3servelevel
// ge:skill net shooter bsp
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/server/q3_map_level.hpp"

namespace shooters_edge::net {

// The level a match is served on: the map level (games/q3/server/q3_map_level.hpp).
using Q3ServeLevel = server::Q3MapLevel;

// Reads the map file `bytes` as level `name` (q3_read_map_level).
inline bool q3_serve_read_level(std::span<const uint8_t> bytes, std::string_view name,
                                Q3ServeLevel& out, std::string& error, bool remix = false,
                                std::string_view script = {}) {
  return server::q3_read_map_level(bytes, name, out, error, remix, script);
}
// Starts `level` on the server (false with `serve.fault` when the rules cannot start on it).
bool q3_serve_start(Q3Serve& serve, const Q3ServeLevel& level);

}  // namespace shooters_edge::net
