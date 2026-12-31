// ANOTHER GAME'S WEAPON ON THIS GAME'S STATUS BAR (`sv_wear`, rtcw_worn_looks.hpp): its count and
// its icon, read off that game's packs.
//
//   art.open = rtcw_worn_pictures(remix_files, std::move(art.open));   // names that begin "worn:"
//   hud::RtcwHudWorn worn;
//   if (rtcw_worn_told(*view, true, &worn)) in.worn = &worn;
//
// A name after "worn:" is a picture file, or "<wad>:<lump>": a picture in a wad, in the palette of
// the game that keeps its pictures so.
//
// ge:summary A worn weapon's rounds and icon for the HUD, the icon off its own game's packs
// ge:keywords rtcw classic-remix worn-pictures
// ge:keywords rtcw_worn_pictures rtcw_worn_told weapon-icon wad-lump
// ge:skill ui classic
// ge:test tests/rtcw_worn_things_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <memory>

#include "gen3/screen_parts.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace shooters_edge::client {

// `own` opens every other name.
ge::gen3::OpenPicture rtcw_worn_pictures(
    std::shared_ptr<const ge::classic::content::SearchPath> files, ge::gen3::OpenPicture own);

// False when the player of `view` holds this game's own weapon. `pictured`: the packs are open, so
// an icon is named.
bool rtcw_worn_told(const RtcwDemoView& view, bool pictured, hud::RtcwHudWorn* out);

}  // namespace shooters_edge::client
