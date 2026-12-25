// Tests: the way out of a teleporter held open (genres/shooter/teleport_hold.hpp): a wish back
// the way the player was thrown from is taken out whatever keys and view make it, the rest of the
// command left alone; a held command is not changed again; the hold lasts its own ms of commands.
//
// ge:summary Tests: a teleport's hold takes the wish back out of a command, once, for its time
// ge:keywords test teleport-hold hold_start hold_command hold_spend pm_teleporthold
// ge:skill shooter testing
#include <cstdlib>

#include "check.hpp"
#include "shooter/teleport_hold.hpp"

namespace sh = ge::shooter;

namespace {

sh::MoveCmd wish(float yaw, int forward, int side) {
  sh::MoveCmd c;
  c.msec = 13;
  c.angles = {0, yaw, 0};
  c.forward = static_cast<int16_t>(forward);
  c.side = static_cast<int16_t>(side);
  c.buttons = sh::kButtonJump;
  return c;
}

}  // namespace

TEST(only_the_wish_back_into_the_teleporter_is_taken_out) {
  const sh::TeleportHold h = sh::hold_start(90, 0.7f);
  CHECK(h.left_ms == 700);
  // Backward facing out, and forward turned round: both held.
  CHECK(sh::hold_command(h, wish(90, -400, 0)).forward == 0);
  CHECK(sh::hold_command(h, wish(270, 400, 0)).forward == 0);
  // Out, sideways and the buttons: his own.
  CHECK(sh::hold_command(h, wish(90, 400, 0)).forward == 400);
  const sh::MoveCmd slant = sh::hold_command(h, wish(90, -400, 400));
  CHECK(slant.forward == 0 && slant.side == 400 && slant.buttons == sh::kButtonJump);
  CHECK(sh::hold_command({}, wish(90, -400, 0)).forward == -400);
}

TEST(a_held_command_is_left_as_it_is_by_the_other_end) {
  const sh::TeleportHold h = sh::hold_start(33, 0.7f);
  for (int yaw = 0; yaw < 360; yaw += 7)
    for (const int side : {-400, 0, 400}) {
      const sh::MoveCmd once = sh::hold_command(h, wish(static_cast<float>(yaw), -400, side));
      const sh::MoveCmd twice = sh::hold_command(h, once);
      CHECK(once.forward == twice.forward && once.side == twice.side);
    }
}

TEST(the_hold_lasts_its_time_of_commands) {
  sh::TeleportHold h = sh::hold_start(0, 0.1f);
  int held = 0;
  for (int i = 0; i < 20; i++) {
    held += sh::hold_command(h, wish(0, -400, 0)).forward == 0 ? 1 : 0;
    sh::hold_spend(h, 13);
  }
  CHECK(held == 8);  // 100 ms of 13 ms commands
}
