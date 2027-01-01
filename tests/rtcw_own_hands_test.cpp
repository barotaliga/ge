// Return to Castle Wolfenstein's own keys and words (games/rtcw/client/rtcw_own_hands.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's own keys, weapon words and their settings
// ge:keywords rtcw keys lean kick words settings test
// ge:skill console shooter
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooter/controls.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

gc::RtcwCommand made(int right = 0) {
  gc::RtcwCommand c;
  c.right_move = int8_t(right);
  cl::rtcw_hands_command(cl::rtcw_own_hands(), c);
  return c;
}

}  // namespace

TEST(the_binoculars_stay_up_until_the_next_press_when_set_to_toggle) {
  ge::console::Console con;
  ge::shooter::KeyToggles toggles;
  cl::rtcw_own_hands() = {};
  cl::rtcw_own_hands().toggles = &toggles;
  cl::add_rtcw_hand_words(con);
  const auto press = [&] {
    con.execute("+zoom");
    con.execute("-zoom");
    return (made().weapon_buttons & gc::kRtcwWeaponZoom) != 0 &&
           (made().weapon_buttons & gc::kRtcwWeaponZoom) != 0;
  };
  CHECK(!press());  // held as the game has it: gone when the key is
  toggles.zoom = true;
  CHECK(press());
  CHECK(!press());
  CHECK(press());
  toggles.zoom_on = false;  // the window lets go: he died, or the menu opened
  CHECK(made().weapon_buttons == 0);
  cl::rtcw_own_hands() = {};
}

TEST(own_keys_reach_the_next_move_and_words_wait_for_the_game) {
  ge::console::Console con;
  cl::rtcw_own_hands() = {};
  cl::add_rtcw_hand_words(con);
  cl::add_rtcw_hand_cvars(con.cvars(), cl::rtcw_own_hands());
  CHECK(cl::rtcw_own_hands().reloads);
  con.execute("cg_autoReload 0");
  CHECK(!cl::rtcw_own_hands().reloads);

  // Down and up between two moves: the next one has it, the one after does not.
  con.execute("+reload");
  con.execute("-reload");
  CHECK(made().weapon_buttons == gc::kRtcwWeaponReload);
  CHECK(made().weapon_buttons == 0);

  con.execute("+dropweapon");
  CHECK(made().weapon_buttons == gc::kRtcwWeaponDrop);
  con.execute("-dropweapon");

  con.execute("+kick");
  CHECK(made().kick == 1);
  con.execute("-kick");
  CHECK(made().kick == 0);

  // A step to the side with the use key held is a lean, and no step.
  con.execute("+activate");
  const gc::RtcwCommand left = made(-127), right = made(127);
  CHECK(left.weapon_buttons == gc::kRtcwWeaponLeanLeft && left.right_move == 0);
  CHECK(right.weapon_buttons == gc::kRtcwWeaponLeanRight && right.right_move == 0);
  con.execute("-activate");
  CHECK(made(127).right_move == 127);

  con.execute("+binoculars");
  CHECK(made().weapon_buttons == gc::kRtcwWeaponZoom);
  con.execute("-binoculars");

  con.execute("weaponbank 4");
  con.execute("weapalt");
  const auto& words = cl::rtcw_own_hands().words;
  CHECK(words.size() == 2);
  CHECK(words[0].word == "weaponbank" && words[0].number == 4);
  CHECK(words[1].word == "weapalt");

  con.execute("cg_autoswitch 5");
  con.execute("cg_zoomStepSniper 4");
  CHECK(cl::rtcw_own_hands().keys.take_up == cl::RtcwTakeUp::kNewAndBetter);
  CHECK(cl::rtcw_own_hands().zoom.step[size_t(cl::RtcwLens::kSniper)] == 4);
  cl::rtcw_own_hands() = {};
}
