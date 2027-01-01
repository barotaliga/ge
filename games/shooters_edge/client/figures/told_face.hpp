// A FACE TOLD (a film's: docs/movies.md): how wide a figure's mouth is open and where its head is
// turned, for its model to be drawn so (talking_face.hpp) whatever its animation does.
//
// ge:summary A film figure's face as told: the mouth's opening and where the head looks
// ge:keywords told-face film movie mouth speaking talk head-turn look nod close-up
// ge:skill shooter movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#pragma once

#include <memory>

namespace shooters_edge::client {

struct MovedBody;  // moved_body.hpp

inline constexpr int kTalkingPlaces = 8;  // the faces a picture may hold at once

struct ToldFace {
  bool told = false;
  float mouth = 0;  // 0 shut .. 1
  // Where it looks from its body's own way, degrees: to its left and up. `looks` off: as its
  // animation holds the head.
  bool looks = false;
  float yaw = 0, pitch = 0;
  float nod = 0;  // degrees more, down
  // Its expression and its limbs where the film moves them; null: it moves none.
  std::shared_ptr<const MovedBody> moved = {};
};

}  // namespace shooters_edge::client
