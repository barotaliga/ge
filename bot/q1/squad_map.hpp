// THE SQUAD'S MAP: the map file the server names, read from the player's own packs into what the
// nav and the mirror need (the brush map, its clip hulls, the spec's models and entity text), with
// none of the game's client or server code. The window's bot view makes its own drawn map off the
// kept bytes (`file`).
//
// ge:summary The squad's map file read into its brush map, clip hulls and spec, without the game
// ge:keywords squad-map read_squad_map map-file clip-hulls map-spec bsp-world standalone-bots
// ge:skill bots shooterbots
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "shooter/bsp_world.hpp"
#include "shooter/map_spec.hpp"

namespace shooters_edge::net {

struct SquadMap {
  std::string name;           // "dm2"
  std::vector<uint8_t> file;  // the map file's bytes
  ge::brush::Map map;
  ge::shooter::BspWorld world;  // the clip hulls (maps of clip hulls; empty for maps of brushes)
  ge::shooter::MapSpec spec;    // its models point into `world`, its brushes into `map`
};

// Reads `bytes` (the map `name`) into `out`, which must stay in place while the spec is used.
// False (and `error`, naming the file and what failed) when the file is damaged.
bool read_squad_map(std::span<const uint8_t> bytes, const std::string& name, SquadMap& out,
                    std::string& error);

}  // namespace shooters_edge::net
