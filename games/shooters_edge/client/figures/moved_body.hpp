// A BODY A FILM MOVES (docs/movies.md § Faces and limbs): the expression on a figure's face and the
// joints bent over what its animation does, as the film says them this moment. It goes with the
// figure from the film to whatever draws it (`ToldFace::moved`, `Q3SceneFigure::moved`), which
// wears it with moved_face.hpp.
//
// ge:summary What a film says of one figure this moment: the face's expression and the bent limbs
// ge:keywords moved-body film movie face expression limbs bent posture smile wink
// ge:skill shooter movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#pragma once

#include <memory>
#include <vector>

#include "face/expression.hpp"
#include "ragdoll/posture.hpp"

namespace shooters_edge::client {

struct MovedBody {
  ge::face::Expression face;
  std::vector<ge::ragdoll::Bent> limbs;
};

// Null when nothing of it is moved.
inline std::shared_ptr<const MovedBody> moved_body(const ge::face::Expression& face,
                                                   const std::vector<ge::ragdoll::Bent>& limbs) {
  if (ge::face::still(face) && limbs.empty()) return nullptr;
  return std::make_shared<const MovedBody>(MovedBody{face, limbs});
}

}  // namespace shooters_edge::client
