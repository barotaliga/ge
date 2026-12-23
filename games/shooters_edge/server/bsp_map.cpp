// A map file as the mod server plays it (bsp_map.hpp).
//
// ge:summary Reads a map file into the mod server's MapSpec and answers its vis hook from the map
// ge:keywords bsp map read_bsp_map use_map_sets pvs phs vis cluster
// ge:skill shooter progs brush
// ge:test tests/shooters_edge_bsp_map_test.cpp
#include "shooters_edge/server/bsp_map.hpp"

#include <algorithm>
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

// How far round the eye the rows are joined: an eye on a leaf's edge, or predicted a little further
// than the server has it, sees from both sides.
constexpr float kEyeSlack = 8;

void clusters_of_box(BspMap& b, const float lo[3], const float hi[3], uint32_t h) {
  uint32_t leaves[64];
  const uint32_t found = br::box_leaves(b.map, lo, hi, leaves, 64);
  BoxMemo& m = b.boxes;
  int n = 0;
  for (uint32_t i = 0; i < std::min(found, 64u); i++) {
    const int32_t c = b.map.leaves[leaves[i]].cluster;
    if (c < 0 || std::find(m.cluster[h], m.cluster[h] + n, c) != m.cluster[h] + n) continue;
    if (n == BoxMemo::kMost) {
      n++;
      break;
    }
    m.cluster[h][n++] = c;
  }
  m.count[h] = static_cast<uint8_t>(found > 64 ? BoxMemo::kMost + 1 : n);
}

bool box_seen(void* ctx, sh::Vec3f eye, sh::Vec3f lo, sh::Vec3f hi) {
  BspMap& b = *static_cast<BspMap*>(ctx);
  const float from[3] = {eye.x, eye.y, eye.z};
  uint32_t eye_bits[3];
  static_assert(sizeof b.eye.key == sizeof eye_bits && sizeof eye_bits == sizeof from);
  std::memcpy(eye_bits, from, sizeof eye_bits);
  if (b.eye.seen.empty() || !std::equal(eye_bits, eye_bits + 3, b.eye.key)) {
    br::clusters_seen_from(b.map, from, kEyeSlack, b.eye.seen);
    std::memcpy(b.eye.key, eye_bits, sizeof eye_bits);
  }
  const float box[6] = {lo.x, lo.y, lo.z, hi.x, hi.y, hi.z};
  uint32_t k[6];
  std::memcpy(k, box, sizeof k);
  uint32_t h = 0;
  for (const uint32_t v : k) h = (h ^ v) * 0x9e3779b1u;
  h >>= 20;
  static_assert(BoxMemo::kSize == 1u << 12);
  BoxMemo& m = b.boxes;
  if (!m.held[h] || std::memcmp(m.key[h], k, sizeof k) != 0) {
    clusters_of_box(b, box, box + 3, h);
    std::memcpy(m.key[h], k, sizeof k);
    m.held[h] = true;
  }
  if (m.count[h] > BoxMemo::kMost) return true;
  const std::vector<uint8_t>& seen = b.eye.seen;
  return std::any_of(m.cluster[h], m.cluster[h] + m.count[h], [&](int32_t c) {
    const size_t at = static_cast<size_t>(c) >> 3;
    return at >= seen.size() || (seen[at] >> (c & 7) & 1) != 0;
  });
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
  s.vis_box = &box_seen;
  s.vis_ctx = const_cast<BspMap*>(&map);
}

}  // namespace shooters_edge::server
