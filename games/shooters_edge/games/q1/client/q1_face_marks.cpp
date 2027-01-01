// Measured on each model in the frame named: the painted mouth's line and its corners, the ears
// (the jaw's hinge), the chin, and where the neck goes into the shoulders (talking_face.hpp).
//
// ge:summary Quake's face marks: the player's mouth, jaw and neck, and Chthon's
// ge:keywords face-marks q1_face_marks talking-face player chthon boss mouth jaw hinge texel film
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#include "shooters_edge/games/q1/client/q1_face_marks.hpp"

namespace shooters_edge::client {

namespace {

constexpr FaceMarks kPlayerFace = {.pose = "stand1",
                                   .neck_from = 18.2f,
                                   .neck_to = 19.6f,
                                   .back = -9.5f,
                                   .wide = 4.6f,
                                   .neck_x = -4,
                                   .neck_up = 18.5f,
                                   .faces = 6,
                                   .side = -0.9f,
                                   .mouth_up = 20.8f,
                                   .half = 1.1f,
                                   .hinge_x = -4.4f,
                                   .hinge_up = 21.6f,
                                   .front = -1,
                                   .chin = 19.7f,
                                   .throat = 18.2f,
                                   .opens = 14,
                                   .deep = 1,
                                   .teeth = 0.35f,
                                   .dark = {87.5f, 32.5f},
                                   .white = {87.5f, 21.5f},
                                   .skin = {296, 194}};

// His head is a piece of its own over his shoulders, and the mouth is fire.
constexpr FaceMarks kChthonFace = {.pose = "walk1",
                                   .neck_from = 180,
                                   .neck_to = 180,
                                   .back = 30,
                                   .wide = 62,
                                   .apart = true,
                                   .neck_x = 50,
                                   .neck_up = 205,
                                   .mouth_up = 213,
                                   .half = 15,
                                   .hinge_x = 62,
                                   .hinge_up = 222,
                                   .front = 92,
                                   .chin = 200,
                                   .throat = 200,
                                   .opens = 24,
                                   .deep = 16,
                                   .teeth = 7,
                                   .dark = {54.5f, 38.5f},
                                   .white = {53.5f, 44.5f},
                                   .skin = {300, 194}};

}  // namespace

const FaceMarks* q1_face_marks(std::string_view model) {
  if (model == "progs/player.mdl") return &kPlayerFace;
  if (model == "progs/boss.mdl") return &kChthonFace;
  return nullptr;
}

}  // namespace shooters_edge::client
