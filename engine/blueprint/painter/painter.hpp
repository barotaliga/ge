// THE PAINTER: textures of an old game that never was, with everything about them known. It invents
// a surface eight times finer than the picture it will make (what it is built of, how high it
// stands, how it takes light), lights it with the lamp a texture artist paints by, shrinks it to 64
// texels and drops it into a small palette. The reader (reader.hpp) learns to undo exactly that,
// from these alone: no texture of any game, and no photograph, is ever shown to it.
//
// ge:summary Synthetic painted textures from a seed, with their known colour, height and material
// ge:keywords painter synthetic training truth palette dither lamp emboss tile wrap reader seed
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#pragma once

#include "blueprint/painter/easel.hpp"

namespace ge::blueprint::painter {

struct Painted {
  LabPlanes small;  // kTexels a side: what the player's file would hold
  LabPlanes lit;    // kSide a side: the picture before it was made small
  Plane light;  // how much of the lit colour is lamp: the cube root of the light (1 on a flat face)
  Plane height;  // texels
  Plane rough, metal;
  std::vector<uint8_t> kind;  // kTexels a side: what most of each texel is
};
Painted paint_one(uint32_t seed);

}  // namespace ge::blueprint::painter
