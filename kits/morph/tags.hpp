// A MODEL HUNG ON ANOTHER'S TAG, and the third family's packed normals. A model of the third
// family places named tags in every frame (model.hpp): a figure's legs carry the tag its torso
// stands on, the torso the tags of its head and of what its hand holds. A part is drawn where
// its parent's tag stands between two of the parent's frames:
//
//   morph::TagPose at;
//   morph::tag_between(legs, "tag_torso", old_frame, frame, part, &at);
//   const morph::TagPose torso_place = morph::hung_on(legs_place, at);
//
// - **Between two frames** a tag's place and each of its axes are blended straight (`part` of the
//   way from the first frame to the second) and each axis is then brought back to unit length; a
//   frame past the model's last reads the last. A name the model does not carry answers false
//   with the tag at rest (no move, no turn).
// - **Hung**: the child's place is the parent's place moved by the tag's place along the
//   parent's axes; its axes are the tag's turned by the parent's, after the child's own turn when
//   it has one (a head that looks about on its neck).
// - Every number is single precision, worked in the order written here, so two programs that
//   place a figure agree to the bit.
//
// ge:summary A tag's pose between two frames, a model hung on it, and the packed normal's table
// ge:keywords tag tag_between hung_on tag-pose attach legs torso head weapon md3 third-family
// ge:keywords packed-normal unpack_normal pack_normal latitude longitude sine-table
// ge:skill morph
// ge:test tests/morph_tags_test.cpp
#pragma once

#include <string_view>

#include "morph/model.hpp"

namespace ge::morph {

// The tag's number in `m.tag_names`, or -1.
int tag_index(const Model& m, std::string_view name);

// The tag `name` of `m`, `part` (0 .. 1) of the way from frame `from` to frame `to`.
bool tag_between(const Model& m, std::string_view name, int from, int to, float part, TagPose* out);

// Where a child stands that is hung on `tag` of a parent standing at `parent`; `own` is the
// child's own turn, applied first (none: hung straight).
TagPose hung_on(const TagPose& parent, const TagPose& tag);
TagPose hung_on(const TagPose& parent, const TagPose& tag, const TagPose& own);

}  // namespace ge::morph
