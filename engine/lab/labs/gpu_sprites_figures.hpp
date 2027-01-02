// The `gpu-sprites` lab's half about figures: sides and mirrors, recoloured shirts, the shadow
// look, painter's order, pictures before the eye, and what a thousand figures cost. The lab's own
// file makes the scene and hands in how a list of draws becomes a picture.
//
// ge:summary The gpu-sprites lab's figures: sides, recolouring, shadows, the stage, their cost
// ge:keywords lab gpu sprites figure sides mirrored recolour shadow painted stage cost
// ge:skill render labs
#pragma once

#include <functional>
#include <vector>

#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "render/sprites.hpp"
#include "render/view.hpp"

namespace ge::lab::sprite_figures {

struct Shot {
  Picture pic;
  double ms = 0;  // the sprites pass on the GPU
};
using Draw = std::function<Shot(const render::FrameView&, const std::vector<render::SpriteDraw>&,
                                const render::SpriteStage&)>;

// The pictures the shots show, added after the lab's own; returns the first one's number.
uint32_t add_frames(std::vector<render::SpriteFrame>& frames);
// The shadow look the shots are drawn with.
render::SpriteShadow shadow_look();
// The palette and the shirts' tables the walker of numbers is coloured by.
void set_colours(gpu::Device& device, render::Sprites& sprites);
// The shots' ids, in order, for a run with no adapter.
std::vector<std::string> shot_ids();
void shoot(Lab& lab, uint32_t first, int width, const Draw& draw);

}  // namespace ge::lab::sprite_figures
