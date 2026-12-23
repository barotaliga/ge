// Tests: the signs over players' heads (genres/shooter/signs.hpp): which sign wins, who sees which
// and never his own, how long a call-out and a silence last, a table of a game's own bits, and how
// high a sign hangs over a standing and a crouched player and over what he carries.
//
// ge:summary Tests: who sees which sign over a player's head, for how long and how high
// ge:keywords test signs sign_over sign_marks sign_lift call-out typing quiet own side
// ge:skill shooter testing
// ge:test tests/shooter_signs_test.cpp
#include "check.hpp"
#include "shooter/signs.hpp"

namespace {

namespace sh = ge::shooter;

int over(uint32_t marks, bool ally = false, bool dead = false, bool own = false) {
  return sh::sign_over(sh::kSigns, {.marks = marks, .ally = ally, .dead = dead, .own = own});
}

TEST(each_sign_is_seen_by_those_its_row_names) {
  CHECK(over(0) == sh::kNoSign && over(0, true) == sh::kNoSign);
  CHECK(over(sh::kSignCall) == int(sh::SignPicture::call));
  CHECK(over(sh::kSignTyping) == int(sh::SignPicture::typing));
  CHECK(over(sh::kSignQuiet) == int(sh::SignPicture::quiet));
  CHECK(over(sh::kSignGuarded) == int(sh::SignPicture::guarded));
  // Who waits for help is his own side's to know.
  CHECK(over(sh::kSignWaiting) == sh::kNoSign);
  CHECK(over(sh::kSignWaiting, true) == int(sh::SignPicture::waiting));
  // An enemy sees the next row that is his to see.
  CHECK(over(sh::kSignWaiting | sh::kSignTyping) == int(sh::SignPicture::typing));
}

TEST(nobody_sees_his_own_and_the_dead_wear_no_shield) {
  CHECK(over(sh::kSignCall | sh::kSignQuiet, true, false, true) == sh::kNoSign);
  CHECK(over(sh::kSignGuarded, false, true) == sh::kNoSign);
  CHECK(over(sh::kSignTyping, false, true) == int(sh::SignPicture::typing));
}

TEST(silence_comes_before_everything_else) {
  CHECK(over(0x1f, true) == int(sh::SignPicture::quiet));
  CHECK(over(0x1f & ~sh::kSignQuiet, true) == int(sh::SignPicture::waiting));
  CHECK(over(sh::kSignCall | sh::kSignTyping) == int(sh::SignPicture::call));
}

TEST(a_call_stands_two_seconds_and_silence_counts_after_one) {
  sh::SignFacts f;
  CHECK(sh::sign_marks(f, 100) == 0);  // nothing known: no sign, never thought silent
  f.called_s = 100;
  CHECK(sh::sign_marks(f, 100) == sh::kSignCall && sh::sign_marks(f, 101.9) == sh::kSignCall);
  CHECK(sh::sign_marks(f, 102) == 0);
  CHECK(sh::sign_marks(f, 99) == 0);  // a recording wound back before it
  f = {};
  f.heard_s = 50;
  CHECK(sh::sign_marks(f, 51) == 0 && sh::sign_marks(f, 51.25) == sh::kSignQuiet);
  CHECK(sh::sign_marks(f, 51.25, {.quiet_s = 3}) == 0);
  f = {.typing = true, .guarded = true, .waiting = true};
  CHECK(sh::sign_marks(f, 0) == (sh::kSignTyping | sh::kSignGuarded | sh::kSignWaiting));
}

TEST(a_game_fills_the_table_with_bits_and_pictures_of_its_own) {
  constexpr sh::SignRule mine[] = {{0x2000, 7}, {0, 8, sh::SignSeen::side, true}};
  CHECK(sh::sign_over(mine, {.marks = 0x2000}) == 7);
  CHECK(sh::sign_over(mine, {.marks = 0x1000}) == sh::kNoSign);
  CHECK(sh::sign_over(mine, {.marks = 0, .ally = true}) == 8);  // the row that always holds
  CHECK(sh::sign_over(mine, {.marks = 0, .ally = true, .dead = true}) == sh::kNoSign);
}

TEST(a_sign_hangs_clear_of_the_head_and_comes_down_with_a_crouch) {
  const sh::SignShape s{.radius = 8, .gap = 4};
  CHECK(sh::sign_lift(32, s) == 44);  // its lower edge 4 over a standing box
  CHECK(sh::sign_lift(4, s) == 16);   // Quake II's crouched box
  CHECK(sh::sign_lift(32, s, sh::sign_height({.radius = 10, .gap = 2})) == 66);
}

}  // namespace
