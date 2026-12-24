// THE CUT: a creature's mesh made ready to come apart at any joint, with what is inside it.
//
// WHERE IT CUTS. Every triangle whose corners lie on different parts is split once and for all
// where each joint between them crosses it: the corner parts, and any part the triangle only
// passes over (a coarse mesh's thigh is a ring at the hip and a ring at the knee, and still comes
// off as a thigh). The line is ragged, the same on both sides, so the halves fit.
//
// WHAT IS INSIDE. Each side of a cut is closed with a stump: torn skin, a rim of fat, muscle, and
// the bone, snapped off at its own length on one side and out of its socket on the other. A trunk
// shows its insides, a machine its works. The stumps use one small texture for every creature
// (flesh_texture), so a game draws them in one call with its own light.
//
// NOTHING UNTIL IT TEARS. A whole body draws its own mesh. The first tear makes the corpse's
// `Raw`, and after each tear `raw_index` lists the triangles as they are now: the creature's own
// where no torn joint crosses them, the split ones where one does, and the stumps laid bare.
//
// ge:summary Cuts a skinned mesh at its joints once a model: ragged seams, stumps with bone
// ge:keywords ragdoll gib gore tear dismember cut split triangle cap stump bone flesh seam texture
// ge:keywords limb severed
// ge:skill assets
// ge:test tests/ragdoll_carve_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "ragdoll/corpse.hpp"
#include "ragdoll/hide.hpp"

namespace ge::ragdoll {

// A vertex the cut added: a point of the creature's own triangle, held by one part.
struct CutVertex {
  std::array<uint32_t, 3> of{};   // the mesh's vertices it lies between
  std::array<float, 3> weight{};  // and how near each: its picture coordinates mix the same way
  uint8_t part = 0;
  uint8_t joint = kNoJoint;  // the joint whose seam it is on
};

enum class Inside : uint8_t { flesh, guts, works };

struct Stump {
  uint8_t joint = 0;  // the part below the joint
  uint8_t part = 0;   // the side this one closes
  Inside inside = Inside::flesh;
  float bone = 0;     // the bone's length out of it, times its radius; under 0 a socket
  uint32_t loop = 0;  // its rim: indices in `rim`, `points` of them
  uint32_t points = 0;
  uint32_t first = 0;               // its own vertices, counted from Carving::stump_verts
  uint32_t index = 0, indices = 0;  // its triangles in stump_index
};

struct Carving {
  uint32_t verts = 0;          // the creature's own
  std::vector<CutVertex> cut;  // the skin's added vertices, numbered on from `verts`
  std::vector<uint32_t> rim;   // the stumps' loops, as indices into `cut`
  std::vector<Stump> stumps;
  uint32_t stump_verts = 0;                    // the number of the stumps' first vertex
  std::vector<std::array<float, 2>> stump_uv;  // in flesh_texture, a stump's vertex each
  std::vector<uint32_t> stump_index;
  // The split triangles: for those of the mesh that some joint crosses.
  struct Split {
    uint32_t tri = 0;               // the mesh's triangle, by its number
    uint32_t joints = 0;            // a bit for each joint that crosses it
    uint32_t straps = 0;            // those whose last strip of skin it is in
    uint32_t first = 0, count = 0;  // its pieces' indices in `split_index`
  };
  std::vector<Split> splits;
  std::vector<uint32_t> split_index;
  std::vector<int32_t> split_of;  // for each triangle of the mesh its Split, or -1
  std::vector<uint32_t> tris;     // the mesh's own
  float outward = 1;              // which way its triangles wind: 1 anticlockwise from outside

  uint32_t total() const { return stump_verts + static_cast<uint32_t>(stump_uv.size()); }
};

// Once a model, beside its Hide: about a millisecond.
Carving carve(const Hide& hide, std::span<const uint32_t> tris, uint32_t seed = 1);

// One corpse's cut: the added vertices in their parts' frames. Made at its first tear.
struct Raw {
  std::vector<Vec3> own;  // from Carving::verts on
  std::vector<uint8_t> part;
  // The cut vertices alone: the part over the seam, its frame's place for them, and the parts of
  // their triangle's corners.
  std::vector<uint8_t> beside;
  std::vector<Vec3> across;
  std::vector<std::array<uint8_t, 3>> corner;
};
Raw lay_bare(const Carving& carving, const Hide& hide, const Pelt& skin);

// The triangles of a corpse as it is torn now. `source`: for each skin triangle the mesh's own it
// came from, so what is stuck to the skin stays with it.
struct RawIndex {
  std::vector<uint32_t> skin;
  std::vector<uint32_t> source;
  std::vector<uint32_t> stumps;
};
void raw_index(const Carving& carving, const Corpse& corpse, RawIndex& out);

// The added vertices as the corpse carries them now, into `out`: a place for every vertex, the
// first Carving::verts of them written by carry_skin before. A stump that no tear has laid bare
// waits at its part's centre.
void carry_raw(const Carving& carving, const Raw& raw, const Corpse& corpse, std::span<Vec3> out);

// The inside of a body: RGBA8, `kFleshSize` square, three bands from top to bottom (flesh, guts,
// works); across goes round the stump, down goes from the bone out to the skin.
inline constexpr int32_t kFleshSize = 192;
std::vector<uint8_t> flesh_texture(uint32_t seed = 1);

}  // namespace ge::ragdoll
