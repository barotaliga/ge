// Tags and packed normals (genres/morph/tags.hpp): a tag between two frames is blended straight
// and its axes brought back to unit length, a frame past the last reads the last, a name the
// model lacks answers false at rest; a child hung on a tag stands along its parent's axes and
// turns with them, after its own turn when it has one; a packed normal opens to a unit
// direction on the family's table and every packing packs back to itself.
//
// ge:summary Tests the tag blend, the hang on a tag and the packed normal's table
// ge:keywords test morph tag tag_between hung_on unpack_normal pack_normal third-family
// ge:skill morph testing
#include <cmath>

#include "check.hpp"
#include "morph/tags.hpp"

namespace mo = ge::morph;

namespace {

// Two frames of one tag: at rest, then moved and turned a quarter about the up axis.
mo::Model two_frames() {
  mo::Model m;
  m.tag_names = {"tag_torso"};
  m.frames.resize(2);
  m.frames[0].tags.resize(1);
  mo::TagPose moved;
  moved.origin = {10, 20, 30};
  moved.axis = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  m.frames[1].tags = {moved};
  return m;
}

// How far an axis is from being one unit long, by its squared size.
float off_unit(const std::array<float, 3>& axis) {
  float squared = 0;
  for (const float part : axis) squared += part * part;
  return std::fabs(squared - 1);
}

}  // namespace

TEST(a_tag_between_two_frames_is_blended_and_its_axes_stay_unit) {
  const mo::Model m = two_frames();
  mo::TagPose at;
  CHECK(mo::tag_between(m, "tag_torso", 0, 1, 0.25f, &at));
  CHECK_BITS(at.origin[0], 2.5f);
  CHECK_BITS(at.origin[1], 5.0f);
  CHECK_BITS(at.origin[2], 7.5f);
  // Forward is three parts of +x and one of +y, brought to unit length.
  CHECK(std::fabs(at.axis[0][0] - 0.9486833f) < 1e-6f &&
        std::fabs(at.axis[0][1] - 0.3162278f) < 1e-6f);
  for (const auto& axis : at.axis) CHECK(off_unit(axis) < 2e-6f);
  CHECK_BITS(at.axis[2][2], 1.0f);

  // The ends are the frames themselves; a frame past the last reads the last.
  CHECK(mo::tag_between(m, "tag_torso", 0, 1, 1.0f, &at));
  CHECK_BITS(at.origin[1], 20.0f);
  CHECK_BITS(at.axis[0][1], 1.0f);
  CHECK(mo::tag_between(m, "tag_torso", 7, 9, 0.5f, &at));
  CHECK_BITS(at.origin[2], 30.0f);
  CHECK_BITS(at.axis[1][0], -1.0f);
}

TEST(a_tag_the_model_lacks_answers_false_at_rest) {
  const mo::Model m = two_frames();
  mo::TagPose at;
  at.origin = {9, 9, 9};
  CHECK(!mo::tag_between(m, "tag_head", 0, 1, 0.5f, &at));
  CHECK(at.origin == (std::array<float, 3>{0, 0, 0}));
  CHECK_BITS(at.axis[0][0], 1.0f);
  CHECK_BITS(at.axis[1][1], 1.0f);
  CHECK(mo::tag_index(m, "tag_torso") == 0 && mo::tag_index(m, "tag_head") == -1);
  CHECK(!mo::tag_between(mo::Model{}, "tag_torso", 0, 0, 0, &at));
}

TEST(a_child_hung_on_a_tag_stands_along_its_parents_axes) {
  // The parent stands at x = 100 and faces +y.
  mo::TagPose parent;
  parent.origin = {100, 0, 0};
  parent.axis = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  mo::TagPose tag;
  tag.origin = {10, 2, 5};  // ten ahead, two to the left, five up
  const mo::TagPose child = mo::hung_on(parent, tag);
  CHECK_BITS(child.origin[0], 98.0f);
  CHECK_BITS(child.origin[1], 10.0f);
  CHECK_BITS(child.origin[2], 5.0f);
  CHECK(child.axis == parent.axis);

  // A tag that itself faces left turns the child once more: it now faces -x.
  tag.axis = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  const mo::TagPose turned = mo::hung_on(parent, tag);
  CHECK_BITS(turned.axis[0][0], -1.0f);
  CHECK_BITS(turned.axis[1][1], -1.0f);

  // The child's own turn comes first: facing its own left on that tag it faces -y.
  mo::TagPose own;
  own.axis = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  const mo::TagPose twice = mo::hung_on(parent, tag, own);
  CHECK_BITS(twice.axis[0][1], -1.0f);
  CHECK_BITS(twice.axis[1][0], 1.0f);
  CHECK(twice.origin == turned.origin);
}

TEST(a_packed_normal_opens_to_a_unit_direction_and_packs_back) {
  float n[3];
  mo::unpack_normal(0x0000, n);  // no tip: straight up
  CHECK(std::fabs(n[0]) < 1e-5f && std::fabs(n[1]) < 1e-5f && std::fabs(n[2] - 1) < 1e-5f);
  mo::unpack_normal(0x0040, n);  // tipped a quarter: forward
  CHECK(std::fabs(n[0] - 1) < 1e-4f && std::fabs(n[1]) < 1e-2f && std::fabs(n[2]) < 1e-2f);
  mo::unpack_normal(0x4040, n);  // and turned a quarter: left
  CHECK(std::fabs(n[0]) < 1e-2f && std::fabs(n[1] - 1) < 1e-4f);
  mo::unpack_normal(0x0080, n);  // tipped a half: straight down
  CHECK(std::fabs(n[2] + 1) < 1e-4f);

  int kept = 0;
  for (int about = 0; about < 256; about += 3) {
    for (int tip = 1; tip < 128; tip += 5) {
      const auto packed = uint16_t((about << 8) | tip);
      mo::unpack_normal(packed, n);
      // The table spreads a turn over one step fewer than it holds, so a length is a little off.
      CHECK(std::fabs(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) - 1) < 3e-3f);
      kept += mo::pack_normal(n) == packed ? 1 : 0;
    }
  }
  CHECK(kept == 86 * 26);
  const float up[3] = {0, 0, 1};
  CHECK((mo::pack_normal(up) & 0xff) == 0);
}
