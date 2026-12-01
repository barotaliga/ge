// A map file as the mod server plays it (bsp_map.hpp).
//
// ge:summary Reads a map file into the mod server's MapSpec and answers its vis hook from the map
// ge:keywords bsp map read_bsp_map use_map_sets pvs phs vis cluster
// ge:skill shooter progs brush
// ge:test tests/shooters_edge_bsp_map_test.cpp
#include "shooters_edge/server/bsp_map.hpp"

#include <cstring>

#include "brush/read.hpp"

namespace shooters_edge::server {

namespace br = ge::brush;
namespace sh = ge::shooter;

namespace {

static_assert(sizeof(sh::Vec3f) == 3 * sizeof(float) && ClusterMemo::kSize == 1u << 10);

int32_t cluster_at(BspMap& b, sh::Vec3f p) {
  uint32_t k[3];
  std::memcpy(k, &p, sizeof k);
  const uint32_t h = (k[0] * 0x9e3779b1u ^ k[1] * 0x85ebca77u ^ k[2] * 0xc2b2ae3du) >> 22;
  ClusterMemo& m = b.memo;
  if (m.held[h] && m.key[h][0] == k[0] && m.key[h][1] == k[1] && m.key[h][2] == k[2])
    return m.cluster[h];
  const float at[3] = {p.x, p.y, p.z};
  const int32_t c = b.map.leaves[br::leaf_at(b.map, at)].cluster;
  std::memcpy(m.key[h], k, sizeof k);
  m.cluster[h] = c;
  m.held[h] = true;
  return c;
}

bool map_sets(void* ctx, sh::Vec3f from, sh::Vec3f to, bool see) {
  BspMap& map = *static_cast<BspMap*>(ctx);
  const br::Map& m = map.map;
  const int32_t a = cluster_at(map, from), b = cluster_at(map, to);
  return see ? br::cluster_sees(m, a, b) : br::cluster_hears(m, a, b);
}

}  // namespace

bool read_bsp_map(std::span<const uint8_t> bytes, const std::string& name, BspMap* out,
                  MapSpec* spec, std::string& error) {
  *out = BspMap{};
  std::string why;
  if (!br::read_bsp(bytes, &out->map, &why)) {
    error = "read_bsp_map: maps/" + name + ".bsp: " + why;
    return false;
  }
  br::build_phs(&out->map);
  spec->name = name;
  spec->entities = out->map.entity_text;
  if (out->map.family != br::Family::v29 && out->map.family != br::Family::bsp2) {
    // A family whose maps carry brushes, not clip hulls: its rules trace the brushes of the map
    // read whole. The spec views the map in `out` (no ownership): the caller keeps `out` alive and
    // in place while the rules run, as it does for the hulls' models.
    spec->brushes = std::shared_ptr<const br::Map>(std::shared_ptr<const br::Map>{}, &out->map);
    return true;
  }
  if (!sh::bsp_world(out->map, &out->world, &why)) {
    error = "read_bsp_map: maps/" + name + ".bsp: " + why;
    return false;
  }
  spec->models = out->world.models;
  return true;
}

bool bsp_file_bounds(std::span<const uint8_t> bytes, sh::Vec3f& mins, sh::Vec3f& maxs,
                     std::string& error) {
  br::Map m;
  if (!br::read_bsp(bytes, &m, &error)) return false;
  if (m.models.empty()) {
    error = "the file has no models";
    return false;
  }
  const br::Model& w = m.models[0];
  mins = {w.mins[0], w.mins[1], w.mins[2]};
  maxs = {w.maxs[0], w.maxs[1], w.maxs[2]};
  return true;
}

void use_map_sets(RulesCommon& s, const BspMap& map) {
  s.vis = &map_sets;
  s.vis_ctx = const_cast<BspMap*>(&map);
}

}  // namespace shooters_edge::server
