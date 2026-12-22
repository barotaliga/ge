// QUAKE III ARENA'S KEYS BY NUMBER: the numbers its modules know a key by and the names a config
// and its menus write. A letter, a digit or a mark is its own lower-case character; the rest are
// numbered from 128 in the game's order (arrows, modifiers, the edit keys, F1 to F15, the keypad,
// five mouse buttons and the wheel, 32 joystick and 16 auxiliary buttons). A number with no name
// is written `0x` and two hex digits, and that spelling is read back too; `;` is SEMICOLON, as a
// config cannot hold it bare. A menu's character event is the character with 1024 added.
//
// ge:summary A gen3 game's key numbers and their names, as its modules and configs use them
// ge:keywords q3 keys key-number key-name keynum uparrow mouse1 mwheelup joy1 aux1 semicolon
// ge:keywords key_name key_number char-flag hex-key-name
// ge:skill gen3 classic input
// ge:test tests/gen3_keys_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::gen3 {

inline constexpr int32_t kKeyyTab = 9, kKeyyEnter = 13, kKeyyEscape = 27, kKeyySpace = 32,
                         kKeyyBackspace = 127, kKeyyUp = 132, kKeyyDown = 133, kKeyyLeft = 134,
                         kKeyyRight = 135, kKeyyInsert = 139, kKeyyDelete = 140,
                         kKeyyPageDown = 141, kKeyyPageUp = 142, kKeyyHome = 143, kKeyyEnd = 144,
                         kKeyyMouse1 = 178, kKeyyMouse2 = 179, kKeyyMouse3 = 180,
                         kKeyyWheelDown = 183, kKeyyWheelUp = 184, kKeyyCount = 233,
                         kCharFlag = 1024;

// The key off the keypad that does a keypad key's work in a menu (an arrow, Enter, an edit key);
// any other key itself.
int32_t main_key(int32_t key);

// The name a config writes for key `key`; "" outside 0..255.
std::string key_name(int32_t key);
// The key a name stands for, any letter case; -1 for none.
int32_t key_number(std::string_view name);

}  // namespace ge::gen3
