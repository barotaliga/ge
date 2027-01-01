// WHAT THE PLAYER'S HANDS ASK FOR IN RETURN TO CASTLE WOLFENSTEIN BEYOND THE KEYS EVERY SHOOTER
// HAS: the keys held (use, kick, reload, lean, sprint, the binoculars, a held item), the words
// typed for a weapon, an item or the zoom, and the settings that say how those behave.
//
//   add_rtcw_hand_words(console);                       // while the game is loaded
//   add_rtcw_hand_cvars(console.cvars(), rtcw_own_hands());
//   rtcw_hands_command(rtcw_own_hands(), command);      // each move of a joined game
//   for (RtcwHandsWord& w : std::exchange(rtcw_own_hands().words, {})) ...  // rtcw_select.hpp
//
// - One for the program, as the keyboard is: the words write it, a joined game reads it
//   (net/rtcw_remote.hpp).
// - A key pressed and let go between two moves still reaches the next move.
// - Where every game has a word already with another meaning (`+zoom` narrows the view,
//   `+attack2` fires another weapon), the game's meaning holds while the game is loaded and ours
//   comes back after it.
// - With the use key held, a step to the side leans round the corner instead.
//
// ge:summary Return to Castle Wolfenstein's own keys, weapon words and their settings
// ge:keywords rtcw rtcw_own_hands add_rtcw_hand_words add_rtcw_hand_cvars rtcw_hands_command
// ge:keywords kick reload lean sprint binoculars useitem activate weaponbank zoomin cg_autoswitch
// ge:keywords cg_weaponcycledelay cg_useweapsforzoom cg_zoomdefaultsniper cg_zoomstepsniper
// ge:skill console shooter
// ge:test tests/rtcw_own_hands_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_zoom.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::shooter {
struct KeyToggles;
}  // namespace ge::shooter
namespace ge::console {
class Console;
class Cvars;
}  // namespace ge::console

namespace shooters_edge::client {

struct RtcwHandsWord {
  std::string word;    // one of rtcw_select.hpp's, or `zoomin`, `zoomout`
  int32_t number = 0;  // what follows it; 0 without one
};

struct RtcwOwnHands {
  uint32_t held = 0;     // a bit a key, in the order of the words' table
  uint32_t pressed = 0;  // went down since the last move
  std::vector<RtcwHandsWord> words;
  bool playing = false;    // the window is in a level of the campaign
  int32_t looked_at = 0;   // the client last under the crosshair, in a match
  bool reloads = true;     // an empty weapon reloads by itself, in a match
  int8_t match_setup = 0;  // the class and the weapon picked, as a match's moves carry them
  RtcwSelectKeys keys;
  RtcwZoomSettings zoom;
  // The window's keys set to toggle (shooter/controls.hpp): with its zoom's setting on, a press
  // puts the binoculars up and the next takes them down. It lets go of them as of a crouch.
  ge::shooter::KeyToggles* toggles = nullptr;
};

// The one the words write and a joined game reads.
RtcwOwnHands& rtcw_own_hands();

// `+<key>` and `-<key>`, and the words, on `c`; those that take a shared word's place go with the
// settings' layer now open.
void add_rtcw_hand_words(ge::console::Console& c);
// The settings, bound onto `hands`, which starts at its defaults and must outlive them.
void add_rtcw_hand_cvars(ge::console::Cvars& v, RtcwOwnHands& hands);

// The keys held put into `command`, whose steps are filled in already; what was pressed is taken.
void rtcw_hands_command(RtcwOwnHands& hands, ge::classic::RtcwCommand& command);

}  // namespace shooters_edge::client
