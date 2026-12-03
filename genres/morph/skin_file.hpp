// A SKIN FILE: the text that dresses a model of the third family. A model's surfaces each carry
// a name (model.hpp's `Surface`), and a skin file says which material each is drawn with, so one
// mesh serves every look of a figure (its default, its team colours):
//
//   h_head,models/players/sample/head.tga
//   u_torso,models/players/sample/red.tga
//   tag_head,
//
//   const morph::SkinFile skin = morph::read_skin_file(text);
//   const std::string_view material = morph::surface_material(surface, &skin, 0);
//
// - **The text** is words parted by blanks and commas: a surface's name, then its material's.
//   `//` to the line's end and `/* */` are left out; a word in double quotes keeps its blanks.
//   A surface's name is put in lower case (a model's are, on reading) and cut to 63 characters;
//   a pair whose first word holds `tag_` names a tag, not a surface, and is passed over with the
//   comma after it. A word of 1024 characters or more reads as nothing, which ends the file.
// - **A comma belongs to the word before it only when it touches it.** A name with nothing after
//   its comma therefore takes the next line's first word as its material: files are written one
//   pair a line with no blank before the comma, and read as their writers meant.
// - **The material a surface is drawn with**: with a skin that names something, the first pair
//   naming the surface, or the default material (the empty answer) when none does; with no skin
//   (or one of no pairs), the surface's own list by the skin number, wrapped; none listed is the
//   default again.
//
// ge:summary A third-family skin file read into surface and material pairs, and a surface's pick
// ge:keywords skin skin-file read_skin_file surface_material surface material tag md3
// ge:keywords third-family team-skin default-material comma
// ge:skill morph
// ge:test tests/morph_skin_file_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "morph/model.hpp"

namespace ge::morph {

struct SkinFile {
  struct Pair {
    std::string surface;   // lower case
    std::string material;  // as written (a picture's path or a material's name)
  };
  std::vector<Pair> pairs;
};

SkinFile read_skin_file(std::string_view text);

// The material `surface` is drawn with (above); empty: the default material.
std::string_view surface_material(const Surface& surface, const SkinFile* skin, int skin_number);

}  // namespace ge::morph
