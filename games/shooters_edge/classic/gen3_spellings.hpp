// THE THIRD GENERATION'S OWN SPELLINGS, the same words in every game on that technology: the
// settings, commands and key names its configs and its menus are written with, each a synonym of
// ours. A game calls `add_gen3_spellings` once its settings are registered, then registers what it
// means otherwise under a name of its own.
//
// ge:summary The third generation's spellings of our settings, commands and keys, for every
// ge:summary game on its technology
// ge:keywords gen3 spellings synonym config-names cl_freelook s_volume com_maxfps cg_fov r_gamma
// ge:keywords cg_drawgun cg_thirdperson vstr key-spelling joy1 aux1 hex-key-name
// ge:keywords cg_viewsize viewsize bind_gen3_view_size com_introplayed
// ge:keywords cl_freezedemo logfile numbered-buttons button1 button4 held-button
// ge:keywords take_gen3_buttons add_gen3_buttons
// ge:skill classic console
// ge:test tests/classic_gen3_spellings_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::console {
class Console;
class Cvars;
}  // namespace ge::console

namespace ge::classic {

// Each spelling of a setting registered now becomes a synonym of ours (one ours does not have is
// left out), a value a config set under it before carried over; then the commands' spellings and
// `vstr`; then the program's own names: `com_introplayed` (whether the intro film was shown: the
// first start's, content/load_order.hpp) and `cl_freezeDemo` (holds a playing demo on its frame).
void add_gen3_spellings(ge::console::Console& c);

// The view's share of the screen in these games, percent, bound to `share`: their own `viewsize`
// (30 to 100; the other games' sizes their status bars), so the shared sizeup and sizedown step
// it, with `cg_viewsize` its spelling. A value a config set under the spelling before the game was
// loaded is carried over.
void bind_gen3_view_size(ge::console::Cvars& v, int& share);

// THE NUMBERED BUTTONS of a player's move, held by `+button<n>` in the window: every move sent to a
// joined game carries them. One set for the program, as the keyboard is. The game's join takes them
// when it makes a move: bit n for button n, those down now and any pressed and let go since the
// last one taken.
int32_t take_gen3_buttons();
// `+<name>` and `-<name>`: button `bit` held; `does` is what it is for, as its help says. Nothing
// where the game has a command of that name already.
void add_gen3_button(ge::console::Console& c, const std::string& name, int bit,
                     std::string_view does);
// The two every game of the generation has: `+button1` (the chat balloon) and `+button4` (the
// walk). For a game whose join takes the buttons.
void add_gen3_buttons(ge::console::Console& c);

// A key as the generation's configs name it, in our name: the pad's buttons by joystick number
// (`JOY1`), its hat (`AUX1` to `AUX4`), a key by its number in hex; "" when it is none of these.
std::string gen3_key_spelling(std::string_view part);

}  // namespace ge::classic
