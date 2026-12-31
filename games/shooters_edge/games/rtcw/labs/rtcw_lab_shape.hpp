// RETURN TO CASTLE WOLFENSTEIN'S POSED MODELS ON THE LABS' CPU VIEW: the meshes a pose gives
// (defs/rtcw_figure_pose.hpp) as a model view's shape, each material's picture from the packs.
//
//   lab::Shape shape; ge::assets::Model look;
//   rtcw_lab_shape(files, posed.meshes, &shape, &look);
//   lab::draw_shape(pic, x, y, w, h, cam, look, shape, style);
//
// The game's x ahead, y left, z up become the view's z, -x, y, in metres (the view's x is to the
// right as one looks along z): a figure faces the eye at azimuth 0, and what a player sees is seen
// from the origin along +z.
//
// ge:summary Return to Castle Wolfenstein labs' shape: posed meshes with pictures for the CPU view
// ge:keywords rtcw lab shape posed meshes model-view textured
// ge:skill labs classic
#pragma once

#include <vector>

#include "assets/model.hpp"
#include "lab/model_view.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::labs {

inline constexpr double kRtcwUnitM = 0.0254;  // a unit of the game's space, metres

// Grey where the packs give a material no picture.
void rtcw_lab_shape(const ge::classic::content::SearchPath& files,
                    const std::vector<ge::classic::RtcwMesh>& meshes, ge::lab::Shape* shape,
                    ge::assets::Model* look);

}  // namespace shooters_edge::labs
