// A 2D PICTURE OF SEVERAL LAYERS: a material whose script lays more than one picture over the
// screen, or moves or pulses its one, drawn as the game draws it: each stage its own box over what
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
// - **Time**: the art's `seconds`, the clock the caller's frame draws at.
//
// ge:summary A Quake III 2D material's stages drawn as layered boxes: blends, waves, slides, turns
// ge:keywords q3 hud menu stages layers blendfunc filter modulate2x multiply rgbgen wave tcmod
// ge:keywords scroll scale rotate clampmap scan-lines levelshotdetail team-arena menuback pulse
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_stages_test.cpp
#pragma once

#include <optional>

#include "brush/material.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

struct Q3HudArt;
struct Q3HudPicture;

// One layer of a 2D material, its picture read.
struct Q3HudStage {
  ge::ui::Image image;
  ge::ui::Blend blend = ge::ui::Blend::over;
  ge::brush::ColourFrom colour = ge::brush::ColourFrom::unset;
  ge::brush::AlphaFrom alpha = ge::brush::AlphaFrom::identity;
  ge::brush::Wave colour_wave, alpha_wave;
  float constant[4] = {1, 1, 1, 1};
  bool clamp = false;  // its edges held, not repeated
  std::vector<ge::brush::CoordMove> moves;
};

// The 2D layer's mode for a stage's blend factors (no blend: laid over); empty for a pair no
// mode is.
std::optional<ge::ui::Blend> q3_stage_blend(ge::brush::Factor src, ge::brush::Factor dst);

// Whether `m` needs its stages drawn one by one: more than one, or one that moves, pulses or
// blends past laying over and adding.
bool q3_material_layered(const ge::brush::Material& m);

// A wave's value at `seconds` as the game's tables give it (the noise reads as its base).
float q3_wave_at(const ge::brush::Wave& w, double seconds);

// `pic`'s stages over `rect`, its picture's share `s1,t1`-`s2,t2` (0 to 1), `tint` the caller's
// colour, at `art.seconds`.
void q3_draw_stages(ge::ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic,
                    ge::ui::Rect rect, float s1, float t1, float s2, float t2, ge::ui::Color tint);

}  // namespace shooters_edge::client
