// QUAKE'S STATUS BAR PICTURES: the player's own copy of Quake's status bar pictures read
// into the HUD's set (art.hpp) by what each shows, from either of two places that hold the same
// pixels:
//
//   - the PACKS themselves (`classic_art_from_packs`): every picture lump of the packs' graphics
//     archive (`gfx.wad`) and its glyph sheet, turned into colours through `gfx/palette.lmp`
//     (index 255 see-through in a picture, index 0 in the glyph sheet). This is what the window
//     reads at start, so the classic status bar shows with no tool run first;
//   - classic-enhance's local CACHE (`classic_art(dir)`): `pictures/<name>.png`, the same
//     pictures as its pictures stage left them, for a lab or a tool that has no packs open.
//
// They are drawn at one picture pixel per art pixel, sampled nearest, so the classic status bar
// looks as it did; the counts on the inventory bar are drawn from the pack's own glyph sheet,
// its gold figures included.
//
// ENHANCED (`scr_upscale`, on by default): given an `upgrade`, each picture is swapped for
// classic-enhance's upscaled copy of it (its pictures stage, `cached_picture`), and the set's
// density is that copy's scale, so the same status bar is drawn at four picture pixels an art
// pixel, filtered. A picture the cache lacks is the pack's own scaled up nearest to the same
// density, so one set never mixes sizes.
//
// WHOSE PICTURES: the window draws a classic game's own whenever its folder is open, never the free
// set in their place, and the free set only for Shooter's Edge's own content
// (client/content/classic_pictures.hpp's `hud_art_of`). Quake's adapter
// (games/q1/client/qw_adapter.cpp's `pictures`) reads them for the window, the menu and the demo
// video; nothing shared calls here.
//
// Nothing here ships or is committed: the pictures are read at run time from the player's
// packs or cache. The crosshair is the glyph sheet's '+', as Quake drew it; the pack
// has no health icon, so the looks that show one show the portrait.
//
// ge:summary Quake's status bar pictures read from the player's packs or classic-enhance's cache
// ge:keywords hud classic-art classic-enhance cache pictures png status-bar portrait digits
// ge:keywords glyph-sheet conchars crosshair gfx-wad palette packs q1-hud
// ge:keywords enhanced upgrade scr_upscale density upscaled
// ge:skill ui
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "shooters_edge/hud/art.hpp"

namespace shooters_edge::hud {

// The classic set from whatever `find` reads; false with the first missing picture named in
// `*error` (`where` says where the pictures were looked for).
bool classic_art(const PictureFind& find, std::string_view where, HudArt* out, std::string* error);

// The classic set from the PNGs in `dir` (classic-enhance's `pictures/`, or
// `upscaled/textures/wad/` for its upscaled copies, the density read off the bar's width); false
// with the first missing or unreadable picture named in `*error`.
bool classic_art(const std::filesystem::path& dir, HudArt* out, std::string* error);

// The classic set straight from the packs' `gfx.wad` in `gfx/palette.lmp`'s colours, each picture
// upgraded through `upgrade` when it is set (above); false with the reason when the packs lack the
// palette, the archive or a picture of the set.
bool classic_art_from_packs(const FileFind& find, HudArt* out, std::string* error,
                            const PictureUpgrade& upgrade = {});

}  // namespace shooters_edge::hud
