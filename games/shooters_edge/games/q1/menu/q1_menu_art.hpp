// QUAKE'S MENU PICTURES: the set Quake's classic menu draws (`ClassicArt`, classic_art.hpp), read
// off the player's packs in Quake's own formats, and the stand-in painted in code that the labs and
// the tests draw with.
//
// ge:summary Quake's menu pictures read off the packs, and the painted stand-in set
// ge:keywords q1-menu quake menu pictures lmp wad conchars palette fixture load_q1_menu_art
// ge:skill ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/classic_art.hpp"

namespace shooters_edge::menu {

// Every picture Quake's menu draws, read through `find`, each upgraded through `upgrade` when
// it is set (`PictureUpgrade`, classic_art.hpp). False with the reason when the files lack the
// palette, the glyph sheet or the main menu's strip; a picture missing past those is left out (its
// page falls back to the glyphs).
bool load_q1_menu_art(const FindFile& find, ClassicArt* out, std::string* error,
                      const PictureUpgrade& upgrade = {});

// The pictures' names the view reads (without the folder and the extension).
std::span<const std::string_view> q1_menu_picture_names();

// The labs' and the tests' stand-in: the palette, a `gfx.wad` holding a glyph sheet and every
// menu picture, painted in code in the pack's formats, as path and bytes.
std::map<std::string, std::vector<uint8_t>, std::less<>> q1_menu_fixture_files();

}  // namespace shooters_edge::menu
