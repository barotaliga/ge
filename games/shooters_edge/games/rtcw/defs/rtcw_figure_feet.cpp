// Finds a character's feet and tells where they are (rtcw_figure_feet.hpp).
//
// ge:summary Reads a character's feet off its bones or its legs' vertices, and places them
// ge:keywords rtcw feet bones footstep find_feet
// ge:skill classic morph
// ge:test tests/rtcw_figure_feet_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_figure_feet.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"

namespace ge::classic {

namespace {

// Three floats a bone, as morph/feet.hpp reads points.
void points_of(const morph::PosedBones& bones, std::vector<float>& out) {
  out.clear();
  for (const std::array<float, 3>& p : bones.place) out.insert(out.end(), p.begin(), p.end());
}

RtcwFeetAt place(const morph::Feet& feet, const float* from, const float* to, float part,
                 const morph::TagPose& at) {
  RtcwFeetAt out;
  out.count = static_cast<int>(std::min(feet.feet.size(), out.foot.size()));
  const std::array<float, 3>& up = at.axis[2];
  const float tall = std::sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
  for (size_t i = 0; i < static_cast<size_t>(out.count); ++i) {
    const morph::FootPose in = morph::foot_in(feet, i, from, to, part, morph::kFileAxes);
    for (size_t k = 0; k < 3; ++k)
      out.foot[i].at[k] = at.origin[k] + in.at[0] * at.axis[0][k] + in.at[1] * at.axis[1][k] +
                          in.at[2] * at.axis[2][k];
    out.foot[i].lift = in.lift * tall;
  }
  return out;
}

}  // namespace

morph::Feet find_rtcw_feet(const gen3::LodModel& model) {
  if (model.levels.empty()) return {};
  std::vector<std::span<const float>> frames;
  frames.reserve(model.levels[0].frames.size());
  for (const morph::Frame& f : model.levels[0].frames) frames.emplace_back(f.positions);
  return morph::find_feet(frames, morph::kFileAxes);
}

morph::Feet find_rtcw_feet(const RtcwFigure& figure) {
  if (!figure.files.skeletal) return find_rtcw_feet(figure.legs);
  // A body has thousands of frames; so many, spread over all its clips, tell as much.
  constexpr size_t kLooks = 240;
  const size_t count = figure.body.frames.size();
  const size_t every = std::max(count / kLooks, size_t{1});
  std::vector<std::vector<float>> looks;
  looks.reserve(count / every + 1);
  morph::PosedBones bones;
  for (size_t f = 0; f < count; f += every) {
    morph::BonePose pose;
    pose.legs.from = pose.legs.to = static_cast<int>(f);
    pose.torso = pose.legs;
    morph::pose_bones(figure.body, pose, &bones);
    points_of(bones, looks.emplace_back());
  }
  return morph::find_feet(std::vector<std::span<const float>>(looks.begin(), looks.end()),
                          morph::kFileAxes);
}

RtcwFeetAt rtcw_feet_in(const morph::Feet& feet, const morph::PosedBones& bones,
                        const morph::TagPose& at) {
  thread_local std::vector<float> points;
  points_of(bones, points);
  return place(feet, points.data(), points.data(), 0, at);
}

RtcwFeetAt rtcw_feet_in(const morph::Feet& feet, const gen3::LodModel& model,
                        const morph::FramePair& frames, const morph::TagPose& at) {
  if (model.levels.empty() || model.levels[0].frames.empty()) return {};
  const std::vector<morph::Frame>& all = model.levels[0].frames;
  const auto positions = [&all](int f) {
    return all[static_cast<size_t>(std::clamp(f, 0, static_cast<int>(all.size()) - 1))]
        .positions.data();
  };
  return place(feet, positions(frames.from), positions(frames.to), frames.part, at);
}

}  // namespace ge::classic
