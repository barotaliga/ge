// Return to Castle Wolfenstein's character at rest: the random heading (first clear, farthest,
// none), the look round over frames (a pick, the turn, the wait), facing with half the pitch, the
// head look, and going to see a friend (the start's marks and refusal, the way there).
//
// ge:summary Tests of Return to Castle Wolfenstein's character at rest and going to see a friend
// ge:keywords rtcw cast idle headlook inspect-friendly test
// ge:skill shooter
#include <array>
#include <cstdint>
#include <string>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_idle.hpp"

namespace {

namespace sv = shooters_edge::server;
using ge::shooter::Vec3f;

// Lines that get as far as the next of `got`, in turn; the yaws asked are kept.
struct Lines {
  std::array<float, 4> got{};
  std::array<float, 4> asked{};
  int n = 0;

  static float clear(void* ctx, float yaw) {
    auto& l = *static_cast<Lines*>(ctx);
    l.asked[static_cast<size_t>(l.n)] = yaw;
    return l.got[static_cast<size_t>(l.n++)];
  }
};

}  // namespace

TEST(rtcw_cast_idle_random_yaw_first_clear_farthest_or_none) {
  struct Step {
    std::array<float, 4> got;
    int tries;   // lines tried
    int chosen;  // the line whose yaw wins, -1: the yaw it wants
  };
  const std::array<Step, 4> steps{{
      {{0.5f, 1, 0.2f, 0.9f}, 2, 1},
      {{0.3f, 0.8f, 0.6f, 0.1f}, 4, 1},
      {{0, 0, 0, 0}, 4, -1},
      {{0, 0, 0.4f, 0}, 4, 2},
  }};
  for (const Step& st : steps) {
    Lines l;
    l.got = st.got;
    ge::core::Rng rng = ge::core::make_rng(7);
    const float yaw = sv::rtcw_cast_random_yaw(rng, 123, {&l, Lines::clear});
    CHECK_MSG(l.n == st.tries, std::to_string(l.n));
    const float want = st.chosen < 0 ? 123.0f : l.asked[static_cast<size_t>(st.chosen)];
    CHECK_MSG(yaw == want, std::to_string(yaw));
    for (int i = 0; i < l.n; ++i) CHECK(l.asked[static_cast<size_t>(i)] < 360.0f);
  }
}

TEST(rtcw_cast_idle_look_round_over_frames) {
  // Each frame's time counts from the next look as the last frame left it.
  struct Step {
    float think_s;
    int32_t after_next;  // ms past the next look (negative: before it)
    bool may_pick;
    bool picks;  // a new heading is picked this frame
    bool turns;  // the yaw it wants moves
  };
  // A pick once the next look is 3 s stale; the turn between picks; nothing while the next look
  // is past but not yet stale; no pick without leave, but the turn goes on.
  const std::array<Step, 5> steps{{
      {0.05f, 5000, true, true, false},
      {0.05f, -100, true, false, true},
      {0.05f, 100, true, false, false},
      {0.05f, 150, false, false, true},
      {0.05f, 3001, true, true, false},
  }};
  Lines l;
  l.got = {1, 1, 1, 1};
  ge::core::Rng rng = ge::core::make_rng(3);
  sv::RtcwIdle idle;
  Vec3f ideal{10, 90, 0};
  for (const Step& st : steps) {
    l.n = 0;
    const Vec3f before = ideal;
    const int32_t next_before = idle.next_look_at;
    const int32_t now = next_before + st.after_next;
    sv::rtcw_cast_idle_look(idle, ideal, {now, st.think_s, st.may_pick}, rng, {&l, Lines::clear});
    CHECK_MSG((l.n == 1) == st.picks, std::to_string(st.after_next));
    CHECK_MSG((ideal.y != before.y) == st.turns, std::to_string(st.after_next));
    if (st.picks) {
      CHECK(ideal.x == 0.0f);
      const int32_t hold = idle.next_look_at - now;
      CHECK_MSG(hold == 500 || (hold >= 1000 && hold < 3500), std::to_string(hold));
    } else {
      CHECK(idle.next_look_at == next_before);
    }
  }
}

TEST(rtcw_cast_idle_faces_with_half_pitch_and_head_looks) {
  Vec3f ideal{30, 40, 0};
  sv::rtcw_cast_face_halved(ideal, {0, 0, 0}, {100, 0, -100});
  CHECK_MSG(ideal.x > 22.4f && ideal.x < 22.6f, std::to_string(ideal.x));
  CHECK(ideal.y == 0.0f);
  ideal = {30, 40, 0};
  sv::rtcw_cast_face_halved(ideal, {0, 0, 0}, {0.5f, 0, 0});
  CHECK(ideal.x == 0.0f && ideal.y == 40.0f);

  struct Step {
    float tactical;
    bool has_enemy, off, looks;
  };
  const std::array<Step, 4> steps{{
      {0.5f, false, false, true},
      {0.4f, false, false, false},
      {0.9f, true, false, false},
      {0.9f, false, true, false},
  }};
  for (const Step& st : steps)
    CHECK(sv::rtcw_cast_head_looks(st.has_enemy, st.tactical, st.off) == st.looks);
}

TEST(rtcw_cast_idle_inspect_start_marks_and_refusal) {
  struct Step {
    bool dead, fighting, denied;
    bool goes;
    uint8_t marks;  // the friend's record after
  };
  const std::array<Step, 4> steps{{
      {true, false, true, true, sv::kRtcwSeenInspected},
      {false, true, false, true, sv::kRtcwSeenInspected},
      {false, false, false, true, 0},
      {false, false, true, false, sv::kRtcwSeenInspected},
  }};
  for (const Step& st : steps) {
    sv::RtcwIdle idle;
    sv::RtcwSeen seen;
    seen.marks = sv::kRtcwSeenInspect;
    const bool goes = sv::rtcw_cast_inspect_start(idle, 4, seen, {st.dead, st.fighting, st.denied});
    CHECK(goes == st.goes);
    CHECK_MSG(seen.marks == st.marks, std::to_string(seen.marks));
    CHECK(idle.inspect == (st.goes ? 4 : -1));
  }
}

TEST(rtcw_cast_idle_inspect_way_to_a_friend) {
  using S = sv::RtcwInspectStep;
  struct Step {
    float distance;
    bool settled, ready, may_wait, dead, has_enemy;
    S step;
  };
  // Waiting, on the way, the arrival once (dead or alive), staying, an enemy, giving up.
  const std::array<Step, 9> steps{{
      {200, true, false, true, false, false, S::kWait},
      {200, true, true, false, false, false, S::kMove},
      {40, false, true, false, false, false, S::kMove},
      {40, true, true, false, true, false, S::kBody},
      {40, true, true, false, true, false, S::kStay},
      {100, true, true, false, false, false, S::kMove},
      {30, true, true, false, false, false, S::kFriend},
      {30, true, true, false, false, true, S::kFight},
      {30, true, false, false, false, false, S::kIdle},
  }};
  sv::RtcwIdle idle;
  for (const Step& st : steps) {
    const S got = sv::rtcw_cast_inspect_step(
        idle, {st.distance, st.settled, st.ready, st.may_wait, st.dead, st.has_enemy});
    CHECK_MSG(got == st.step, std::to_string(static_cast<int>(got)));
  }
}
