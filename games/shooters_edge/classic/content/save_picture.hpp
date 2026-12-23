// THE PICTURE IN A SAVE of ours (files.hpp's `saves/<name>.save`; docs/saves.md § Pictures of a
// save): put in once the window's frame of that moment has come back, and read for LOAD and SAVE.
//
// The save is written at once and the picture follows a frame or two later, so saving never waits
// on the GPU: `add_save_picture` writes the file again, every chunk as it was and the picture first
// after the meta (one it already had is replaced). A save that is gone by then, or that is not the
// engine's save file, is left alone.
//
// ge:summary A save's own picture in the game's folder: put into the file, read back, its stamp
// ge:keywords save-picture add_save_picture read_save_picture save_stamp pict thumbnail load-page
// ge:skill classic save
// ge:test tests/classic_content_save_picture_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic::content {

// `rgba` (width x height) made small and put in the save `name`. True with nothing done when there
// is no such save to put it in; false with the reason when the file could not be written.
bool add_save_picture(const SearchPath& path, const std::string& name, int width, int height,
                      std::span<const uint8_t> rgba, std::string& error);

// The save `name`'s own picture into `out`; false when the save has none (or there is no save).
bool read_save_picture(const SearchPath& path, const std::string& name, ge::assets::Image& out);

// What tells one writing of the save `name` from another (its time and size); "" when there is no
// save of ours by that name. For a reader that keeps the picture.
std::string save_stamp(const SearchPath& path, const std::string& name);

}  // namespace ge::classic::content
