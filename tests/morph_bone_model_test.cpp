// The skeletal model (kits/morph/bone_model.hpp): a model written and read back, bones posed
// from the legs and torso pairs (the short way round, the torso weight's blend, the torso's turn
// about its parent), a vertex placed by its weights, a tag found by name, the collapse map's
// triangles, and the damage refused.
//
// ge:summary Tests the skeletal model: round trip, pose, torso turn, weights, tags, detail, damage
// ge:keywords test morph mds mdsw bone-model pose_bones torso-weight collapse-map bone_tag
// ge:skill morph testing
#include <cmath>
#include <cstring>
#include <string>

#include "check.hpp"
#include "morph/bone_model.hpp"
#include "morph/compressed.hpp"

namespace mo = ge::morph;

namespace {

bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }

// A pelvis (the legs'), a spine 10 units up from it (the torso's), a head tag 5 above that, and
// a waist bone half way between the two animations; two frames, the second turning the spine a
// quarter about up and the waist further round.
mo::BoneModel body() {
  mo::BoneModel m;
  m.torso_parent = 0;
  m.bones = {{"pelvis", -1, 0, 0, false},
             {"spine", 0, 1, 10, false},
             {"head", 1, 1, 5, true},
             {"waist", 0, 0.5f, 4, false}};
  for (int f = 0; f < 2; f++) {
    mo::BoneModel::Frame fr;
    fr.root = {0, 0, float(f) * 2};
    fr.radius = 20;
    fr.bones.resize(4);
    for (auto& b : fr.bones) b.toward = {-90, 0};  // straight up
    fr.bones[1].angles = {0, f == 1 ? 90.0f : 0.0f, 0};
    fr.bones[3].angles = {0, f == 1 ? 90.0f : 0.0f, 0};
    m.frames.push_back(fr);
  }
  mo::BoneModel::Surface s;
  s.name = "u_body";
  s.fewest_vertices = 2;
  const float offsets[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {2, 0, 0}};
  for (int v = 0; v < 4; v++) {
    mo::BoneModel::Vertex vx;
    vx.normal = {1, 0, 0};
    vx.first_weight = uint32_t(s.weights.size());
    vx.weight_count = v == 3 ? 2 : 1;
    s.weights.push_back({1, v == 3 ? 0.5f : 1.0f, {offsets[v][0], offsets[v][1], offsets[v][2]}});
    if (v == 3) s.weights.push_back({0, 0.5f, {2, 0, 0}});
    s.vertices.push_back(vx);
  }
  s.indices = {0, 1, 2, 0, 2, 3};
  s.collapse = {0, 0, 1, 2};
  s.bone_refs = {0, 1};
  m.surfaces = {s};
  m.tags = {{"tag_head", 2}, {"tag_head", 1}};
  return m;
}

mo::BoneModel round_trip(const mo::BoneModel& m) {
  mo::BoneModel back;
  std::string error;
  CHECK(mo::read_bone_model(mo::write_bone_model(m), "body.mds", &back, &error));
  CHECK(error.empty());
  return back;
}

}  // namespace

TEST(a_skeletal_model_reads_back_into_the_same_view) {
  const mo::BoneModel m = body(), back = round_trip(m);
  CHECK(back.bones.size() == 4 && back.bones[3].parent == 0 && back.bones[2].tag_point);
  CHECK(back.bones[3].torso_weight == 0.5f && back.bones[1].distance == 10);
  CHECK(back.frames.size() == 2 && near(back.frames[1].bones[1].angles[1], 90, 0.01f));
  CHECK(near(back.frames[0].bones[0].toward[0], -90, 0.01f));
  CHECK(back.surfaces.size() == 1 && back.surfaces[0].indices == m.surfaces[0].indices);
  CHECK(back.surfaces[0].weights.size() == 5 && back.surfaces[0].vertices[3].weight_count == 2);
  CHECK(back.surfaces[0].collapse == m.surfaces[0].collapse &&
        back.surfaces[0].fewest_vertices == 2);
  CHECK(back.tags.size() == 2 && back.tags[1].bone == 1);
}

TEST(bones_stand_on_their_parents_and_vertices_on_their_weights) {
  const mo::BoneModel m = round_trip(body());
  mo::PosedBones bones;
  mo::pose_bones(m, {}, &bones);
  CHECK(near(bones.place[1][2], 10) && near(bones.place[2][2], 15) && near(bones.place[3][2], 4));
  std::vector<float> at, normal;
  mo::pose_surface(m, bones, 0, 4, &at, &normal);
  CHECK(near(at[0], 1) && near(at[2], 10));  // spine + its offset
  // Half on the spine at (2, 0, 10), half on the pelvis at (2, 0, 0).
  CHECK(near(at[9], 2) && near(at[11], 5));
  CHECK(near(normal[0], 1));
  // The legs pair moves the root half way to the second frame's place.
  mo::BonePose walk;
  walk.legs = {0, 1, 0.5f};
  mo::pose_bones(m, walk, &bones);
  CHECK(near(bones.place[0][2], 1) && near(bones.place[2][2], 16));
}

