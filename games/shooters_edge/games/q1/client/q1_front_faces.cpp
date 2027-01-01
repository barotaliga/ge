// Read off each figure drawn alone from straight in front of its face, in the file's units.
//
// ge:summary Quake's figures' eyes, brows, mouths and chins as marks
// ge:keywords q1 front-face q1_front_face face-marks film expression
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#include "shooters_edge/games/q1/client/q1_front_faces.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/client/figures/front_face.hpp"

namespace shooters_edge::client {

namespace {

constexpr FrontFace kFaces[] = {
    {"progs/player.mdl", 12,
     "face player eyes 0.29 23.26 -2.56 23.26 mouth -0.16 20.86 -2.11 20.86 chin -1.14 19.71 "
     "eye 0.23 0.1 brow 0.17"},
    {"progs/soldier.mdl", 0,
     "face soldier eyes -0.29 20.8 -2.88 20.8 mouth -0.42 17.98 -2.66 17.98 chin -1.54 16.86 "
     "eye 0.25 0.1 brow 0.2"},
};

}  // namespace

const FrontFace* q1_front_face(std::string_view model) {
  const auto it = std::ranges::find(kFaces, model, &FrontFace::model);
  return it != std::end(kFaces) ? it : nullptr;
}

}  // namespace shooters_edge::client
