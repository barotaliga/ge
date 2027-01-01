// A FACE THAT SPEAKS, on a model whose frames have none: the classic figures' heads are a few
// painted triangles with no mouth to open. For a figure whose face its game has marked
// (`FaceMarks`, ClientModule::face_marks) this works out, once a model, a second mesh of it
// (`FaceMesh`): the painted mouth cut open along its line, the cut's triangles fine enough to bend,
// a dark mouth with teeth behind the lips. Shut, it is the model's own shape to the last point.
//
//   auto face = make_face(mesh, names, marks);             // once a model
//   pose_face(*face, posed, normals, told, out);           // its points in any pose of the model
//
// - THE JAW hangs from a hinge before the ears: what lies under the mouth's line turns about it,
//   the lower lip most in the middle and not at all in the corners, the throat giving way.
// - THE HEAD is found in every pose by how its own points lie there, so an animation's own nod is
//   kept under the words, and it turns on the neck to whoever the film has it look at.
//
// ge:summary A classic figure's painted mouth cut open to speak, and its head turned on its neck
// ge:keywords talking-face face-marks face-mesh mouth jaw teeth lips speak lip-sync head-turn film
// ge:keywords machinima make_face pose_face close-up
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/quat.hpp"
#include "shooters_edge/client/figures/told_face.hpp"

namespace ge::render {
struct MorphModel;  // render/morph.hpp
}

namespace shooters_edge::client {

// Where a figure's face is, in its model file's units in the frame `pose`: x forward, `up`, and
// `side` to its left.
struct FaceMarks {
  std::string_view pose;
  // What turns with the head: points ahead of `back` and within `wide` of the head's middle, more
  // and more of them from `neck_from` up to `neck_to`. A piece of the model that stands wholly
  // over `neck_from` (a horn, a spike) turns whole; `apart`: the head is such pieces and no more.
  float neck_from = 0, neck_to = 0, back = -1e9f, wide = 1e9f;
  bool apart = false;
  float neck_x = 0, neck_up = 0;  // what it turns about
  float faces = 0;                // the way the face looks in that frame, degrees to its left
  float side = 0;                 // the middle of the mouth
  float mouth_up = 0;             // its line
  float half = 1;                 // from the middle to a corner
  float hinge_x = 0, hinge_up = 0;
  float front = 0;             // ahead of this the jaw moves whole
  float chin = 0, throat = 0;  // the jaw moves whole down to `chin`, and nothing under `throat`
  float opens = 20;            // degrees at the widest
  float deep = 1;              // how far back the mouth goes
  float teeth = 0;             // how long they are; 0: none
  float dark[2] = {0, 0};      // texels of the skin: what the inside of the mouth is painted in
  float white[2] = {0, 0};     // and the teeth
  float skin[2] = {1, 1};      // the skin's size those are on
};

// A point of it: between three of the model's own, and how it follows the head and the jaw.
struct FacePoint {
  uint32_t of[3] = {0, 0, 0};
  float weight[3] = {1, 0, 0};
  ge::core::Vec3 rest{0, 0, 0};  // where it is in the marked frame, `off` included (m)
  ge::core::Vec3 off{0, 0, 0};   // from between its three there: the inside of the mouth
  float head = 0, jaw = 0;       // shares; the upper lip's jaw is a little under 0
};

struct FaceMesh {
  std::vector<FacePoint> points;  // the model's own first, in their order
  std::vector<uint32_t> tris;
  std::vector<float> uv;
  uint32_t own = 0;                         // the model's own points
  std::vector<std::vector<float>> normals;  // the model's, a frame each
  // Its frame, for the head in a pose: the points that are all head, with where they lie from
  // their middle, and that set's own two ways.
  std::vector<uint32_t> skull;
  ge::core::Vec3 middle{0, 0, 0};
  ge::core::Quat square{0, 0, 0, 1};
  ge::core::Vec3 hinge{0, 0, 0}, neck{0, 0, 0}, ahead{1, 0, 0};
  double opens = 0;  // rad
};

// `mesh`'s face by `marks`; null when the model has no such frame or nothing where they say.
std::shared_ptr<const FaceMesh> make_face(const ge::render::MorphModel& mesh,
                                          std::span<const std::string> names,
                                          const FaceMarks& marks);

// Its points and normals with the model posed at `at` and `normal` (three floats a point of the
// model's own, m).
void pose_face(const FaceMesh& face, std::span<const float> at, std::span<const float> normal,
               const ToldFace& told, std::vector<float>& out, std::vector<float>& out_normal);

}  // namespace shooters_edge::client
