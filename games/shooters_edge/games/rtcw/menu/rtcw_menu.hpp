// RETURN TO CASTLE WOLFENSTEIN'S MENU TABLE: the shell's pages (main_menu.hpp) with the game's own
// doors: its root (PLAY, LOAD GAME, OPTIONS and the rest on one line), the strip ESCAPE opens in a
// level, the four pages of its keys, its saves and its sounds, all drawn in its look
// (rtcw_look.hpp). What the packs lay out themselves (the briefing, the notebook) is
// rtcw_pages.hpp.
//
// ge:summary Return to Castle Wolfenstein's menu table: root, in-level strip, controls, saves
// ge:keywords rtcw menu rtcw_menu menu-table root ingame leave controls look move shoot misc
// ge:keywords quicksave save-slots call-vote
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"
#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

// What is played as the menu opens: the strip offers a match's sides and its votes, and the
// campaign's saves. The game's window keeps it.
struct RtcwMenuNow {
  struct Player {
    int32_t client = 0;
    std::string name;
  };
  bool match = false;  // joined to a multiplayer server
  std::vector<Player> players;
  // The maps a match is played on, told while the campaign's packs are mounted: they hold none.
  std::vector<std::string> match_maps;
  int32_t votable = hud::kRtcwVoteAll;  // what its server lets be voted on (RtcwVotable)
};
RtcwMenuNow& rtcw_menu_now();

// The kinds of match, by the number a server plays each by.
inline constexpr Choice kRtcwMatchTypes[] = {
    {"OBJECTIVE", "5"}, {"STOPWATCH", "6"}, {"CHECKPOINT", "7"}, {"CAPTURE & HOLD", "8"}};

const MenuTable& rtcw_menu();
// The keys its controls pages offer.
std::span<const Control> rtcw_keys();
// Its part of the modern menu (rtcw_modern.cpp).
const ModernParts& rtcw_modern_parts();

}  // namespace shooters_edge::menu
