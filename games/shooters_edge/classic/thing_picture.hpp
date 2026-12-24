// A THING'S PICTURE AS ITS OWN GAME'S BAR SHOWS IT, whichever classic game it is from, for the bar
// of a game that wears it (classic remix's `cr_items`; the names are profiles/thing_labels.hpp's):
// `gfx.wad/NAME` from Quake's archive of pictures in its palette's colours, a `.pcx` with Quake
// II's see-through colour cut out, and anything else as content/open.hpp's `open_picture` reads it.
//
// A game that keeps two of a picture, one dark for a list and one lit for the thing in use
// (`NAME_select` beside `NAME`), is asked for the lit one: the dark one is nearly black and is lost
// on another game's bar.
//
// `square/NAME` is NAME in the middle of a clear square as wide as its longer side, for a bar whose
// places are square.
//
// `fitted` lays one into the space another picture leaves: whole, keeping its shape, in the middle
// of a clear ground.
//
// ge:summary A thing's bar picture read from its own game's packs, and fitted into another's space
// ge:keywords thing_picture fitted-picture gfx-wad pcx weapon-icon bar-icon cr_items
// ge:keywords lit-picture select-icon
// ge:skill classic ui
// ge:test tests/shooters_edge_thing_labels_test.cpp
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "shooters_edge/classic/content/files.hpp"
#include "ui/image.hpp"

namespace ge::classic {

// `name` squared ("" stays "").
std::string squared_name(std::string_view name);
// Whether `name` is one only `thing_picture` reads (Quake's archive, Quake II's pictures, a
// squared one).
bool thing_picture_name(std::string_view name);
// The picture `name`; nothing when `files` do not hold it or it does not read.
std::optional<ui::Image> thing_picture(const content::SearchPath& files, std::string_view name);
// `from` in the middle of a clear `width` x `height`, as large as fits.
ui::Image fitted(const ui::Image& from, int width, int height);

}  // namespace ge::classic
