// QUAKE III ARENA'S FLAMING BANNER: the model its packs carry for the top of the main menu
// (`models/mapobjects/banner/banner5`), drawn on the CPU into a picture the menu lays across the
// top 120 rows of its 640 x 480 screen (q3_look.hpp); and the drawer of any other model of its
// packs shown small in 2D (client/q3_hud_figures.hpp). The banner hangs 300 units in front of the
// eye and 32 below it, seen through a view 60 degrees wide and 19.6875 high, and sways five degrees
// either way round its upright, once in 31 seconds.
//
// Each part of the model is drawn by the material the packs' own script gives it, read into the
// brush plugin's material table and worked here a stage at a time: a stage's picture found by the
// part's own coordinates or by the eye's mirror image in the surface, moved as the script says
// (scaled, slid, turned, stretched, swung), its brightness steady or riding a wave, and either
// covering what is behind it, laid over it by its alpha, tinting it or added to it as light. A
// stage the scripts light takes the pose's light, worked out a vertex by the file's own normals;
// one in its full colours shows them at twice their strength, as the game's screen does; a picture
// drawn smaller than it is reads the nearest of its halved copies. Parts that cover are drawn
// first, nearest wins; light is added over them wherever nothing nearer covers.
//
// ge:summary Quake III Arena's flaming menu banner, and any small model of its packs, on the CPU
// ge:keywords q3-menu quake-iii-arena banner model flames additive layers scroll sway raster cpu
// ge:keywords material stages environment mirror turbulence wave depth q3_banner_of glow-figure
// ge:keywords model-picture lit-model vertex-light mip-chain skin-file
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "brush/material.hpp"
#include "morph/model.hpp"
#include "morph/skin_file.hpp"
#include "ui/image.hpp"

namespace shooters_edge::menu {

// One stage of a part's material.
struct Q3BannerLayer {
  ge::ui::Image picture;
  bool adds = false;      // its light is added to what is behind; false: it covers it
  bool mirrored = false;  // found by the eye's mirror image in the surface, not the part's own
  std::vector<ge::brush::CoordMove> moves;
  ge::brush::Wave wave;   // its brightness; no cycle: steady at full
  bool by_alpha = false;  // weighed by its alpha: laid over what is behind, or added so much of it
  bool tints = false;     // what is behind it is multiplied by it
  bool lit = false;       // its brightness is the pose's light's
  float gain = 1;         // its colours' strength on the screen: 2 for a script's full colours
  std::vector<ge::ui::Image> smaller = {};  // the picture halved again and again; empty: read whole
};

// A run of the model's triangles and the stages that draw it.
struct Q3BannerPart {
  uint32_t first = 0, count = 0;  // into `idx`
  std::vector<Q3BannerLayer> layers;
  bool cut = false;  // nothing is drawn where the first stage's alpha is under a half
  // Drawn only where its triangles go round counter-clockwise as seen, as a script without `cull`
  // is.
  bool one_side = false;
  bool covers() const { return !layers.empty() && !layers.front().adds; }
};

struct Q3Banner {
  std::vector<float> pos;     // xyz a vertex, the model's units (x ahead, y left, z up)
  std::vector<float> normal;  // xyz a vertex, unit length; empty: every one faces the eye
  std::vector<float> st;      // two a vertex, 0..1 across a picture
  std::vector<uint32_t> idx;  // three a triangle
  std::vector<Q3BannerPart> parts;

  bool ready() const {
    for (const Q3BannerPart& p : parts)
      if (p.count >= 3 && !p.layers.empty() && !p.layers.front().picture.empty()) return true;
    return false;
  }
  // Whether its picture changes with the clock.
  bool moves() const {
    for (const Q3BannerPart& p : parts)
      for (const Q3BannerLayer& l : p.layers)
        if (!l.moves.empty() || l.wave.cycle != ge::brush::Cycle::none) return true;
    return false;
  }
};

// Where a model stands before the eye and how wide the eye sees, in the eye's own axes: ahead,
// left, up.
struct Q3BannerPose {
  double origin[3] = {0, 0, 0};                           // the model's origin
  double axis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};  // the model's x, y and z
  double reach_w = 1, reach_h = 1;  // the tangent of half the view's width and of half its height
  // What lights a lit stage, in parts of its own colours: all round, and from `to_light` (in the
  // eye's axes, any length).
  float ambient = 1, direct = 0;
  double to_light[3] = {-1, 0, 0};
};

// The menu's own pose at `t` seconds: 300 units ahead, 32 below, swaying (above).
Q3BannerPose q3_banner_menu_pose(double t);

// The banner at `t` seconds as a `width` x `height` picture: its light, see-through where none
// falls. Empty when the banner is not ready.
ge::ui::Image draw_q3_banner(const Q3Banner& banner, int width, int height, double t);
ge::ui::Image draw_q3_banner(const Q3Banner& banner, const Q3BannerPose& pose, int width,
                             int height, double t);

// A material by its name (lower case, no ending), or null; a picture file by its path (a .tga
// name may be a .jpg), or nothing.
using Q3BannerMaterial = std::function<const ge::brush::Material*(std::string_view name)>;
using Q3BannerPicture = std::function<std::optional<ge::ui::Image>(std::string_view path)>;

// `model`'s first frame with each surface's material worked into its stages; a surface with no
// script is its picture alone, covering and lit. `skin` names the materials by surface in place of
// the file's (a head's skin file). `light_only`: only the surfaces whose every stage adds
// light are kept.
Q3Banner q3_banner_of(const ge::morph::Model& model, const Q3BannerMaterial& material,
                      const Q3BannerPicture& picture, bool light_only,
                      const ge::morph::SkinFile* skin = nullptr);

}  // namespace shooters_edge::menu
