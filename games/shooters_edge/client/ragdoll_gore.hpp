// BODIES TORN FROM THEIR OWN MODELS (r_gore, the modern look under v_ragdoll_gibs): a limp body
// that bursts is cut where the blow struck (app/gore_cut.hpp) instead of being swapped for the
// game's gib models. A round tears off the bone nearest it; a blast tears off as many as its damage
// reaches; the lightning gun's arc slices the body on a plane along the beam. Each piece becomes a
// limp body of its own, a copy of the body with the joints to the other pieces let go, drawn in
// another of its model's spare frames with the rest of the mesh folded away, and pushed off by the
// blow; its openings are closed by caps of rim, flesh, bone and marrow drawn in the cap model.
//
// - THE CAP MODEL (`gore_cap_model`): kGoreCapUnits units of five triangles (one cap edge: two
//   triangles rim to flesh, two flesh to bone, one bone to marrow, in app/gore_cut.cpp's order),
//   every corner its own vertex, its skin a band of the four layers; only spare frames, two a
//   capped piece (kGoreCapSlots at once), written as the pieces move.
// - KEPT kGoreKeepS, then dropped with their slots.
//
// ge:summary r_gore: a bursting limp body torn from its own model into limp pieces with caps
// ge:keywords r_gore gore tear slice ragdoll pieces caps cap-model flesh bone tear_ragdoll
// ge:keywords gore_cap_model write_caps v_ragdoll_gibs tear_points gore_points gore_cap_layer
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "render/morph.hpp"
#include "shooters_edge/client/figure_box.hpp"
#include "shooters_edge/client/ragdolls.hpp"

namespace shooters_edge::client {

inline constexpr uint32_t kGoreCapUnits = 64;  // cap edges a piece shows, at most
inline constexpr uint32_t kGoreCapVerts = kGoreCapUnits * 15;
inline constexpr uint32_t kGoreCapSlots = 24;  // pieces capped at once
inline constexpr double kGoreKeepS = 20;       // a torn piece lies this long
inline constexpr double kGorePushShare = 0.6;  // a torn-off piece's push: the burst's speed times

// The cap model: geometry, skin and kGoreCapSlots * 2 spare frames.
ge::render::MorphModel gore_cap_model();

// The body `r.bodies[i]` torn by `hit` (the hardest blow of those that burst it, `damage` theirs)
// at `t`: its pieces made limp bodies of their own beside it (it stays the first). False: nothing
// torn (a cut that leaves one piece, no spare frames free), the body left whole.
bool tear_ragdoll(Ragdolls& r, size_t i, const LimpBlow& hit, double damage, double t);

// tear_ragdoll for a body drawn from its points (LimpPoints: Quake III's figures), its skin's
// triangles `tris`: as many pieces as the cut makes (kGoreMostPieces at most), none in a model's
// spare frames; each drawn by the game from `gore_points`, every piece's entity -1.
bool tear_points(Ragdolls& r, size_t i, std::span<const uint32_t> tris, const LimpBlow& hit,
                 double damage, double t);
// A torn body drawn from its points, as it lies now (world m): its skin's vertices and their
// directions (the folded-away ones in its middle, out of sight), and its caps' triangles, three
// corners each, each corner's layer `gore_cap_layer(its place in caps)`.
void gore_points(const Ragdoll& b, std::span<const uint32_t> tris,
                 std::vector<ge::core::Vec3>& verts, std::vector<ge::core::Vec3>& normals,
                 std::vector<ge::core::Vec3>& caps);
// The layer of a cap's corner by its place in a piece's cap triangles: 0 the cut's rim, 1 flesh,
// 2 bone, 3 marrow.
uint8_t gore_cap_layer(size_t corner);
// The caps of `b` posed into its cap slot's frame `flip` of the cap model (its CPU copy and, with a
// device, the GPU's), about `b.place`.
void write_caps(ge::gpu::Device* device, const ge::render::Morph* morph, Ragdolls& r,
                const Ragdoll& b, uint32_t flip);

// The torn piece `b`'s box and number (no entity's, its own while it lies); false: it has no
// points.
bool piece_box(const Ragdoll& b, FigureBox& out);
// The torn pieces as the liquids meet them (figure_box.hpp: flesh, each its own number), those
// whose first point `near` keeps, added to `out`.
void gore_figures(const Ragdolls& r, bool (*near)(const void* ctx, const double at[3]),
                  const void* ctx, std::vector<FigureBox>& out);

}  // namespace shooters_edge::client
