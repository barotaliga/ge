// engine/render/relight_holds: a figure that walks past more lamps than it casts from. No shadow of
// it changes by more than a frame's step, and two lamps that give it nearly the same do not take
// turns. A figure that came at once and a lamp just lit cast in full, a lamp gone casts nothing,
// and a full frame lets nothing go for a newcomer.
//
// ge:summary Tests for the lamps a figure casts from, held and faded from frame to frame
// ge:keywords test relight figure shadow pair hold fade flicker pick_relight_pairs
// ge:skill render testing
#include "render/relight_holds.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

#include "check.hpp"

namespace {

namespace r = ge::render;

constexpr float kStep = 0.1f;

r::RelightRound at(float x) { return {{x, 1, 0}, 0.9f}; }

std::map<uint32_t, float> shares(const std::vector<r::RelightPick>& picks, uint32_t figure) {
  std::map<uint32_t, float> out;
  for (const r::RelightPick& p : picks)
    if (p.figure == figure) out[p.lamp] = p.share;
  return out;
}

float of(const std::map<uint32_t, float>& s, uint32_t lamp) {
  const auto found = s.find(lamp);
  return found == s.end() ? 0 : found->second;
}

}  // namespace

TEST(a_walk_past_many_lamps_never_jumps) {
  // Twelve lamps along a corridor, 1.5 m apart, the figure at 5 m a second and 60 frames.
  std::vector<r::RelightHold> holds;
  const std::vector<uint8_t> here(12, 1);
  std::map<uint32_t, float> last;
  int changes = 0;
  for (int frame = 0; frame < 200; frame++) {
    const float x = static_cast<float>(frame) * 5 / 60;
    std::vector<r::RelightWish> wishes;
    for (uint32_t l = 0; l < 12; l++) {
      const double off = static_cast<double>(l) * 1.5 - static_cast<double>(x);
      wishes.push_back({0, l, 1 / (off * off + 4), false});
    }
    const std::vector<r::RelightRound> figures = {at(x)};
    const auto now = shares(r::pick_relight_pairs(holds, figures, wishes, here, 3, 64, kStep), 0);
    int full = 0;
    for (uint32_t l = 0; l < 12; l++) {
      if (frame > 0) CHECK(std::fabs(of(now, l) - of(last, l)) <= kStep * 1.001f);
      if (frame > 0 && (of(now, l) > 0) != (of(last, l) > 0)) changes++;
      full += of(now, l) > 0.99f ? 1 : 0;
    }
    if (frame == 0) CHECK(full == 3);
    CHECK(now.size() <= r::kRelightHeld);
    last = now;
  }
  CHECK(changes > 6 && changes <= 24);  // each lamp comes once and goes once
}

TEST(lamps_that_give_nearly_the_same_do_not_take_turns) {
  std::vector<r::RelightHold> holds;
  const std::vector<uint8_t> here(4, 1);
  const std::vector<r::RelightRound> figures = {at(0)};
  for (int frame = 0; frame < 40; frame++) {
    const double sway = frame % 2 == 0 ? 0.1 : -0.1;
    const std::vector<r::RelightWish> wishes = {{0, 0, 1 + sway, false}, {0, 1, 1 - sway, false}};
    const auto now = shares(r::pick_relight_pairs(holds, figures, wishes, here, 1, 64, kStep), 0);
    CHECK(now.size() == 1 && of(now, 0) == 1);
  }
}

TEST(what_is_sudden_stays_sudden) {
  std::vector<r::RelightHold> holds;
  std::vector<uint8_t> here(4, 1);
  std::vector<r::RelightRound> figures = {at(0)};
  auto pick = [&](std::vector<r::RelightWish> wishes) {
    return shares(r::pick_relight_pairs(holds, figures, std::move(wishes), here, 3, 64, kStep), 0);
  };
  CHECK(of(pick({{0, 0, 1, false}}), 0) == 1);  // a figure that just came
  CHECK(std::fabs(of(pick({{0, 0, 1, false}, {0, 1, 1, false}}), 1) - (kStep)) < 1e-6f);
  here[2] = 0;  // lit this frame
  CHECK(of(pick({{0, 0, 1, false}, {0, 1, 1, false}, {0, 2, 1, true}}), 2) == 1);
  // Its name another's the next time: that one is new again, and one gone is gone.
  CHECK(of(pick({{0, 0, 1, false}, {0, 2, 1, true}}), 2) == 1);
  CHECK(of(pick({{0, 0, 1, false}}), 2) == 0);
  // Left out of the wishes, lamp 0 fades, unless the figure is elsewhere at once.
  CHECK(std::fabs(of(pick({}), 0) - (1 - kStep / 2)) < 1e-6f);
  figures[0] = at(20);
  CHECK(pick({}).empty());
}

