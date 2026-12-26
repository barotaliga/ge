// The keys into a touch button (bot/brain/buttons.hpp `into_face`): from beside it first to the
// place before its face, then in, and on in once nearer than that place.
//
// ge:summary Tests the keys that press a touch button: round to its face, then in, never back out
// ge:keywords test buttons into_face pressface touch-button hatch
// ge:skill shooterbots bots testing
#include "bot/brain/buttons.hpp"

#include "bot/brain/fighter.hpp"
#include "check.hpp"
#include "shooter/usercmd.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// A button in a wall to the east of him, pressed east; the view east too, so forward is in and side
// is south.
sh::MoveCmd keys_from(sh::Vec3f self) {
  sb::ButtonSpot b;
  b.at = {100, 0, 24};
  b.push = {1, 0, 0};
  sh::MoveCmd cmd;
  sb::into_face(cmd, self, b);
  return cmd;
}

}  // namespace

TEST(from_beside_he_goes_round_to_the_place_before_its_face) {
  const sh::MoveCmd cmd = keys_from({60, 100, 24});
  CHECK(cmd.side > 300 && cmd.forward > -20 && cmd.forward < 20);
}

TEST(before_its_face_he_goes_in) {
  const sh::MoveCmd cmd = keys_from({55, 3, 24});
  CHECK(cmd.forward == 320 && cmd.side == 0);
}

// Bunk 1's button by the hatch it opens: at the wall, 24 from its middle.
TEST(nearer_the_face_than_that_place_he_goes_on_in) {
  const sh::MoveCmd cmd = keys_from({80, 4, 24});
  CHECK(cmd.forward == 320 && cmd.side == 0);
  CHECK(keys_from({80, 40, 24}).side > 200);  // not square before it: round first
}
