// Return to Castle Wolfenstein's character moves: the chase going idle or standing by, standing
// by, the pace slowing near a reach, the script's goto from its start to its end, a goto to a
// character, a stride's goto, and a move that finds no bot map, or walks straight at a marker by
// hand.
//
// ge:summary Tests of Return to Castle Wolfenstein's character moves
// ge:keywords rtcw cast move chase gotomarker gotocast chase-idle test
// ge:skill shooter
#include <cstdint>

#include "check.hpp"
#include "gen3/bot_settings.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_move.hpp"

namespace {

namespace sv = shooters_edge::server;
using ge::shooter::Vec3f;

bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

}  // namespace

TEST(rtcw_cast_move_the_chase_goes_idle_or_stands_by) {
  using C = sv::RtcwChaseStep;
  struct Step {
    int32_t follow, now, asked_until;
    float distance;
    bool slow, is_goto, grounded, scripted, ready, waits;
    C step;
  };
  // Reach 8.
  const Step steps[] = {
      {-1, 100, 0, 100, true, false, true, false, true, false, C::kIdle},  // nothing chased
      {70, 100, 200, 100, true, true, true, true, true, false, C::kMove},  // asked, far
      {70, 300, 200, 100, true, true, true, true, true, false, C::kIdle},  // no longer asked
      {70, 300, 0, 100, true, false, true, false, true, false, C::kMove},  // no goto: no ask
      {70, 100, 200, 5, true, true, true, true, true, false, C::kIdle},    // the script's: there
      {70, 100, 0, 5, true, false, true, false, true, false, C::kHold},    // else: stands by
      {70, 100, 200, 5, true, true, false, true, true, false, C::kMove},   // in the air
      {70, 100, 200, 5, false, true, true, true, true, false, C::kMove},   // not stopping
      {3, 2000, 0, 100, true, false, true, false, false, true, C::kHold},  // not joined yet
      {3, 3000, 0, 100, true, false, true, false, false, true, C::kIdle},  // too late
      {3, 100, 0, 100, true, false, true, false, false, false, C::kIdle},  // not a character
  };
  for (const Step& st : steps) {
    sv::RtcwCastThink t;
    t.follow = st.follow;
    t.reach = 8;
    t.slow = st.slow;
    t.is_goto = st.is_goto;
    t.asked_until = st.asked_until;
    const sv::RtcwChaseNow now{st.now, st.distance, st.grounded, st.scripted, st.ready, st.waits};
    CHECK(sv::rtcw_cast_chase_step(t, now) == st.step);
  }
}

TEST(rtcw_cast_move_standing_by_waits_chases_again_or_stays) {
  using C = sv::RtcwChaseIdleStep;
  struct Step {
    int32_t follow, now, asked_until;
    float distance;
    bool is_goto, ready;
    C step;
  };
  // Reach 64.
  const Step steps[] = {
      {-1, 100, 0, 10, false, true, C::kIdle},   // nothing to stand by
      {2, 100, 0, 10, false, false, C::kWait},   // not in the level
      {2, 300, 200, 10, true, true, C::kWait},   // a goto no longer asked
      {2, 100, 0, 100, false, true, C::kChase},  // gone past the reach
      {2, 100, 0, 30, false, true, C::kStay},
  };
  for (const Step& st : steps) {
    sv::RtcwCastThink t;
    sv::RtcwCastMove m;
    sv::rtcw_cast_chase_idle_start(t, m, st.follow, sv::kRtcwReachCast);
    CHECK(t.func == sv::RtcwCastFunc::kChaseIdle);
    t.is_goto = st.is_goto;
    t.asked_until = st.asked_until;
    sv::RtcwChaseNow now;
    now.now = st.now;
    now.distance = st.distance;
    now.ready = st.ready;
    CHECK(sv::rtcw_cast_chase_idle_step(t, now) == st.step);
  }
}

