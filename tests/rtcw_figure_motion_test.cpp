// A character's parts from frame to frame: the feet that shuffle as the legs turn under it, the
// slack a body standing idle has, the flinch of a player who is hurt, and the dead who lie.
//
// ge:summary Tests: a character's feet as it turns on the spot, and a hurt player's flinch
// ge:keywords rtcw rtcw_figure_motion step_rtcw_motion turn shuffle flinch pain idle slack
// ge:skill assets testing
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"

#include <cmath>
#include <cstdint>
#include <string>

#include "check.hpp"

namespace gc = ge::classic;

namespace {

constexpr int32_t kStand = 0, kLeft = 1, kFrameMs = 10;

// Three clips of ten frames, one after another: standing, and a turn to each side.
gc::RtcwFigure guard() {
  gc::RtcwFigure f;
  f.has_table = true;
  for (int32_t n = 0; n < 3; ++n) {
    gc::RtcwClip c;
    c.first = n * 10, c.frames = 10, c.loop_frames = 10;
    c.frame_ms = 50;
    f.table.clips.push_back(c);
  }
  f.table.clips[size_t(kStand)].movetypes = 1U << gc::kRtcwMoveIdle;
  gc::RtcwAnimCondition idle;
  idle.cond = gc::kRtcwCondMovetype;
  idle.value = {1U << gc::kRtcwMoveIdle, 0};
  for (int16_t n = 0; n < 2; ++n) {
    gc::RtcwAnimItem item;
    item.conditions.push_back(idle);
    gc::RtcwAnimCommand way;
    way.part[0] = gc::kRtcwPartLegs, way.clip[0] = int16_t(kLeft + n);
    item.commands.push_back(way);
    f.script.items.push_back(item);
    f.script
        .moves[gc::kRtcwRelaxed][size_t(n == 0 ? gc::kRtcwMoveTurnLeft : gc::kRtcwMoveTurnRight)]
        .push_back(n);
  }
  return f;
}

struct Stage {
  gc::RtcwFigure look = guard();
  gc::RtcwFigureMotion motion;
  gc::RtcwFigureTold told;
  gc::RtcwFigurePose pose;
  int32_t now = 1000;

  Stage() {
    told.moves = gc::kRtcwMoveIdle;
    step(1);
  }
  void step(int32_t frames) {
    for (int32_t n = 0; n < frames; ++n)
      gc::step_rtcw_motion(motion, told, look, now += kFrameMs, [] { return 0; }, &pose);
  }
  int32_t clip() const { return pose.legs_frames.to / 10; }
};

TEST(a_body_that_looks_a_little_aside_keeps_its_feet) {
  Stage s;
  s.told.angles[1] = 40;
  s.step(30);
  CHECK(s.motion.legs_way == 0);
  CHECK(s.clip() == kStand);
  CHECK(std::fabs(s.motion.legs_yaw.angle) < 0.01f);
}

TEST(feet_shuffle_to_the_side_the_legs_turn_and_then_stand) {
  Stage s;
  s.told.angles[1] = 80;
  s.step(12);
  CHECK(s.motion.legs_way == 1);
  CHECK(s.clip() == kLeft);
  s.step(300);
  CHECK(s.motion.legs_way == 0);
  CHECK(s.clip() == kStand);
  s.told.angles[1] = 0;
  s.step(12);
  CHECK(s.motion.legs_way == -1);
  CHECK(s.clip() == kLeft + 1);
}

TEST(feet_do_what_the_game_says_when_no_turn_fits) {
  Stage s;
  s.told.angles[1] = 80;
  s.told.moves = gc::kRtcwMoveRun;
  s.step(12);
  CHECK(s.motion.legs_way == 1);
  CHECK(s.clip() == kStand);
  Stage kept;
  constexpr int32_t kNoShuffle = 0x100000;
  kept.told.angles[1] = 80;
  kept.told.flags = kNoShuffle;
  kept.step(12);
  CHECK(kept.clip() == kStand);
}

TEST(a_player_hurt_flinches_to_each_side_in_turn_and_a_character_does_not) {
  const auto rolled = [](const Stage& s) { return s.pose.torso_axes[1][2]; };
  const auto hurt = [](Stage& s) {
    s.told.pains = uint8_t(1U << uint32_t(s.told.events & 3));
    ++s.told.events;
    s.step(1);
  };
  Stage s;
  hurt(s);
  const float first = rolled(s);
  CHECK(std::fabs(first) > 0.3f);
  s.step(25);
  CHECK(std::fabs(rolled(s)) < 0.001f);
  hurt(s);  // too soon after
  CHECK(std::fabs(rolled(s)) < 0.001f);
  s.step(50);
  hurt(s);
  CHECK(rolled(s) * first < 0);
  Stage cast;
  cast.told.character = 1;
  hurt(cast);
  CHECK(std::fabs(rolled(cast)) < 0.001f);
}

TEST(a_dead_body_met_anew_lies_and_one_seen_to_die_falls) {
  constexpr int32_t kDeath = kLeft, kLast = kDeath * 10 + 9;
  gc::RtcwLaid laid;
  Stage s;
  // As the picture draws it each frame, told anew by the game.
  const auto draw = [&](bool dead, int32_t frames) {
    for (int32_t n = 0; n < frames; ++n) {
      s.told.flags = 0;
      s.told.dead = dead;
      s.told.legs_anim = s.told.torso_anim = dead ? kDeath : kStand;
      gc::lay_rtcw_met_dead(laid, s.now + kFrameMs, s.told);
      s.step(1);
    }
    return s.pose.legs_frames.to;
  };
  draw(false, 5);
  CHECK(draw(true, 2) < kLast);
  // The clock jumps: all it knew is let go, and it is dead already.
  laid = {}, s.motion = {};
  CHECK(draw(true, 1) == kLast);
  CHECK(s.pose.legs_frames.from == kLast && s.pose.torso_frames.to == kLast);
  CHECK(draw(true, 20) == kLast);
  // Helped up it stands, and its next death is seen from the start.
  draw(false, 5);
  CHECK(s.clip() == kStand);
  CHECK(draw(true, 2) < kLast);
}

TEST(flames_rise_and_trail_a_body_that_runs) {
  Stage s;
  s.told.alight = 1;
  s.step(50);
  CHECK(s.motion.rise[2] > 0.999f);
  for (int32_t n = 0; n < 100; ++n) {
    s.told.origin[0] += 2;  // 200 units a second
    s.step(1);
  }
  CHECK(s.motion.rise[0] < -0.9f && s.motion.rise[2] > 0.1f);
  s.told.alight = 0;
  s.step(1);
  CHECK(s.motion.rise[0] == 0 && s.motion.rise[2] == 1);
}

}  // namespace
