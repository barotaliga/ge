// Presses held up on their way to the game (engine/input/held_presses.hpp): said once after
// several, and never for the game's own long pictures.
//
// ge:summary Tests: presses another program holds are told from late reads and said once
// ge:keywords test late-press held-click event-tap
// ge:skill input testing
#include "check.hpp"
#include "input/held_presses.hpp"

namespace gi = ge::input;

namespace {
constexpr uint64_t kMs = 1'000'000;

// Twelve presses, each read `age` after it was made by a game with pictures of `picture`.
int said(uint64_t age, uint64_t picture, bool down = true) {
  gi::HeldPresses held;
  int n = 0;
  uint64_t now = 1000 * kMs;
  for (int i = 0; i < 60; i++) {
    now += picture;
    gi::Queue q;
    q.read_ns = now;
    if (i % 5 == 4) q.push(gi::button_event(now - age, 1, gi::EventType::mouse_button, 0, down));
    n += held.see(q) ? 1 : 0;
  }
  return n;
}
}  // namespace

TEST(presses_held_up_are_said_once) {
  CHECK(said(38 * kMs, 8 * kMs) == 1);
  CHECK(said(6 * kMs, 8 * kMs) == 0);
  CHECK(said(38 * kMs, 8 * kMs, false) == 0);
}

TEST(a_slow_games_own_pictures_are_not_blamed_on_others) {
  CHECK(said(45 * kMs, 50 * kMs) == 0);
  CHECK(said(30 * kMs, 33 * kMs) == 0);
}
