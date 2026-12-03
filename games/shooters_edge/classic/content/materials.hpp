// A GAME'S MATERIALS FROM ITS FILES: every material script under `scripts/` read into one book
// (brush/material.hpp), the scripts taken in the order the game itself lists them
// (files.hpp's `files_as_listed`), since which of two definitions of one name is found depends
// on where their scripts stand in that listing (material.hpp says how). What a script may count
// on comes from the same files: a picture is there when the files hold it under the name the
// script gives (a `.tga` also as the `.jpg` of the same name), and a video plays when its file
// is there and starts as a video does (`video/<name>` for a bare name).
//
//   const content::MaterialSet set = content::open_materials(files);
//   const brush::Material* wall = set.book.find("textures/base_wall/concrete");
//
// A load-time call: every script is read and every material built once, a few milliseconds for a
// game's whole set.
//
// ge:summary A game's material scripts read from its files into one book, in the game's order
// ge:keywords open_materials material_files materials shader-scripts scripts material-book
// ge:keywords has_picture has_video listing-order content-layer q3
// ge:skill classic brush
// ge:test tests/classic_content_materials_test.cpp
#pragma once

#include <string>
#include <vector>

#include "brush/material.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic::content {

// What a script may count on, answered from `files` (which the answers keep a reference to, so
// it outlives them).
brush::MaterialFiles material_files(const SearchPath& files);

struct MaterialSet {
  brush::MaterialBook book;
  std::vector<std::string> scripts;  // the scripts read, by path, in the order they were listed
};

// Every script the files hold, read. A game with no script gives an empty book.
MaterialSet open_materials(const SearchPath& files, const brush::MaterialOptions& options = {});

}  // namespace ge::classic::content
