// WHAT STANDS BETWEEN A TILE AND A LAMP. A shaft is the space every line from a spot of the tile to
// a spot of the lamp runs through; the tree is walked once for the faces inside it, and then:
// - none: the tile is lit whole by that lamp, with no ray sent;
// - some: each point's rays are tried against those few faces alone, not the world's.
// So a shadow edge is never missed between two samples, and open floor costs one walk.
//
// ge:summary A shaft from a tile to a lamp: the faces inside it, and the share of the lamp each
// ge:summary point sees
// ge:keywords relight shaft shaft-culling occluder visibility soft-shadow penumbra area-light
// ge:keywords samples cutout holes foliage
// ge:skill render perf
// ge:test tests/relight_field_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "bake/trace.hpp"
#include "relight/lattice.hpp"

namespace ge::relight {

inline constexpr float kLift = 0.01f;  // m: rays start this far off their face

// Faces as nine rows of numbers, so a ray meets eight at a time.
struct FaceRows {
  std::vector<float> row[9];  // corner xyz, first edge xyz, second edge xyz
  void clear() {
    for (auto& r : row) r.clear();
  }
  size_t size() const { return row[0].size(); }
  void add(const float* prim) {
    for (int k = 0; k < 9; k++) row[k].push_back(prim[k]);
  }
};

struct Blockers {
  FaceRows solid;
  FaceRows cut;               // faces with holes: a ray that meets one asks its picture
  std::vector<uint32_t> tri;  // each cut face's place in the tree's leaf order
  const bake::Bvh* tree = nullptr;
  void clear() {
    solid.clear();
    cut.clear();
    tri.clear();
  }
  bool empty() const { return solid.size() == 0 && cut.size() == 0; }
};

// Whether one of the first `count` faces crosses the line from `o` along `d` within (t0, t1), t in
// d's lengths. `last` is the caller's, 0 to begin with: where the last crossing was, tried first.
bool blocked(const FaceRows& b, size_t count, size_t& last, const float o[3], const float d[3],
             float t0, float t1);
// Whether a face with holes stops the line, where its picture is.
bool blocked_by_cut(const Blockers& b, const float o[3], const float d[3], float t0, float t1);
// The nearest crossing's t, or t1.
float nearest_block(const Blockers& b, const float o[3], const float d[3], float t0, float t1);

struct ShaftLamp {
  float pos[3];
  float radius;
};

enum class Seen : uint8_t { hidden, edged, whole };

// The share of the lamp each used point of the tile sees (`share`, kPoints x kPoints; 1 where not
// used), with `samples` points over the lamp where an edge falls, each sent from its own place
// within `round` m of the point. `scratch` is reused.
Seen lamp_seen(const bake::Bvh& tree, const Sheet& sheet, const TilePoints& points,
               const ShaftLamp& lamp, int samples, float round, Blockers& scratch, float* share);

// The faces within `reach` of the tile, on the side it turns to.
void faces_near(const bake::Bvh& tree, const Sheet& sheet, const TilePoints& points, float reach,
                Blockers& out);

}  // namespace ge::relight
