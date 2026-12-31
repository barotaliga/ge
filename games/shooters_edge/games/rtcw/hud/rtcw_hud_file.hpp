// RETURN TO CASTLE WOLFENSTEIN'S HUD AS ITS PACKS LAY IT OUT: `ui/hud.txt` names the files, each
// a set of small menus (the stamina bar, the health and armour, the hint, the ammunition) whose
// items name what the game draws there. The third generation's kit reads the language
// (gen3/menu_file.hpp) and lays the menus out; what an item shows is rtcw_hud.hpp's.
//
//   RtcwHudFile file;
//   if (!read_rtcw_hud(open, file, &why)) ...        // once: the packs' files through `open`
//   RtcwHudOps ops;
//   rtcw_hud_ops(file, in, ops);                      // each frame: under, the items, over
//
// `in.width` may be left empty: a text is then measured in the file's own fonts. A letter's size
// picks one of three: up to 0.25 the small one, over 0.4 the big one, else the usual. The packs'
// HUD names only the big one, and asks for no other.
//
// A MATCH'S HUD (`in.match`) is laid out by a list of its own, `kRtcwMatchHudList`; its items, and
// what is drawn round them, are rtcw_match_hud.hpp's.
//
// THE SIDES: a menu whose middle is in the field's first 160 units, or its last,
// is held to that edge of a wide screen whole, so its parts stay together.
//
// ge:summary Return to Castle Wolfenstein's HUD read from the packs' files and drawn as one list
// ge:keywords rtcw hud rtcw_hud_file hud-file hud-menu read_rtcw_hud rtcw_hud_ops ownerdraw
// ge:keywords status-bar layout menu-pieces
// ge:skill ui gen3
// ge:test tests/rtcw_hud_file_test.cpp
#pragma once

#include <string>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_file.hpp"
#include "gen3/menu_font.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace shooters_edge::hud {

struct RtcwHudFile {
  ge::gen3::MenuSet set;
  ge::gen3::MenuFonts fonts;
};

inline constexpr const char* kRtcwHudList = "ui/hud.txt";
inline constexpr const char* kRtcwMatchHudList = "ui_mp/hud.txt";  // the multiplayer release's

// False with the reason in `why` when no item could be read; a fault that lost only a part of it
// is told too, and what was read stands.
bool read_rtcw_hud(const ge::gen3::ScriptOpen& open, RtcwHudFile& out, std::string* why,
                   const char* list = kRtcwHudList);

void rtcw_hud_ops(const RtcwHudFile& file, const RtcwHudInput& in, RtcwHudOps& out);

}  // namespace shooters_edge::hud