TEST(the_torso_pair_and_the_torso_turn_reach_only_the_torso) {
  const mo::BoneModel m = round_trip(body());
  mo::PosedBones bones;
  // The torso pair at the second frame: the spine faces +y, the pelvis keeps +x, the waist
  // (half and half) faces half way.
  mo::BonePose aim;
  aim.torso = {1, 1, 0};
  mo::pose_bones(m, aim, &bones);
  CHECK(near(bones.axes[1][0][1], 1) && near(bones.axes[0][0][0], 1));
  CHECK(near(bones.axes[3][0][0], float(std::cos(3.14159265 / 4))) &&
        near(bones.axes[3][0][1], float(std::sin(3.14159265 / 4))));
  // A quarter turn of the torso about up turns the spine's weight's point round the pelvis.
  mo::BonePose turned;
  turned.torso_axes = mo::tag_axes(0, 90, 0);
  mo::pose_bones(m, turned, &bones);
  std::vector<float> at, normal;
  mo::pose_surface(m, bones, 0, 1, &at, &normal);
  CHECK(near(at[0], 0) && near(at[1], 1) && near(at[2], 10));
  mo::TagPose tag;
  CHECK(mo::bone_tag(m, bones, "tag_head", 0, &tag) == 0);
  CHECK(near(tag.origin[2], 15) && near(tag.axis[0][1], 1));
  CHECK(mo::bone_tag(m, bones, "tag_head", 1, &tag) == 1);
  CHECK(mo::bone_tag(m, bones, "TAG_HEAD", 0, &tag) == -1 && tag.origin[2] == 0);
}

TEST(angles_blend_the_short_way_round) {
  mo::BoneModel m = body();
  m.frames[0].bones[0].angles = {0, 170, 0};
  m.frames[1].bones[0].angles = {0, -170, 0};
  mo::PosedBones bones;
  mo::BonePose walk;
  walk.legs = {0, 1, 0.5f};
  mo::pose_bones(m, walk, &bones);
  CHECK(near(bones.axes[0][0][0], -1));  // through 180, not through 0
}

TEST(detail_keeps_the_first_vertices_and_merges_the_rest) {
  const mo::BoneModel m = body();
  const auto& s = m.surfaces[0];
  CHECK(mo::kept_vertices(s, 0.25f, false) == 2);  // the fewest kept
  CHECK(mo::kept_vertices(s, 0.75f, false) == 3);
  CHECK(mo::kept_vertices(s, 0.0f, true) == 1);  // a dead body: at least 0.35, no fewest
  // Vertex 3 merges into 2: the second triangle loses a corner and goes.
  CHECK(mo::collapsed_indices(s, 3) == (std::vector<uint32_t>{0, 1, 2}));
  CHECK(mo::collapsed_indices(s, 4) == s.indices);
  CHECK(mo::bone_detail(m, 0, 1, 0, false, false) == 1);
  CHECK(near(mo::bone_detail(m, 0.5f, 1, 0, true, false), 0.25f));
  CHECK(mo::bone_detail(m, 0.5f, 1, 4, false, false) == 0);
}

TEST(a_damaged_skeletal_model_is_refused) {
  const std::vector<uint8_t> file = mo::write_bone_model(body());
  const auto refused = [](const std::vector<uint8_t>& bytes, const char* want) {
    mo::BoneModel out;
    std::string error;
    return !mo::read_bone_model(bytes, "bad.mds", &out, &error) &&
           error.find(want) != std::string::npos;
  };
  std::vector<uint8_t> bad = file;
  bad[4] = 5;
  CHECK(refused(bad, "version 5"));
  mo::BoneModel later = body();
  later.bones[1].parent = 2;
  CHECK(refused(mo::write_bone_model(later), "names parent 2"));
  mo::BoneModel weight = body();
  weight.surfaces[0].weights[0].bone = 9;
  CHECK(refused(mo::write_bone_model(weight), "hangs on bone 9"));
  mo::BoneModel forward = body();
  forward.surfaces[0].collapse[1] = 3;
  CHECK(refused(mo::write_bone_model(forward), "collapses into vertex 3"));
  bad.assign(file.begin(), file.end() - 30);
  CHECK(refused(bad, "past the end"));
}
