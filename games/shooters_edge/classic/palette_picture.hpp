// A CLASSIC PACK'S PICTURE IN COLOUR: an indexed picture (vfs/wad.hpp's IndexedPicture, a `.lmp`
// or a wad's entry) coloured by the pack's 768-byte palette, one index see-through. Every classic
// game's menus, status bars and consoles read their pictures through it.
//
// ge:summary A classic pack's indexed picture coloured by its palette, one index see-through
// ge:keywords palette palette_picture indexed-picture lmp see-through pack-picture classic
// ge:skill classic ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "ui/image.hpp"
#include "vfs/wad.hpp"

namespace ge::classic {

// `p` coloured by its 768-byte `palette`, index `clear` see-through.
ge::ui::Image palette_picture(const ge::vfs::IndexedPicture& p, std::span<const uint8_t> palette,
                              int clear);

}  // namespace ge::classic
