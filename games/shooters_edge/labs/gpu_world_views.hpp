// THE VIEWS A CLASSIC GAME'S WORLD LAB DRAWS A MAP FROM, and how far two frames of one view part:
// the eyes the game's own frames were taken from (a folder of `<name>.json` beside `<name>.png`,
// as a game's shots script writes them from the original), or the map's first player starts when
// there are none; a view as the world's frame takes it; then two pictures of one view compared
// pixel by pixel. Every game on the brush maps with a world lab uses them (Quake III Arena's look
// and world labs, Return to Castle Wolfenstein's), each with its own standing eye height.
//
//   std::vector<lm::View> views = lm::views_of(lab, folder, "q3dm1", 26);
//   if (views.empty()) views = lm::starts_of(map, "q3dm1", 2, 26);
//   ge::render::FrameView frame = lm::frame_view(views[0].eye, seconds);
//   double within4, within16, mean;
//   gl::Picture apart = lm::parted(view.original, ours, &within4, &within16, &mean);
//
// ge:summary World labs' views: the original frames' eyes or player starts, a view as a frame's
// ge:summary camera, two frames compared
// ge:keywords lab q3-look se-q3-world world-lab view views_of starts_of frame_view eye_pose parted
// ge:keywords within-4-levels brightness original-frame player-start eye pixel-match eye-height
// ge:skill classic labs
#pragma once

#include <array>
#include <string>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/map.hpp"
#include "camera/pose.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "render/view.hpp"

namespace ge::classic::labs {

struct View {
  std::string id;  // the shot's name
  std::string map;
  brush::app::MaterialView eye;
  brush::app::MaterialView figure_eye;  // with a figure: the eye behind it
  std::array<float, 3> origin{};        // where the player stands whose eye it is
  std::array<float, 3> velocity{};      // how fast the player moves, units a second
  float eye_height = 0;                 // the eye over the origin (less crouched, under it dead)
  bool dead = false;                    // the player's health is gone
  double program_clock = -1;            // the game program's own clock then, s (below 0: not told)
  lab::Picture original;                // the game's own frame from this eye; width 0: none
};

// The views of `folder`: every <name>.json with its <name>.png, in name order; with `only_map`
// only that map's. A file that is no view fails the lab and is left out. `standing_eye`: the
// game's standing eye over the origin, for a file that names no view height or origin.
std::vector<View> views_of(lab::Lab& lab, const std::string& folder, const std::string& only_map,
                           float standing_eye);
// The first `most` places a player starts at in `map`, as views from an eye `standing_eye` over
// the start (the game's standing eye height); a map with none: one from the middle of it.
std::vector<View> starts_of(const brush::Map& map, const std::string& name, int most,
                            float standing_eye);

// A map's eye (map units, degrees, pitch down) as a camera's pose at the frame's own near plane,
// and as the world's frame takes it at `seconds`.
ge::camera::Pose eye_pose(const brush::app::MaterialView& eye);
ge::render::FrameView frame_view(const brush::app::MaterialView& eye, double seconds);

// How far two frames part at each pixel: black within 4 levels, amber within 16, red beyond;
// the shares within each (%) and the mean difference of a colour (levels).
lab::Picture parted(const lab::Picture& a, const lab::Picture& b, double* within4, double* within16,
                    double* mean);
// The picture's mean level, 0 .. 255, over its three colours.
double brightness(const lab::Picture& p);

}  // namespace ge::classic::labs
