// Tests: Quake III Arena's key numbers and names (q3/defs/q3_keys.hpp): letters are themselves,
// the named keys both ways in any case, the joystick and extra buttons counted, a nameless number
// in hex and read back.
//
// ge:summary Tests: Quake III Arena's key numbers and names both ways
// ge:keywords test q3 keys key-name q3_key_name q3_key_number
// ge:skill classic testing
#include "check.hpp"
#include "shooters_edge/q3/defs/q3_keys.hpp"

namespace gc = ge::classic;

TEST(keys_are_named_both_ways) {
  CHECK(gc::q3_key_name('a') == "a");
  CHECK(gc::q3_key_name('A') == "a");
  CHECK(gc::q3_key_name(';') == "SEMICOLON");
  CHECK(gc::q3_key_name(gc::kQ3KeyUp) == "UPARROW");
  CHECK(gc::q3_key_name(gc::kQ3KeyMouse1) == "MOUSE1");
  CHECK(gc::q3_key_name(184) == "MWHEELUP");
  CHECK(gc::q3_key_name(185) == "JOY1");
  CHECK(gc::q3_key_name(216) == "JOY32");
  CHECK(gc::q3_key_name(232) == "AUX16");
  CHECK(gc::q3_key_name(240) == "0xf0");
  CHECK(gc::q3_key_name(300).empty());
  CHECK(gc::q3_key_number("uparrow") == gc::kQ3KeyUp);
  CHECK(gc::q3_key_number("KP_ENTER") == 169);
  CHECK(gc::q3_key_number("semicolon") == ';');
  CHECK(gc::q3_key_number("0xF0") == 240);
  CHECK(gc::q3_key_number("aux16") == 232);
  CHECK(gc::q3_key_number("Q") == 'q');
  CHECK(gc::q3_key_number("NOSUCHKEY") == -1);
}
