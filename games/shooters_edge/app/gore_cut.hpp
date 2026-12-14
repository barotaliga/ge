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
//   beam's line and set across the bone the beam passed nearest (`slice_plane`); each piece's skin
//   is drawn to the plane exactly, the vertices beyond it next to the piece laid on it where their
//   edges cross it, so the cut is clean.
// - **Drawn from the mesh's own triangles**: no triangle is added or split. In each piece's pose
//   its own vertices stand where they are, the other pieces' vertices next to it are laid on the
//   cut (a slice's plane, a tear's ragged line halfway along the edges) and the rest are folded
//   into its middle, so one model drawn once a piece shows each piece alone.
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
inline constexpr double kGoreDome = 0.15;  // a cap's middle stands out by this share of its size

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
  // The most pieces it may break into (the spare frames a game has left for them), at most
  // kGoreMostPieces; the rest stays on the body.
  int most = kGoreMostPieces;
};

// What a mesh vertex is in one piece: its own skin, a rim vertex of a neighbouring piece laid on
// the cut where the piece's skin ends, or gone (folded into the piece's middle, out of sight).
enum class GoreRole : uint8_t { own, rim, gone };

// The layer a cap's vertex shows: the cut's rim, flesh, the ring of bone, the marrow.
enum class GoreLayer : uint8_t { rim, flesh, bone, marrow };

struct GoreCapVert {
  GoreVec at{0, 0, 0};
  GoreLayer layer = GoreLayer::rim;
  uint32_t near = 0;  // the mesh vertex it stands by (its bone is the cap's bone)
};

// One piece as drawn: every vertex of the mesh with its role and place at the cut's moment (the
// mesh's own triangles drawn over these places end where the piece's skin ends), and the caps
// that close its openings (triangles over `cap`, facing out of the piece).
struct GorePiece {
  std::vector<GoreRole> role;
  std::vector<GoreVec> at;
  std::vector<GoreCapVert> cap;
  std::vector<uint32_t> cap_tris;
  int caps = 0;
};

struct GoreCut {
  int pieces = 1;
  std::vector<uint8_t> vert_piece;  // a mesh vertex: the piece it is skin of
  std::vector<uint8_t> bone_piece;  // a bone of the shape: the piece that carries it
  std::vector<GorePiece> piece;
  int torn_tris = 0;  // triangles that joined two pieces (drawn by neither as skin)
  int caps = 0;       // openings closed, all pieces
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
