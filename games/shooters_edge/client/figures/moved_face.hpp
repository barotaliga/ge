// A FIGURE WITH ITS FACE AND LIMBS MOVED by a film (moved_body.hpp), over the engine's cut face
// (engine/face) and bent body (engine/ragdoll/posture.hpp), for every game's drawer:
//
//   auto face = front_face(path, skin, stance, unit);        // once a model; null: none marked
//   bend_limbs(*makeup, moved.limbs, at, normals);           // a frame's points, in place
//   wear_face(worn, *face, moved.face, at, normals);         // the finer points that are drawn
//
// - A GAME SAYS WHERE ITS FACES ARE as lines of engine/face/marks.hpp, one a model file
//   (`FrontFace`, ClientModule::front_face), read off a picture of the head from in front.
// - THE INSIDE OF THE MOUTH is a small mesh of its own in a picture of its own (`mouth_picture`):
//   whoever draws the figure draws it in the same place and light.
// - WHAT A HAND HOLDS goes where the hand went (`hand_way`).
//
// ge:summary Wears a film's expression and bent limbs on a figure's frame, with the mouth's inside
// ge:keywords moved-face front-face front_face wear_face bend_limbs with_arms_hung hand_way mouth_picture smile
// ge:keywords wink squint film machinima face-marks limbs elbow
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "face/face.hpp"
#include "face/marks.hpp"
#include "shooters_edge/client/figures/fallen_makeup.hpp"
#include "shooters_edge/client/figures/front_face.hpp"
#include "shooters_edge/client/figures/moved_body.hpp"

namespace shooters_edge::client {

// `mark`'s face cut out of `skin`, its frame `mark.frame`, whose points are `unit` to one of the
// file's. Null with the reason in the log when the marks do not fit it.
std::shared_ptr<const ge::face::Face> cut_face(const FrontFace& mark, const ge::face::Skin& skin,
                                               const ge::face::Stance& stance, double unit);

// The inside of a mouth: a point and a place in `mouth_picture` each. Every face's has as many.
struct MouthMesh {
  std::vector<float> uv;
  std::vector<uint32_t> tris;
};
const MouthMesh& mouth_mesh();
const ge::assets::Image& mouth_picture();

// A face as one figure wears it; kept from picture to picture, so that it is bent again only when
// the expression changes.
struct WornFace {
  const ge::face::Face* face = nullptr;
  ge::face::Expression on;
  ge::face::Patch patch;
  std::vector<float> at, normals;              // three each, a corner of `patch`
  std::vector<float> mouth_at, mouth_normals;  // of `mouth_mesh`; all in one place while shut
};
void wear_face(WornFace& worn, const ge::face::Face& face, const ge::face::Expression& on,
               std::span<const float> frame, std::span<const float> normals);

// A rigid way from where a hand is in a frame to where the film has it.
struct HandWay {
  ge::core::Quat turn{0, 0, 0, 1};
  ge::core::Vec3 from{0, 0, 0}, to{0, 0, 0};
  ge::core::Vec3 at(const ge::core::Vec3& p) const;   // a place
  ge::core::Vec3 way(const ge::core::Vec3& d) const;  // a direction
};

// `limbs` and, for each arm they leave alone, the bends that let it hang: down the body's side from
// where the frame `at` holds it, swung by the legs' stride, the elbow all but straight.
std::vector<ge::ragdoll::Bent> with_arms_hung(const Makeup& body,
                                              std::span<const ge::ragdoll::Bent> limbs,
                                              std::span<const ge::core::Vec3> at);

// `limbs` bent on the frame `at` in place (the body's frame: fallen_makeup.hpp), its `normals` with
// it. False, and nothing touched, when the body has no such joint.
// `hand`: where its `side` hand (+1 left, -1 right) went.
bool bend_limbs(const Makeup& body, std::span<const ge::ragdoll::Bent> limbs,
                std::vector<ge::core::Vec3>& at, std::vector<ge::core::Vec3>& normals,
                int32_t side = -1, HandWay* hand = nullptr);

}  // namespace shooters_edge::client