TEST(rtcw_cast_move_a_goto_to_a_character_chases_within_64) {
  sv::RtcwCastThink t;
  sv::RtcwCastMove m;
  sv::RtcwScriptStatus status;
  t.changed_at = 50;
  sv::RtcwGotoNow now;
  now.cast = true;
  // Already within 64: done at once.
  now.now = 1000;
  now.marker = 5;
  now.to_marker = 60;
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kDone);
  // Far: a slowing chase to 64 that is not a goto (it goes on when the script stops asking).
  now.to_marker = 300;
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kStarted);
  CHECK(t.func == sv::RtcwCastFunc::kChase && t.follow == 5 && t.slow && t.reach == 64);
  CHECK(!t.is_goto && status.goto_entity == 5 && status.goto_id == 50);
  // Chasing the one named: going until within the reach.
  now.chasing_named = true;
  now.to_chased = 100;
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kGoing);
  now.to_chased = 50;
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kDone);
  CHECK(t.func == sv::RtcwCastFunc::kIdle);
  // Nobody of that name.
  sv::RtcwScriptStatus fresh;
  now.chasing_named = false;
  now.marker = -1;
  CHECK(sv::rtcw_cast_goto(t, m, fresh, now) == sv::RtcwGotoOut::kNoMarker);
}

TEST(rtcw_cast_move_the_pace_slows_near_the_reach) {
  struct Step {
    float distance, reach, pace;
    sv::RtcwStride stride;
    bool crouching;
  };
  // Running 200 (60 a 0.3 s look-ahead), walking 100 (20), crouching 50 (10).
  const sv::RtcwSpeeds speeds{200, 100, 50};
  const Step steps[] = {
      {100, 8, 1, sv::RtcwStride::kOwn, false},      // far: full
      {38, 8, 0.6f, sv::RtcwStride::kOwn, false},    // 30 of 60
      {8, 8, 0.2133f, sv::RtcwStride::kOwn, false},  // past the reach: 1 left
      {18, 8, 0.6f, sv::RtcwStride::kWalk, false},   // 10 of 20
      {13, 8, 0.65f, sv::RtcwStride::kOwn, true},    // crouching: 5 of 10
      {13, 8, 0.65f, sv::RtcwStride::kCrouch, false},
  };
  for (const Step& st : steps) {
    const float pace =
        sv::rtcw_cast_pace_for_distance(st.stride, st.crouching, st.distance, st.reach, speeds);
    CHECK_MSG(near(pace, st.pace), std::to_string(pace));
  }
  sv::RtcwCastThink t;
  t.slow = true;
  t.reach = 64;  // past 48: no slowing
  sv::rtcw_cast_chase_slows(t, 38, false, speeds);
  CHECK(t.pace == 1);
  t.reach = 8;
  sv::rtcw_cast_chase_slows(t, 38, false, speeds);
  CHECK(near(t.pace, 0.6f));
}

TEST(rtcw_cast_move_a_script_goto_runs_from_start_to_end) {
  sv::RtcwCastThink t;
  sv::RtcwCastMove m;
  sv::RtcwScriptStatus status;
  t.changed_at = 50;
  // Not chasing yet: the marker is far, so the chase starts and the goto waits.
  sv::RtcwGotoNow now{1000, false, 0, 80, 300, false};
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kStarted);
  CHECK(t.func == sv::RtcwCastFunc::kChase && t.follow == 80 && t.slow && t.reach == 8);
  CHECK(t.is_goto && status.goto_entity == 80 && status.goto_id == 50);
  // The next frame, still far: the ask is renewed for half a second.
  now = {1050, true, 200, 80, 200, false};
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kGoing);
  CHECK(t.asked_until == 1550);
  // Within reach: done, idle, the think not marked changed.
  now = {1100, true, 6, 80, 6, false};
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kDone);
  CHECK(t.func == sv::RtcwCastFunc::kIdle && t.follow == -1 && t.changed_at == 50);
  // Once the think changed by its own turn, the old goto no longer holds: it starts again.
  t.changed_at = 1200;
  now = {1250, true, 100, 80, 100, true};
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kStarted);
  CHECK(!t.slow && t.reach == 32);
  // Not stopping, it is done within 64.
  now = {1300, true, 60, 80, 60, true};
  CHECK(sv::rtcw_cast_goto(t, m, status, now) == sv::RtcwGotoOut::kDone);
  // A marker already within 8, and one the map lacks.
  sv::RtcwScriptStatus fresh;
  now = {1400, false, 0, 81, 4, false};
  CHECK(sv::rtcw_cast_goto(t, m, fresh, now) == sv::RtcwGotoOut::kDone);
  now = {1400, false, 0, -1, 0, false};
  CHECK(sv::rtcw_cast_goto(t, m, fresh, now) == sv::RtcwGotoOut::kNoMarker);
}

