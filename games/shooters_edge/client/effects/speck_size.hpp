// THE CLASSIC LOOK'S SPECKS SIZED BY THEIR DEPTH as Quake's and Quake II's renderers drew them
// (classic/app/classic_specks.hpp): each thrown speck's size times its share at its depth in front
// of the eye; a puff of smoke, which grows, keeps its own.
//
// ge:summary Each classic speck's size by its depth before the eye, for a frame's specks at once
// ge:keywords classic-specks speck-size depth size_classic_specks software-square gl-dot
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_worn_effects_test.cpp
#pragma once

#include <span>

#include "render/particles.hpp"

namespace shooters_edge::client {

struct SpeckView {
  double eye[3] = {0, 0, 0};      // world m
  double forward[3] = {0, 0, 1};  // unit
  double width_px = 640;
  double focal_px = 320;  // pixels a thing covers standing as far away as it is wide
  bool software = false;  // the software renderer's square, else the 3D card's dot
  bool quake = false;     // the dot is Quake's, else Quake II's times `gl_share`
  double gl_share = 1;
};
void size_classic_specks(std::span<ge::render::Particle> specks, const SpeckView& view);

}  // namespace shooters_edge::client
