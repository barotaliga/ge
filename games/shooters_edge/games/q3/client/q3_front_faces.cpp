// Read off each head drawn alone from straight in front, in the file's units.
//
// ge:summary Quake III Arena's heads' eyes, brows, mouths and chins as marks
// ge:keywords q3 front-face q3_front_face face-marks head film expression
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#include "shooters_edge/games/q3/client/q3_front_faces.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/client/figures/front_face.hpp"

namespace shooters_edge::client {

namespace {

constexpr FrontFace kFaces[] = {
    {"models/players/sarge/head.md3", 0,
     "face sarge eyes 1.16 2.38 -1.14 2.38 mouth 0.67 0.26 -0.86 0.26 chin 0.04 -1.02 "
     "eye 0.21 0.1 brow 0.27"},
    {"models/players/major/head.md3", 0,
     "face major eyes 1.24 3.70 -1.33 3.70 mouth 0.75 1.50 -0.85 1.50 chin -0.02 0.22 "
     "eye 0.23 0.1 brow 0.3"},
    {"models/players/grunt/head.md3", 0,
     "face grunt eyes 0.98 3.34 -1.11 3.34 mouth 1.12 1.04 -1.25 1.04 chin -0.06 -0.49 "
     "eye 0.22 0.1 brow 0.25 lip 0.05"},
};

}  // namespace

const FrontFace* q3_front_face(std::string_view model) {
  const auto it = std::ranges::find(kFaces, model, &FrontFace::model);
  return it != std::end(kFaces) ? it : nullptr;
}

}  // namespace shooters_edge::client