TEST(a_full_frame_lets_nothing_go_for_a_newcomer) {
  std::vector<r::RelightHold> holds;
  const std::vector<uint8_t> here(4, 1);
  std::vector<r::RelightRound> figures = {at(0), at(5)};
  auto pick = [&](std::vector<r::RelightWish> wishes) {
    return r::pick_relight_pairs(holds, figures, std::move(wishes), here, 2, 2, kStep);
  };
  CHECK(pick({{0, 0, 1, false}, {1, 0, 1, false}}).size() == 2);
  figures.push_back(at(10));
  float last = 1;
  bool came = false;
  for (int frame = 0; frame < 40; frame++) {
    const auto picks = pick({{0, 0, 1, false}, {1, 0, 1, false}, {2, 0, 5, false}});
    CHECK(picks.size() <= 2);
    const float left = of(shares(picks, 0), 0) + of(shares(picks, 1), 0) - 1;
    CHECK(left >= last - kStep);
    last = left;
    came = came || !shares(picks, 2).empty();
  }
  CHECK(came);  // once the weakest has faded
}

TEST(too_many_shadows_leave_the_far_ones_out) {
  const std::vector<uint8_t> here(1, 1);
  const float eye[3] = {0, 0, 0};
  // Ten figures in a row, each under a lamp a little stronger than the one before.
  std::vector<r::RelightRound> figures;
  std::vector<r::RelightWish> wishes;
  for (uint32_t f = 0; f < 10; f++) {
    figures.push_back(at(6 * static_cast<float>(f + 1)));
    wishes.push_back({f, 0, 1 + 0.01 * f, false});
  }
  auto pick = [&](uint32_t most, const float* from) {
    std::vector<r::RelightHold> holds;
    std::vector<uint32_t> who;
    for (const r::RelightPick& p :
         r::pick_relight_pairs(holds, figures, wishes, here, 3, most, 1, from))
      who.push_back(p.figure);
    return who;
  };
  CHECK((pick(3, eye) == std::vector<uint32_t>{0, 1, 2}));
  CHECK((pick(3, nullptr) == std::vector<uint32_t>{9, 8, 7}));
  CHECK(pick(10, eye) == pick(10, nullptr));  // room for all: nothing changes
}

// A rocket flies past somebody who stands among torches, at 25 m a second and 60 frames: for the
// fifth of a second it is near he throws its whole shadow, and the torches' shadows stay as they
// were.
TEST(a_lamp_that_moves_has_a_place_of_its_own) {
  std::vector<r::RelightHold> holds;
  const std::vector<uint8_t> here(6, 1);
  const std::vector<r::RelightRound> figures = {at(0)};
  float seen = 0;
  for (int frame = 0; frame < 60; frame++) {
    const double off = (frame - 30) * 25.0 / 60;
    std::vector<r::RelightWish> wishes;
    for (uint32_t l = 0; l < 5; l++) wishes.push_back({0, l, 2.0 - 0.1 * l, false});
    const double gives = 4 / (off * off + 1.5);
    if (gives > 0.3) wishes.push_back({0, 5, gives, false, true});
    const auto now =
        shares(r::pick_relight_pairs(holds, figures, wishes, here, 3, 64, kStep, nullptr, 2), 0);
    for (uint32_t l = 0; l < 3; l++) CHECK(of(now, l) == 1);
    CHECK(of(now, 3) == 0 && of(now, 4) == 0);
    if (std::fabs(off) < 2.5) CHECK(of(now, 5) == 1);
    seen += of(now, 5);
  }
  CHECK(seen > 10);
  // Gone with its rocket.
  CHECK(of(shares(r::pick_relight_pairs(holds, figures, {{0, 0, 2, false}},
                                        std::vector<uint8_t>{1, 1, 1, 1, 1, 0}, 3, 64, kStep,
                                        nullptr, 2),
                  0),
           5) == 0);
}
