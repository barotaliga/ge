// THE VIEWS A QUAKE III LAB DRAWS A MAP FROM, and how far two frames of one view part: the
// eyes the game's own frames were taken from (a folder of `<name>.json` beside `<name>.png`, as
// porting/parity/q3-look/shots.sh writes them), or the map's first player starts when there
// are none; then two pictures of one view compared pixel by pixel.
//
//   std::vector<lm::View> views = lm::views_of(lab, folder, "q3dm1");
//   if (views.empty()) views = lm::starts_of(map, "q3dm1", 2);
//   double within4, within16, mean;
//   gl::Picture apart = lm::parted(view.original, ours, &within4, &within16, &mean);
//
// ge:summary Quake III labs' views: the original frames' eyes or player starts; two frames compared
// ge:keywords lab q3-look se-q3-world view views_of starts_of parted within-4-levels brightness
// ge:keywords original-frame player-start eye pixel-match
// ge:skill classic labs
#pragma once

#include <array>
#include <string>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/map.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"

namespace ge::classic::labs {

struct View {
  std::string id;  // the shot's name
  std::string map;
  brush::app::MaterialView eye;
  brush::app::MaterialView figure_eye;  // with a figure: the eye behind it
  std::array<float, 3> origin{};        // where the player stands whose eye it is
  std::array<float, 3> velocity{};      // how fast he moves, units a second
  float eye_height = 26;                // his eye over his origin (less crouched, under it dead)
  bool dead = false;                    // his health is gone
  lab::Picture original;                // the game's own frame from this eye; width 0: none
};

// The views of `folder`: every <name>.json with its <name>.png, in name order; with `only_map`
// only that map's. A file that is no view fails the lab and is left out.
std::vector<View> views_of(lab::Lab& lab, const std::string& folder, const std::string& only_map);
// The first `most` places a player starts at in `map`, as views from a standing eye; a map with
// none: one from the middle of it.
std::vector<View> starts_of(const brush::Map& map, const std::string& name, int most);

// How far two frames part at each pixel: black within 4 levels, amber within 16, red beyond;
// the shares within each (%) and the mean difference of a colour (levels).
lab::Picture parted(const lab::Picture& a, const lab::Picture& b, double* within4, double* within16,
                    double* mean);
// The picture's mean level, 0 .. 255, over its three colours.
double brightness(const lab::Picture& p);

}  // namespace ge::classic::labs
