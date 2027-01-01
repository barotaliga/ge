// Read off each figure drawn alone from straight in front of its face, in the file's units.
//
// ge:summary Quake II's figures' eyes, brows, mouths and chins as marks
// ge:keywords q2 front-face q2_front_face face-marks film expression
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#include "shooters_edge/games/q2/client/q2_front_faces.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/client/figures/front_face.hpp"

namespace shooters_edge::client {

namespace {

constexpr FrontFace kFaces[] = {
    {"players/male/tris.md2", 0,
     "face male eyes 1.25 21.53 -0.83 21.53 mouth 1.05 19.30 -0.54 19.30 chin 0.26 18.24 "
     "eye 0.28 0.12 brow 0.25 turned -50"},
    {"players/female/tris.md2", 0,
     "face female eyes -0.82 19.33 -2.90 19.33 mouth -1.01 17.54 -2.41 17.54 chin -1.71 16.64 "
     "eye 0.24 0.12 brow 0.33 turned -20"},
    {"models/monsters/gunner/tris.md2", 0,
     "face gunner eyes 1.24 36.32 -1.25 36.32 mouth 1.12 33.34 -0.99 33.34 chin 0.05 32.22 "
     "eye 0.25 0.1 brow 0.25"},
};

}  // namespace

const FrontFace* q2_front_face(std::string_view model) {
  const auto it = std::ranges::find(kFaces, model, &FrontFace::model);
  return it != std::end(kFaces) ? it : nullptr;
}

}  // namespace shooters_edge::client
