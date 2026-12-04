// A LEVEL FOR QUAKE III ARENA SERVED, OUT OF A MAP FILE: the map read once into the three things
// a served match is started on (q3_serve.hpp's `q3_serve_level`): its collision (the map's
// brushes and curved patches swept by the game's own trace rules, each brush model in its
// entity's frame), its entity text, and its visibility (clusters, and the areas doors join).
// The level owns all three, so it must outlive the match served on it.
//
// ge:summary A served Quake III Arena level read out of a map file: collision, entities, sight
// ge:keywords q3 serve level map-file bsp real-map collision entity-text visibility
// ge:keywords q3_serve_read_level q3_serve_start q3servelevel
// ge:skill net shooter brush
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"

namespace shooters_edge::net {

struct Q3ServeLevel {
  std::string name;           // as clients are told it: "q3dm17"
  int32_t file_checksum = 0;  // the map file's, for whoever asks (the owner fills it)
  ge::brush::Map map;
  std::unique_ptr<ge::brush::BrushTracer> tracer;
  server::Q3Collide collide;
};

// Reads the map file `bytes` as level `name`. False with the reason, in a player's words,
// when the bytes are no map, or a map of another game's family.
bool q3_serve_read_level(std::span<const uint8_t> bytes, std::string_view name, Q3ServeLevel& out,
                         std::string& error);
// Starts `level` on the server (false with `serve.fault` when the rules cannot start on it).
bool q3_serve_start(Q3Serve& serve, const Q3ServeLevel& level);

}  // namespace shooters_edge::net
