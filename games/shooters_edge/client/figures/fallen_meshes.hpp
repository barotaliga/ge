// THE DEAD AS MESHES OF A MATERIAL DRAWER, whichever game's they are: every fallen body
// (fallen.hpp) a frame may see, as it lies, put into the frame's list of meshes in its figure's own
// materials. What a game of the third generation draws its dead with; the vertex-model pass has
// fallen_draw.hpp. Who falls, and from which pose, is each game's own (q3_fallen.hpp).
//
//   meshes.read(things_read);                    // once a map: the picture of flesh
//   room += FallenMeshes::room(largest_figure);  // before the draw is made
//   meshes.draw({f, bodies, list, most, eyes, own, own_shown}, [&](const Fallen& b) {
//     return FallenDress{&looks[b.look]};        // each body's figure, null: not drawn
//   });
//   for (const FallenMeshes::Drawn& d : meshes.drawn()) ...;   // whose shadow each throws
//
// - WHAT IS DRAWN of a body: its figure's own surfaces first, as they were, with the triangles a
//   cut goes through folded away, so what is pinned to the skin (its wounds) stays where it is;
//   then the cut triangles; then what is inside, laid bare.
// - WHAT A GAME MAY ASK FOR (`FallenDress`, `FallenMeshRules`): surfaces left out, the body drawn
//   again over itself in flames, its light read higher up, an even light all round in place of the
//   map's (`Frame::ambient`: a night scope's). None of it is looked at when not asked for.
// - KEPT: a body's meshes are built again when it is torn or dressed otherwise, placed again when
//   it moved, lit again when the light on it changed, and else handed over as they were.
//
// ge:summary Fallen bodies as meshes of a frame's material list, for every third-generation game
// ge:keywords ragdoll fallen fallen-meshes corpse stump flesh placed-mesh entity-light kept
// ge:skill render shooter
// ge:test tests/shooters_edge_fallen_meshes_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "bsp/app/grid_light.hpp"
#include "bsp/app/material_draw.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/figures/fallen.hpp"
#include "shooters_edge/client/figures/fallen_shape.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {

// A figure whose parts are joined into one mesh (the one its bones were worked out from,
// fallen_makeup.hpp), as its surfaces are drawn.
struct FallenLookMeshes {
  struct Surface {
    uint32_t material = 0;
    uint32_t first_vertex = 0, vertices = 0, first_index = 0, indices = 0;
  };
  std::vector<Surface> surfaces;    // the drawn ones
  std::vector<int32_t> surface_of;  // each triangle's row above, -1: not drawn
  std::vector<float> st;            // two a vertex
};

// The body drawn once more over itself in one flat colour: what burns on it, or plays over it.
struct FallenOver {
  uint32_t material = 0;
  uint8_t colour[4] = {255, 255, 255, 255};
  float rise[3] = {0, 0, 1};  // `PlacedMesh::rise`
};

// How one body is drawn in this frame.
struct FallenDress {
  const FallenLookMeshes* look = nullptr;  // null: it is not drawn
  // A surface's, 1: it is not drawn (a hat he fell without). Empty: every one is. What it covers is
  // the body's all the same.
  std::span<const uint8_t> left_out = {};
  std::span<const FallenOver> over = {};  // each needs room of its own, and is left out without it
};

// How a game's dead are drawn, the same for every body.
struct FallenMeshRules {
  float fog_radius = 40;  // units round a body's middle: what of it a fog volume may hold
  float light_up = 0;     // its light is read this many units over its middle
  float least_light = 1;  // times the small even light is added (grid_light.hpp)
  // What a body's cuts and stumps come to over its figure's own mesh, at most.
  uint32_t torn_vertices = 12000, torn_indices = 56000;
};

class FallenMeshes {
 public:
  // The picture of flesh joined to the read's scene.
  void read(const ThingsRead& r);
  explicit FallenMeshes(const FallenMeshRules& rules = {}) : rules_(rules) {}
  // What the bodies may add to a frame, `figure` being the largest figure's and `over` the most
  // times a body is drawn over itself.
  static ge::bsp::app::MeshRoom room(const ge::bsp::app::MeshRoom& figure,
                                     const FallenMeshRules& rules = {}, uint32_t over = 0);

  struct Frame {
    const ThingsFrame& f;
    const FallenBodies& bodies;
    ge::gen3::MeshList& list;
    const ge::bsp::app::MeshRoom& most;  // what `list` may hold
    const ge::gen3::FrameEyes& eyes;
    // The viewer's entity (the game's number), whose body is seen only through a portal or a
    // mirror unless `own_shown`.
    int32_t own = -1;
    bool own_shown = false;
    // The light from all round, a level 0 to 255, in place of the map's; under 0: the map's.
    float ambient = -1;
  };
  void draw(const Frame& at, const std::function<FallenDress(const Fallen&)>& dress);

  struct Drawn {
    uint32_t first = 0, count = 0;  // its meshes in the list, the figure's own surfaces first; what
                                    // is drawn over it follows them and is not counted
    int32_t entity = -1;            // the game's number of whose it is; -1: nobody's any more
    uint32_t serial = 0;
  };
  // The last `draw`'s, until `clear`.
  std::span<const Drawn> drawn() const { return drawn_; }
  void clear() { drawn_.clear(); }

 private:
  // One body's meshes as last built.
  struct Kept {
    FallenShape shape;
    const FallenLookMeshes* look = nullptr;
    std::vector<uint8_t> left_out;
    uint32_t moved = 0;
    std::vector<FallenLookMeshes::Surface> parts;
    std::vector<uint32_t> of;  // each skin vertex drawn: the shape's; the stumps' follow
    std::vector<ge::bsp::app::SceneVertex> vertices;
    std::vector<uint32_t> indices;
    ge::bsp::app::EntityLight light;
  };
  void build(const Fallen& b, const FallenDress& dress, Kept& k) const;
  void place(const Fallen& b, Kept& k);

  FallenMeshRules rules_;
  int32_t flesh_ = -1;      // the material of what is inside
  std::vector<Kept> kept_;  // by place
  std::vector<Drawn> drawn_;
  // Scratch.
  std::vector<ge::bsp::app::SceneVertex> over_;
  std::vector<uint8_t> sight_, sight_through_;  // a bit a cluster: what the frame's views see
  FallenPose pose_;
};

}  // namespace shooters_edge::client
