// A FALLEN BODY'S MESH AS IT LIES NOW, whoever draws it: its skin carried by its bones, cut where
// it came apart, and what was inside it laid bare at each stump. The vertex-model pass writes it
// into its buffers (fallen_draw.hpp); Quake III Arena's drawer into its frame's meshes
// (q3_fallen.hpp).
//
//   if (cut_fallen(body, shape)) ...;   // its triangles are others now
//   carry_fallen(body, shape, pose);    // and its vertices, wherever it moved
//
// ge:summary A fallen body's triangles as torn now and its vertices as it lies, for any drawer
// ge:keywords ragdoll fallen cut_fallen carry_fallen fallen-shape fallen-pose stump gib weld
// ge:keywords fallen_in_sight cluster cull
// ge:skill render shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "ragdoll/carve.hpp"
#include "shooters_edge/client/figures/fallen.hpp"

namespace shooters_edge::client {

// The room for all of a body's stumps laid bare. A finer model's are drawn with every other column
// of their vertices, or every third and so on, until they fit.
inline constexpr uint32_t kFallenStumpVerts = 14000;
inline constexpr uint32_t kFallenStumpIndices = 72000;

// Its triangles, by how it is torn.
struct FallenShape {
  uint32_t body = 0;  // Fallen::serial of whose it is; 0: nobody's
  uint32_t cut = 0, hangs = 0;
  bool bare = false;  // `raw` and `index` made
  ge::ragdoll::Raw raw;
  ge::ragdoll::RawIndex index;
  std::vector<uint8_t> through;  // the model's own triangles a cut goes through now, 1 each
  std::vector<uint32_t> stumps;  // the stump vertices drawn, by their carving's number
  std::vector<uint32_t> stump_index;
  std::vector<uint32_t> coarse;  // each stump vertex's stand-in, by its number among the stumps'
  bool torn() const { return bare && !index.skin.empty(); }
};

// Its vertices, in the body's frame (out_of_body): the model's own, then the cuts'; and those of
// the stumps shown, by FallenShape::stumps.
struct FallenPose {
  std::vector<ge::core::Vec3> at, normal;
  std::vector<ge::core::Vec3> inner, inner_normal;
};

// Whether some of `b` lies in a cluster of `sight` (a bit each, bsp::clusters_seen_from): one
// that lies in none is behind walls from every view `sight` holds, and need not be worked out. A
// map with no visibility hides nothing.
bool fallen_in_sight(const Fallen& b, const ge::bsp::Map& map, std::span<const uint8_t> sight);
// `s` made `b`'s, its triangles as `b` is torn now. False when they were already.
bool cut_fallen(const Fallen& b, FallenShape& s);
// The skin's triangles: the model's own until it is torn.
std::span<const uint32_t> skin_triangles(const Fallen& b, const FallenShape& s);
// Each stump vertex shown's place in the picture of flesh (carve.hpp's flesh_texture), two each.
void stump_corners(const Fallen& b, const FallenShape& s, std::vector<float>& uv);
// `b` as it lies now. `at` holds the carving's inner vertices too past the skin's: read the
// first `normal.size()`.
void carry_fallen(const Fallen& b, const FallenShape& s, FallenPose& out);

}  // namespace shooters_edge::client
