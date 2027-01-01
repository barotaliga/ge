// QUAKE III ARENA'S FIGURES WITH THEIR FACES AND LIMBS MOVED by a film (Q3SceneFigure::moved,
// client/figures/moved_face.hpp). A figure here is three models hung together: its bones run
// through all three (q3_fallen.hpp's makeup), so its limbs are bent with the three joined, and the
// face is the head model's alone, cut fine, with its teeth and eye balls as one more surface.
//
//   looks.push_back(moved.read(r, files, look, "models/players/sarge/head.md3"));   // at load
//   on.moved = moved.wear(fig.entity, ...);                                         // each frame
//
// ge:summary Quake III's three-part figure with a film's expression and bent limbs, as vertices
// ge:keywords q3 q3-moved moved-face head limbs film face expression q3_parts_moved wear
// ge:skill shooter movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "morph/blend.hpp"
#include "shooters_edge/client/figures/moved_face.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"

namespace shooters_edge::client {

// A head cut fine: a model of one level whose last surface is its teeth, lashes and eye balls.
struct Q3HeadCut {
  std::shared_ptr<const ge::face::Face> face;
  ge::classic::content::Q3Model model;
  ge::classic::app::Q3ModelLook look;
  std::vector<uint32_t>
      corner;  // of the face's patch, a vertex of `model` (but the last surface's)
};

class Q3Moved {
 public:
  // The head of `files`, its model file `name`, cut for its face; null when no face is marked on
  // it. The teeth's and eyes' picture joins the read's scene.
  std::unique_ptr<Q3HeadCut> read(const ThingsRead& r,
                                  const ge::classic::content::Q3FigureFiles& files,
                                  const ge::classic::app::Q3FigureLook& look,
                                  std::string_view name);

  struct Figure {
    int32_t entity = 0;
    const ge::classic::content::Q3FigureFiles* files = nullptr;
    const Q3HeadCut* head = nullptr;
    const Makeup* body = nullptr;  // its bones; null: its limbs stay
    const ge::classic::Q3FigurePose* pose = nullptr;
    std::array<float, 3> origin{};
  };
  // `figure` as `moved` has it: good until the next call for the same entity.
  // `gun`: where its torso is for what its right hand holds, moved as the hand is.
  ge::classic::app::Q3PartsMoved wear(const Figure& figure, const MovedBody& moved,
                                      ge::morph::TagPose& gun);

 private:
  struct Worn {
    WornFace face;
    std::vector<float> at[3], directions[3], head_at, head_directions;
  };
  std::unordered_map<int32_t, Worn> worn_;
  ge::morph::Blended blended_;
};

}  // namespace shooters_edge::client
