// A BOT UNDER WAY, WATCHED (kits/shooterbots/held_up.hpp): one that gets on is left alone; one
// that stands against a wall tries its feet, then another way, then another goal; one that walks
// in rounds is told to take another way though its feet do well; a goal gone for too long is left;
// standing for a lift is no hold-up.
//
// ge:summary Tests: a held-up bot tries feet, another way, another goal; rounds, too long, waiting
// ge:keywords test held-up bot-stuck unstick going-in-rounds another-way another-goal goal-timeout
// ge:skill shooterbots testing
#include <vector>

#include "check.hpp"
#include "shooterbots/held_up.hpp"

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;
using Do = sb::HeldDo;

namespace {

constexpr float kTurn = 0.1f;

// The things it is told from `from` on for `seconds`, each once as it changes, walking `at`.
template <class At, class Left>
std::vector<Do> walk(sb::HeldUp& h, float from, float seconds, const At& at, const Left& left,
                     bool waits = false) {
  std::vector<Do> said;
  for (int n = 0; static_cast<float>(n) * kTurn < seconds; ++n) {
    const float t = from + static_cast<float>(n) * kTurn;
    const Do d = h.see(t, 1, at(t), left(t), waits).what;
    if (said.empty() || said.back() != d) said.push_back(d);
    if (d == Do::another_goal) break;
  }
  return said;
}

Vec3f still(float) { return {}; }

}  // namespace

TEST(a_bot_that_gets_on_is_left_alone) {
  sb::HeldUp h;
  const auto said =
      walk(h, 0, 20, [](float t) { return Vec3f{t * 300, 0, 0}; }, [](float t) { return 25 - t; });
  CHECK(said == std::vector<Do>{Do::go});
}

TEST(held_up_it_tries_its_feet_then_another_way_then_another_goal) {
  sb::HeldUp h;
  const auto said = walk(h, 0, 60, still, [](float) { return 10.0f; });
  const std::vector<Do> want{Do::go,          Do::feet, Do::another_way, Do::go,          Do::feet,
                             Do::another_way, Do::go,   Do::feet,        Do::another_goal};
  CHECK(said == want);
}

TEST(its_feet_try_the_other_side_and_then_a_hop) {
  sb::HeldUp h;
  std::vector<int32_t> sides;
  bool hopped = false;
  for (int n = 0; n < 30; ++n) {
    const float t = static_cast<float>(n) * kTurn;
    const sb::HeldStep s = h.see(t, 1, {}, 10);
    if (s.what != Do::feet) continue;
    if (sides.empty() || sides.back() != s.side) sides.push_back(s.side);
    hopped |= s.hop;
  }
  CHECK(sides.size() >= 2);
  CHECK(hopped);
}

TEST(freed_by_its_feet_it_goes_on_and_has_all_its_tries_again) {
  sb::HeldUp h;
  walk(h, 0, 1.5f, still, [](float) { return 10.0f; });
  const auto said = walk(
      h, 1.5f, 5, [](float t) { return Vec3f{(t - 1.5f) * 300 + 60, 0, 0}; },
      [](float t) { return 10 - (t - 1.5f); });
  CHECK(said == std::vector<Do>{Do::go});
}

TEST(going_in_rounds_is_told_though_its_feet_do_well) {
  sb::HeldUp h;
  // Forth and back over 600 units: ground covered all the time, never nearer.
  const auto to_and_fro = [](float t) {
    const float part = t / 4 - static_cast<float>(static_cast<int>(t / 4));
    return Vec3f{(part < 0.5f ? part : 1 - part) * 1200, 0, 0};
  };
  const auto left = [&](float t) { return 10 + to_and_fro(t).x / 300; };
  bool rounds = false;
  float when = 0;
  for (float t = 0; t < 30 && !rounds; t += kTurn) {
    const sb::HeldStep s = h.see(t, 1, to_and_fro(t), left(t));
    CHECK(s.what != Do::feet);
    rounds = s.what == Do::another_way && s.rounds;
    when = t;
  }
  CHECK(rounds);
  CHECK(when < 14);
}

TEST(a_goal_gone_for_too_long_is_left_but_a_long_way_has_its_time) {
  const auto on = [](float t) { return Vec3f{t * 100, 0, 0}; };
  sb::HeldUp h({.rounds = 1000});
  float when = 0;
  for (float t = 0; t < 200 && when == 0; t += kTurn) {
    const sb::HeldStep s = h.see(t, 1, on(t), 10);
    if (s.too_long) when = t;
  }
  CHECK(when > 60);
  CHECK(when < 61);
  sb::HeldUp far({.rounds = 1000});
  CHECK(walk(far, 0, 100, on, [](float) { return 80.0f; }) == std::vector<Do>{Do::go});
}

TEST(waiting_for_a_lift_is_no_hold_up) {
  sb::HeldUp h;
  CHECK(walk(h, 0, 20, still, [](float) { return 10.0f; }, true) == std::vector<Do>{Do::go});
  // And a new goal starts afresh.
  CHECK(h.see(20, 2, {}, 10).what == Do::go);
  CHECK(h.since() == 20);
}

TEST(a_game_may_give_up_way_and_goal_at_once_and_do_its_own_deeds_before) {
  sb::HeldUp h(
      {.held = 0.4f, .each = 1000, .rounds = 0, .longest = 75, .stretch = 0, .give_up = 6});
  float stood = 0, when = 0;
  bool barred = false;
  for (float t = 0; t < 20 && when == 0; t += kTurn) {
    const sb::HeldStep s = h.see(t, 1, {}, 60);
    CHECK(s.what != Do::another_way);
    if (s.what == Do::another_goal) {
      when = t;
      barred = s.bar_way;
    } else {
      CHECK(s.stood >= stood);
      stood = s.stood;
    }
  }
  CHECK(when > 5.9f);
  CHECK(when < 6.2f);
  CHECK(stood > 5.7f);
  CHECK(barred);
  // Moving all the time without getting nearer is only timed by the goal's own clock.
  sb::HeldUp far({.rounds = 0, .longest = 75, .stretch = 0});
  float left_at = 0;
  for (float t = 0; t < 100 && left_at == 0; t += kTurn)
    if (far.see(t, 1, {t * 100, 0, 0}, 60).too_long) left_at = t;
  CHECK(left_at > 75);
  CHECK(left_at < 76);
}