TEST(rtcw_cast_move_a_stride_goto_walks_until_it_stands) {
  struct Step {
    sv::RtcwGotoOut out;
    bool nostop, moving, done;
  };
  const Step steps[] = {
      {sv::RtcwGotoOut::kGoing, false, true, false},
      {sv::RtcwGotoOut::kDone, false, true, false},  // there, still moving
      {sv::RtcwGotoOut::kDone, false, false, true},
      {sv::RtcwGotoOut::kDone, true, true, true},  // not stopping: done moving
  };
  for (const Step& st : steps) {
    sv::RtcwCastThink t;
    CHECK(sv::rtcw_cast_goto_stride(t, st.out, sv::RtcwStride::kWalk, st.nostop, st.moving) ==
          st.done);
    CHECK((t.stride == sv::RtcwStride::kWalk) == !st.done);
    CHECK(t.stride_frame == !st.done);
    sv::rtcw_cast_think_begins(t);
    CHECK(t.stride == sv::RtcwStride::kOwn);
  }
}

TEST(rtcw_cast_move_a_move_without_a_way_stands_and_by_hand_walks_straight) {
  ge::gen3::Aas aas;
  ge::gen3::BotLib lib = ge::gen3::bot_lib(aas, ge::gen3::bot_settings());
  sv::RtcwCastThink t;
  sv::RtcwCastMove m;
  sv::RtcwMoveBody body;
  body.slot = 3;
  body.origin = {0, 0, 0};
  body.running_speed = 220;
  body.on_ground = true;
  sv::RtcwMoveGoal goal;
  goal.at = {32, 0, 0};
  goal.entity = 90;
  goal.marker = true;
  goal.area = sv::rtcw_cast_goal_area(aas, nullptr, 0, goal.at);
  CHECK(goal.area == 0);
  const sv::RtcwMoveOut fail = sv::rtcw_cast_move_to(lib, t, m, body, goal);
  CHECK(fail.failure && !fail.view_set);
  CHECK(lib.hands[3].speed == 0);
  CHECK(m.has_went && m.went == goal.at);
  // By hand, 32 short of the marker: 100 + 300 x 32 / 64, looking at it.
  body.route_by_hand = true;
  const sv::RtcwMoveOut hand = sv::rtcw_cast_move_to(lib, t, m, body, goal);
  CHECK(!hand.failure && hand.view_set && near(hand.ideal.y, 0));
  CHECK(near(lib.hands[3].speed, 250) && near(lib.hands[3].dir.x, 1));
  // A character's kept area stands for a tenth of a second.
  sv::RtcwCastMove of;
  of.area = 17;
  of.area_at = 1000;
  CHECK(sv::rtcw_cast_goal_area(aas, &of, 1050, goal.at) == 17);
  CHECK(sv::rtcw_cast_goal_area(aas, &of, 1200, goal.at) == 17);  // no area there: still its own
  of.area = 0;
  CHECK(sv::rtcw_cast_goal_area(aas, &of, 1200, goal.at) == 0);
}
