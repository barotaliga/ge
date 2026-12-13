// A BODY TORN OR SLICED APART (r_gore, the modern look): a creature's own mesh, bound to its limp
// body (v_ragdoll), is cut where it was hit rather than swapped for the game's gib models, so what
// flies is a real arm, a real head, half a torso, each opened at the cut onto skin, fat, flesh and
// bone. Worked out here once for every game on the CPU, a pure function of the mesh, the cuts and
// the seed; the drawing and the pieces' flight are the client's.
//
// - **Tears** (rounds and blasts): a bone is torn off its parent at the joint nearest the hit
//   (`tear_bone`), it and every bone beyond it one piece. The edge is ragged: a vertex bound to
//   bones on both sides goes to the side its weights favour, each vertex's lean jittered by
//   `kGoreRagged` on the seed, and every triangle left joining two pieces is torn out.
// - **Slices** (the lightning gun's arc, the rail): one true plane through the hit, holding the
//   beam's line and set across the bone the beam passed nearest (`slice_plane`); triangles crossing
//   it are split exactly on it, so the cut is clean.
// - **Pieces**: the mesh's parts left joined after the cuts; the biggest not torn off is piece 0
//   and stays the body, the rest fly. Each piece's every opening is closed by a cap: the
//   cut's rim, a flesh ring (`kGoreFleshRing` of the way in), a bone ring (`kGoreBoneRing`) and the
//   marrow at its middle, facing out of the piece.
//
// ge:summary A creature's own mesh torn at a joint or sliced by a plane into pieces with caps
// ge:keywords r_gore gore tear slice cut joint ragged plane pieces cap flesh bone marrow skin
// ge:keywords tear_bone slice_plane gore_cut severed lightning rail
// ge:skill shooter
// ge:test tests/shooters_edge_gore_cut_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"

namespace shooters_edge::effects {

using GoreVec = ge::core::Vec3;

inline constexpr double kGoreRagged = 0.3;      // a torn vertex's lean, jittered by this either way
inline constexpr double kGoreFleshRing = 0.45;  // the flesh ring, this share of the way in
inline constexpr double kGoreBoneRing = 0.8;    // the bone ring
inline constexpr double kGoreTearDamage = 25;   // one blow at least this tears a bone off
inline constexpr int kGoreMostPieces = 12;      // more parts than this fold into the body

// The body as cut: its shape and each joint's place now (shape.joints of them, world).
struct GoreBody {
  const ge::ragdoll::Shape* shape = nullptr;
  std::span<const GoreVec> joint;
};

// The mesh as posed now: vertices (world), triangles (three indices each) and each vertex's bones.
struct GoreMesh {
  std::span<const GoreVec> verts;
  std::span<const uint32_t> tris;
  std::span<const ge::ragdoll::Bound> bound;
};

// Where the mesh is cut: bones torn off their parents (each at its first joint), and at most one
// plane (`slice`: the points with dot(p - at, normal) > 0 on its far side).
struct GoreCuts {
  std::span<const uint8_t> torn;
  bool slice = false;
  GoreVec at{0, 0, 0}, normal{0, 1, 0};
};

// What a cut vertex is: the mesh's skin, or a layer of a cap.
enum class GoreLayer : uint8_t { skin, rim, flesh, bone, marrow };

// One vertex of the cut mesh: a point on the mesh's edge `a`..`b` at `t` (a == b: the mesh's own
// vertex a), or a cap's ring point or middle (`at` alone says where). Every vertex keeps the mesh
// vertex `a` it leans on, so its skin binding and texture follow that one.
struct GoreVert {
  uint32_t a = 0, b = 0;
  float t = 0;
  uint8_t piece = 0;
  GoreLayer layer = GoreLayer::skin;
  GoreVec at{0, 0, 0};
};

struct GoreCut {
  int pieces = 1;
  std::vector<GoreVert> verts;
  std::vector<uint32_t> tris;       // three indices into verts each
  std::vector<uint8_t> tri_piece;   // one a triangle
  std::vector<uint8_t> bone_piece;  // one a bone of the shape: the piece that carries it
  int torn_tris = 0;                // triangles torn out at the ragged edges
  int caps = 0;                     // openings closed
};

// The bone torn by a round or blast at `at`: the one whose first joint is nearest it, a tie (the
// bones leaving the body's root) going to the bone whose length passes nearer.
int tear_bone(const GoreBody& body, const GoreVec& at);

// The plane a beam along `dir` (unit) slices through `at`: holding the beam's line, set across the
// bone it passed nearest. Fills `cuts.slice`, `at` and `normal`.
void slice_plane(const GoreBody& body, const GoreVec& at, const GoreVec& dir, GoreCuts& cuts);

// `mesh` cut by `cuts` on `seed`, into `out` (cleared first). With no cuts it is one piece, the
// mesh as it is.
void gore_cut(const GoreBody& body, const GoreMesh& mesh, const GoreCuts& cuts, uint32_t seed,
              GoreCut& out);

}  // namespace shooters_edge::effects
