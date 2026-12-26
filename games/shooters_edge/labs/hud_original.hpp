// A CLASSIC GAME'S STATUS BAR HELD TO THE ORIGINAL'S, the half every HUD lab shares: the folder
// labs/original_hud.sh wrote (a moment a picture: the original's frame, the same frame with
// nothing drawn over the view, the player's state and the console lines that staged it) read, and
// ours, drawn from that state over the same bare frame, scored against it.
//
// The score is hud_fit.hpp's, over the HUD's own pixels. A moment with no bare frame (Quake's bar
// covers its strip whole) is scored over the strip under the view.
//
//   HudHeld held(lab, "the game's name");
//   for (const HudMoment& m : hud_moments(lab, lab.arg("original")))
//     held.hold(m, draw_ours(m, m.bare), "what to know when the two differ");
//   held.finish();  // the table, worst first
//
// ge:summary HUD labs' original: a folder of the original's moments read, ours scored beside each
// ge:keywords lab hud original hud_moments HudHeld status-bar compare-original
// ge:keywords original_hud.sh side-by-side bare-frame se-hud se-q2-hud se-q3-hud
// ge:skill classic-compare labs ui
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/json_read.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/labs/hud_fit.hpp"

namespace ge::classic::labs {

struct HudMoment {
  std::string name;
  lab::Picture original;           // the original's frame
  lab::Picture bare;               // the same with no HUD: ours is drawn over a copy of it
  int strip = 0;                   // the bare frame's first blacked row; its height when none
  std::vector<std::string> lines;  // the console lines that staged it
  core::FlatJson state;            // the original's state file, flat

  // A value of the state by its key ("health", "ammo.by_weapon.3"); `fallback` when it has none.
  double number(std::string_view key, double fallback = 0) const;
  std::string text(std::string_view key) const;
};

// The moments of `folder` in name order: every <name>.json with its <name>.png. With no
// <name>-bare.png the bare frame is the original's with the strip under the view (the state's
// `refdef`) blacked. A file that does not read fails the lab and is left out; so does a folder
// with none.
std::vector<HudMoment> hud_moments(lab::Lab& lab, const std::string& folder);

// The software renderers' tint over what ours drew: `rgba` (sRGB 0..1 and its share) laid on every
// pixel of the blacked strip and every one over the view that parts from the bare frame, which the
// original tinted already.
void tint_drawn(const HudMoment& m, const double rgba[4], lab::Picture& ours);

class HudHeld {
 public:
  HudHeld(lab::Lab& lab, std::string game) : lab_(lab), game_(std::move(game)) {}
  // Ours for moment `m`, the size of the original's: scored, and pictured beside it (the
  // original, ours, where they part). `known`: what sets them apart on purpose, for the caption.
  void hold(const HudMoment& m, const lab::Picture& ours, std::string_view known = {});
  // The table of every moment held, worst first.
  void finish();

 private:
  struct Row {
    std::string name;
    HudFit fit;
  };
  lab::Lab& lab_;
  std::string game_;
  std::vector<Row> rows_;
};

}  // namespace ge::classic::labs
