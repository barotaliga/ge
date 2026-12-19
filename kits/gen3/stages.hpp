// A 2D PICTURE OF SEVERAL LAYERS: a material whose script lays more than one picture over the
// screen, or moves or pulses its one, drawn as a game of the third generation draws one
// (Quake III Arena's menus and HUD): each stage its own box over what
// is below, in the script's order.
//
// - **Blend**: the stage's pair of blend factors names the 2D layer's mode (`filter` multiplies
//   what is below, `GL_DST_COLOR GL_SRC_COLOR` scales it by twice the picture about mid grey,
//   `add` adds light); a pair no mode is laid over.
// - **Colour**: as the game's 2D pictures are lit, where 1 is the screen's own white: white by the
//   script is lit `white_gain` times as bright, the default light 1, a wave its value (0 to 1),
//   the caller's colour only for a stage that asks for it (`rgbGen vertex`). A stage that scales
//   what is below reads its colour before that lift.
// - **Moves**: slides and scales move the picture's corners (a repeating picture tiles past its
//   edge); a turn turns the box about its middle, kept inside the picture's square.
// - **Time**: the caller's `seconds`, the clock its frame draws at.
//
// ge:summary A 2D material's stages drawn as layered boxes: blends, waves, slides, turns
// ge:keywords hud menu stages layers blendfunc filter modulate2x multiply rgbgen wave tcmod
// ge:keywords scroll scale rotate clampmap scan-lines levelshotdetail team-arena menuback pulse
// ge:keywords stage_blend material_layered wave_at draw_stages
// ge:skill gen3 ui
// ge:test tests/gen3_stages_test.cpp
#pragma once

#include <optional>
#include <span>
#include <vector>

#include "brush/material.hpp"
#include "ui/draw.hpp"

namespace ge::gen3 {

struct Stage {
  ui::Image image;
  ui::Blend blend = ui::Blend::over;
  brush::ColourFrom colour = brush::ColourFrom::unset;
  brush::AlphaFrom alpha = brush::AlphaFrom::identity;
  brush::Wave colour_wave, alpha_wave;
  float constant[4] = {1, 1, 1, 1};
  bool clamp = false;  // its edges held, not repeated
  std::vector<brush::CoordMove> moves;
};

// The 2D layer's mode for a stage's blend factors (no blend: laid over); empty for a pair no
// mode is.
std::optional<ui::Blend> stage_blend(brush::Factor src, brush::Factor dst);

// Whether `m` needs its stages drawn one by one: more than one, or one that moves, pulses or
// blends past laying over and adding.
bool material_layered(const brush::Material& m);

// A wave's value at `seconds` as the game's tables give it (the noise reads as its base).
float wave_at(const brush::Wave& w, double seconds);

// `stages` over `rect`, the picture's share `s1,t1`-`s2,t2` (0 to 1), `tint` the caller's
// colour, at `seconds`; white by the script lit `white_gain` times the screen's white.
void draw_stages(ui::DrawList& dl, std::span<const Stage> stages, double seconds, float white_gain,
                 ui::Rect rect, float s1, float t1, float s2, float t2, ui::Color tint);

}  // namespace ge::gen3
