// A MAP FILE AS THE MOD SERVER PLAYS IT: a version 29 or BSP2 map read (kits/brush), its brush
// models built as the server traces them (genres/shooter/bsp_world.hpp), its entity lump as the
// entity text, and its visibility and hearing sets answering the server's `vis` hook.
//
// `read_bsp_map` fills a `BspMap` and the `MapSpec` `load_map` takes (name, models, entities);
// the spec's models point into the BspMap, so it must outlive the server that loads them (keep
// both together and never copy the BspMap once read). `use_map_sets` points the server's `vis`
// hook at the map: a point's set is its leaf's cluster's row of the PVS (`see`) or of the PHS,
// built at read; a point in a leaf with no cluster (solid, outside the map) sees and hears
// nothing, as the map's compiler left it.
//
// A map of a family that carries brushes instead of clip hulls (version 38) builds no hulls: the
// spec's `brushes` views the map in the BspMap, and the rules that trace brushes (Quake II's
// runner, q2/server/q2_server.hpp) play it.
//
// ge:summary A map file as the mod server plays it: read, its hulls and entities, its PVS and PHS
// ge:keywords bsp map load read_bsp_map use_map_sets pvs phs vis hearing entity-text models
// ge:keywords mapspec cluster leaf bsp_file_bounds model-bounds brushes version-38
// ge:skill shooter progs brush
// ge:test tests/shooters_edge_bsp_map_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "shooter/bsp_world.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

// A point's cluster remembered by the point's exact bits: a frame asks the same points again and
// again (each client's eye against every entity, every entity for every client), and a point's
// cluster never changes while the map is loaded. Direct mapped; a miss walks the map's tree.
struct ClusterMemo {
  static constexpr uint32_t kSize = 1024;  // a power of two
  uint32_t key[kSize][3] = {};
  int32_t cluster[kSize] = {};
  bool held[kSize] = {};
};

// The clusters a box touches, remembered by the box's exact bits as ClusterMemo's points are: most
// of a map's entities never move. A box in more than `kMost` clusters holds `kMost + 1`.
struct BoxMemo {
  static constexpr uint32_t kSize =
      4096;  // 2^12: a level's few hundred things seldom share a place
  static constexpr int kMost = 16;
  uint32_t key[kSize][6] = {};
  int32_t cluster[kSize][kMost] = {};
  uint8_t count[kSize] = {};
  bool held[kSize] = {};
};

// What the eye asked about last sees: a client's whole frame asks from one eye.
struct EyeMemo {
  uint32_t key[3] = {};
  std::vector<uint8_t> seen;  // empty: nothing held
};

struct BspMap {
  ge::brush::Map map;  // the PHS built
  ge::shooter::BspWorld world;
  // The vis hooks', one server's thread at a time.
  ClusterMemo memo;
  BoxMemo boxes;
  EyeMemo eye;
};

// Reads the map file `bytes` named `name` (the model list's "maps/<name>.bsp") into `out` and
// `spec`; false with the reason and the next step in `error`.
bool read_bsp_map(std::span<const uint8_t> bytes, const std::string& name, BspMap* out,
                  MapSpec* spec, std::string& error);

// A brush model file's own bounds (`bytes`: "maps/b_explob.bsp"): its first model's mins and maxs
// as stored; false with the reason in `error` when it does not read.
bool bsp_file_bounds(std::span<const uint8_t> bytes, sh::Vec3f& mins, sh::Vec3f& maxs,
                     std::string& error);

// The server's visibility and hearing sets answered by the map's.
void use_map_sets(RulesCommon& s, const BspMap& map);

}  // namespace shooters_edge::server
