// QUAKE III ARENA'S KEYS BY NUMBER: the numbers its modules know a key by and the names a config
// and its menus write. A letter, a digit or a mark is its own lower-case character; the rest are
// numbered from 128 in the game's order (arrows, modifiers, the edit keys, F1 to F15, the keypad,
// five mouse buttons and the wheel, 32 joystick and 16 auxiliary buttons). A number with no name
// is written `0x` and two hex digits, and that spelling is read back too; `;` is SEMICOLON, as a
// config cannot hold it bare. A menu's character event is the character with 1024 added.
//
// ge:summary Quake III Arena's key numbers and their names, as its modules and configs use them
// ge:keywords q3 keys key-number key-name keynum uparrow mouse1 mwheelup joy1 aux1 semicolon
// ge:keywords q3_key_name q3_key_number char-flag hex-key-name
// ge:skill classic input
// ge:test tests/classic_q3_keys_test.cpp
#pragma once

#include "shooters_edge/q3/defs/q3_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::classic {

inline constexpr int32_t kQ3KeyTab = 9, kQ3KeyEnter = 13, kQ3KeyEscape = 27, kQ3KeySpace = 32,
                         kQ3KeyBackspace = 127, kQ3KeyUp = 132, kQ3KeyDown = 133, kQ3KeyLeft = 134,
                         kQ3KeyRight = 135, kQ3KeyMouse1 = 178, kQ3KeyCount = 233,
                         kQ3CharFlag = 1024;

// The name a config writes for key `key`; "" outside 0..255.
std::string q3_key_name(int32_t key);
// The key a name stands for, any letter case; -1 for none.
int32_t q3_key_number(std::string_view name);

}  // namespace ge::classic
