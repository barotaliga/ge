// A Return to Castle Wolfenstein character's feet, found in its bones and placed in a pose: a body
// of two legs that lifts one foot and then the other, large and turned, and a body of parts by its
// legs' vertices.
//
// ge:summary Tests a Return to Castle Wolfenstein character's feet: bones, vertices, turn, size
// ge:keywords rtcw feet foot find_rtcw_feet rtcw_feet_in footstep lift bones
// ge:skill classic testing
// test-links: ge_classic
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_feet.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace {

namespace cl = ge::classic;
namespace mo = ge::morph;

bool near(float a, float b) { return std::fabs(a - b) < 0.05f; }

// Hips 30 over the floor at -24, a head 30 over them, and a foot on each side that hangs `kLeg`
// from the hips. A foot is lifted by swinging its leg forward: 0 both down, 1 the left up, 2 the
// right up.
constexpr float kLeg = 30, kSide = 6, kSwing = 40;

mo::BoneModel walker() {
  mo::BoneModel m;
  const float leg = std::hypot(kLeg, kSide);
  const float out = std::atan2(kSide, kLeg) * 57.29578f;
  m.bones = {{"hips", -1, 0, 0, false},
             {"head", 0, 0, 30, false},
             {"left", 0, 0, leg, false},
             {"right", 0, 0, leg, false}};
  for (int f = 0; f < 12; ++f) {
    mo::BoneModel::Frame fr;
    fr.root = {0, 0, 6};
    fr.radius = 40;
    fr.bones.resize(4);
    fr.bones[1].toward = {-90, 0};
    fr.bones[2].toward = {90 - out, 90};
    fr.bones[3].toward = {90 - out, -90};
    if (f % 3 == 1) fr.bones[2].toward = {90 - kSwing, 10};
    if (f % 3 == 2) fr.bones[3].toward = {90 - kSwing, -10};
    m.frames.push_back(fr);
  }
  return m;
}

cl::RtcwPosedFigure pose_at(const cl::RtcwFigure& figure, const mo::Feet& feet, int frame,
                            const ge::gen3::FigureAxes& legs) {
  cl::RtcwFigurePose pose;
  pose.timed = true;
  pose.legs_frames.from = pose.legs_frames.to = frame;
  pose.torso_frames = pose.legs_frames;
  pose.legs_axes = legs;
  pose.feet = &feet;
  cl::RtcwPosedFigure out;
  cl::pose_rtcw_figure(figure, pose, &out);
  return out;
}

constexpr ge::gen3::FigureAxes kAhead{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};

}  // namespace

TEST(a_body_of_bones_has_a_left_and_a_right_foot_lifted_in_turn) {
  cl::RtcwFigure figure;
  figure.files.skeletal = true;
  figure.body = walker();
  const mo::Feet feet = cl::find_rtcw_feet(figure);
  CHECK(feet.feet.size() == 2);
  CHECK(near(feet.ground, -24));

  const cl::RtcwFeetAt still = pose_at(figure, feet, 0, kAhead).feet;
  CHECK(still.count == 2);
  CHECK(near(still.foot[0].lift, 0) && near(still.foot[1].lift, 0));
  CHECK(near(still.foot[0].at[1], kSide) && near(still.foot[1].at[1], -kSide));
  CHECK(near(still.foot[0].at[2], -24));

  const cl::RtcwFeetAt left_up = pose_at(figure, feet, 1, kAhead).feet;
  CHECK(left_up.foot[0].lift > 5 && near(left_up.foot[1].lift, 0));
  const cl::RtcwFeetAt right_up = pose_at(figure, feet, 2, kAhead).feet;
  CHECK(near(right_up.foot[0].lift, 0) && right_up.foot[1].lift > 5);
}

TEST(feet_turn_and_grow_with_the_figure) {
  cl::RtcwFigure figure;
  figure.files.skeletal = true;
  figure.body = walker();
  figure.files.scale[0] = figure.files.scale[1] = figure.files.scale[2] = 1.5f;
  const mo::Feet feet = cl::find_rtcw_feet(figure);
  // Turned a quarter to the left, his left is behind the axis it was on.
  constexpr ge::gen3::FigureAxes kLeft{{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  const cl::RtcwFeetAt down = pose_at(figure, feet, 0, kLeft).feet;
  CHECK(near(down.foot[0].at[0], -1.5f * kSide) && near(down.foot[1].at[0], 1.5f * kSide));
  CHECK(near(down.foot[0].at[2], -24));  // a large one still stands on the floor
  const float lift = pose_at(figure, feet, 1, kLeft).feet.foot[0].lift;
  figure.files.scale[0] = 0;
  CHECK(near(lift, 1.5f * pose_at(figure, feet, 1, kLeft).feet.foot[0].lift));
}

TEST(a_model_of_vertices_has_feet_between_its_frames_and_one_that_stands_on_nothing_has_none) {
  mo::Model m;
  for (int f = 0; f < 8; ++f) {
    const float up = f % 2 == 0 ? 0.0f : 10.0f;
    m.frames.emplace_back().positions = {0, 5, -24 + up, 0, -5, -24, 0, 0, 30};
  }
  ge::gen3::LodModel lod;
  lod.levels.push_back(m);
  const mo::Feet feet = cl::find_rtcw_feet(lod);
  CHECK(feet.feet.size() == 2);
  const cl::RtcwFeetAt half = cl::rtcw_feet_in(feet, lod, {0, 1, 0.5f}, {});
  CHECK(half.count == 2 && near(half.foot[0].lift, 5) && near(half.foot[1].lift, 0));

  CHECK(cl::find_rtcw_feet(ge::gen3::LodModel{}).feet.empty());
  CHECK(cl::rtcw_feet_in({}, lod, {0, 1, 0.5f}, {}).count == 0);
}
