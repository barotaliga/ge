// Tests: Quake III Arena's key numbers and names (gen3/keys.hpp): letters are themselves,
// the named keys both ways in any case, the joystick and extra buttons counted, a nameless number
// in hex and read back.
//
// ge:summary Tests: Quake III Arena's key numbers and names both ways
// ge:keywords test q3 keys key-name key_name key_number
// ge:skill classic testing
#include "check.hpp"
#include "gen3/keys.hpp"

TEST(keys_are_named_both_ways) {
  CHECK(ge::gen3::key_name('a') == "a");
  CHECK(ge::gen3::key_name('A') == "a");
  CHECK(ge::gen3::key_name(';') == "SEMICOLON");
  CHECK(ge::gen3::key_name(ge::gen3::kKeyyUp) == "UPARROW");
  CHECK(ge::gen3::key_name(ge::gen3::kKeyyMouse1) == "MOUSE1");
  CHECK(ge::gen3::key_name(184) == "MWHEELUP");
  CHECK(ge::gen3::key_name(185) == "JOY1");
  CHECK(ge::gen3::key_name(216) == "JOY32");
  CHECK(ge::gen3::key_name(232) == "AUX16");
  CHECK(ge::gen3::key_name(240) == "0xf0");
  CHECK(ge::gen3::key_name(300).empty());
  CHECK(ge::gen3::key_number("uparrow") == ge::gen3::kKeyyUp);
  CHECK(ge::gen3::key_number("KP_ENTER") == 169);
  CHECK(ge::gen3::key_number("semicolon") == ';');
  CHECK(ge::gen3::key_number("0xF0") == 240);
  CHECK(ge::gen3::key_number("aux16") == 232);
  CHECK(ge::gen3::key_number("Q") == 'q');
  CHECK(ge::gen3::key_number("NOSUCHKEY") == -1);
}
