// WHERE A CHARACTER'S FEET ARE in the pose drawn, for what his steps do to the ground (the water's
// rings, genres/shooter/footfalls.hpp). Any figure is read by morph/feet.hpp: a skeletal body gives
// it the places of its bones, a figure of vertex-animated parts its legs' vertices, so no list of
// bone names is kept and a mod's figure has feet too.
//
//   figure.feet = find_rtcw_feet(figure);  // once, when it is loaded
//   pose.feet = &figure.feet;             // each frame: `RtcwPosedFigure::feet` tells them
//
// ge:summary A Return to Castle Wolfenstein character's feet: found once, and where in a pose
// ge:keywords rtcw feet foot find_rtcw_feet rtcw_feet_in footstep footfall step bones legs lift
// ge:skill classic morph
// ge:test tests/rtcw_figure_feet_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>

#include "gen3/lod_model.hpp"
#include "morph/bone_model.hpp"
#include "morph/feet.hpp"
#include "morph/tags.hpp"

namespace ge::classic {

struct RtcwFigure;

// The feet in one pose, in the figure's space: where each is and how far it is lifted, map units.
struct RtcwFeetAt {
  int count = 0;
  std::array<morph::FootPose, morph::kMostFeet> foot{};
};

morph::Feet find_rtcw_feet(const RtcwFigure& figure);
// A vertex-animated model's, at its full level.
morph::Feet find_rtcw_feet(const gen3::LodModel& model);

// The feet of a body whose bones are posed, or of a model between two frames, standing at `at`.
RtcwFeetAt rtcw_feet_in(const morph::Feet& feet, const morph::PosedBones& bones,
                        const morph::TagPose& at);
RtcwFeetAt rtcw_feet_in(const morph::Feet& feet, const gen3::LodModel& model,
                        const morph::FramePair& frames, const morph::TagPose& at);

}  // namespace ge::classic
