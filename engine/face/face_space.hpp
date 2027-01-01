// The face's own space, shared by the cut (cut.cpp) and the bend (bend.cpp): x to his left, y up,
// z out of the face, from between the eyes, one unit the distance between them.
//
// ge:summary A face's own axes and unit, its spots in them, the mouth's line, landing on the skin
// ge:keywords face face-space axes mouth-line land closest-point weight
// ge:skill movie
// ge:test tests/face_test.cpp
#pragma once

#include "face/face.hpp"

namespace ge::face {

inline Vec3 place_of(const Face& f, size_t corner) {
  return {f.place[corner * 3], f.place[corner * 3 + 1], f.place[corner * 3 + 2]};
}
Vec3 to_face(const Face& f, const Vec3& model);

// The marks in the face's space.
struct Spots {
  Vec3 eye[2], corner[2], mouth, chin;
};
Spots spots_of(const Face& f);

// Axes and unit from the marks; false with what is wrong with them.
bool set_space(const Skin& skin, Face& f, std::string& error);
// The triangles a corner may land on: the skin's near the face, none of what is worn.
void set_ground(const Skin& skin, Face& f);

// Where a place is by the mouth's line: -1 his right corner .. 1 his left, and how far over it.
struct OnMouth {
  double along = 0, over = 0;
};
OnMouth on_mouth(const Face& f, const Vec3& p);
Vec3 mouth_at(const Face& f, double along);

// 1 on the face's front, 0 behind the ears and on what is held in front of it.
double weight_out(const Face& f, const Vec3& p);

// The skin's nearest place to `p`.
Landing land(const Face& f, const Vec3& p);
// Where that is at rest, without its push.
Vec3 landed_at(const Face& f, const Landing& l);

// `Patch::inside` for an expression: what shows laid out, the rest folded away.
void lay_inside(const Face& f, const Expression& e, Patch& out);

}  // namespace ge::face
