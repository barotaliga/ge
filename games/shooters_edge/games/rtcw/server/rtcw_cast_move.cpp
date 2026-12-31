// Return to Castle Wolfenstein's character moves (rtcw_cast_move.hpp).
//
// ge:summary Return to Castle Wolfenstein's character moves: chase, script gotos, bot moves
// ge:keywords rtcw cast move chase gotomarker move-to-pos speed-scale
// ge:skill shooter
// ge:test tests/rtcw_cast_move_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_move.hpp"

#include <array>

#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"
#include "gen3/angles.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace tfl = ge::gen3::tfl;

// The script's goto: the reach slowing, the reach not stopping, how near counts as passed when
// not stopping, and how long one ask lasts.
struct GotoReach {
  float slowing, nostop, passed;
  int32_t ask_ms;
};
constexpr GotoReach kGoto{8, 32, 64, 500};

// A chased character not in the level is waited for until this level time.

// Slowing near: only reaches under this slow the pace.
constexpr float kSlowReach = 48;

// The look-ahead of the pace fall-off and its floor, by stride.
struct Falloff {
  float ahead_s, floor;
};
constexpr Falloff kWalkFall{0.2f, 0.2f}, kCrouchFall{0.2f, 0.3f}, kRunFall{0.3f, 0.2f};

// The goal: its half-size, how fresh a character's kept area must be, and the speed under which
// a character always forgets the ways it gave up on.
struct GoalRules {
  float half;
  int32_t fresh_ms;
  float slow_runner;
};
constexpr GoalRules kGoal{8, 100, 100};

// The search for a point's area: the line upwards, then the lines round about.
struct AreaSearch {
  float lift, spread;
};
constexpr AreaSearch kSearch{10, 32};

// Walking straight at a marker: full speed past `near`, else from `least` up by `rise`.
struct ByHand {
  float near, least, rise;
};
constexpr ByHand kByHand{64, 100, 300};

// Looking round the next corner: the yaw swings towards the route's look by at most this much.
constexpr float kCornerSwing = 45;
constexpr float kFullTurn = ge::gen3::kTurn, kHalfTurn = kFullTurn / 2;

float half_turn_wrapped(float a) {
  while (a > kHalfTurn) a -= kFullTurn;
  while (a < -kHalfTurn) a += kFullTurn;
  return a;
}

// The view along the move turned towards the route's look round the next corner.
sh::Vec3f round_corner(sh::Vec3f ideal, sh::Vec3f look) {
  const float off = half_turn_wrapped(ideal.y - look.y);
  float yaw = look.y;
  if (off > kCornerSwing) yaw = ideal.y - kCornerSwing;
  if (off < -kCornerSwing) yaw = ideal.y + kCornerSwing;
  while (yaw >= kFullTurn) yaw -= kFullTurn;
  while (yaw < 0) yaw += kFullTurn;
  return {half_turn_wrapped(look.x) / 2, yaw, ideal.z};
}

void forget_ways(RtcwCastMove& m) { ge::gen3::bot_reset_avoid_ways(m.ms); }

// The first area a line reaches, 0 for none.
int32_t first_area(const ge::gen3::Aas& aas, sh::Vec3f from, sh::Vec3f to) {
  for (const ge::gen3::AasCrossing& c : ge::gen3::aas_trace_areas(aas, from, to, 1))
    if (c.area != 0) return c.area;
  return 0;
}

}  // namespace

int32_t rtcw_cast_point_area(const ge::gen3::Aas& aas, sh::Vec3f p) {
  if (const int32_t a = ge::gen3::aas_area_at(aas, p); a != 0) return a;
  if (const int32_t a = first_area(aas, p, p + sh::Vec3f{0, 0, kSearch.lift}); a != 0) return a;
  const std::array<float, 2> sides{-kSearch.spread, kSearch.spread};
  for (const float x : sides) {
    for (const float y : sides) {
      if (const int32_t a = first_area(aas, p, p + sh::Vec3f{x, y, kSearch.lift}); a != 0) return a;
    }
  }
  return 0;
}

void rtcw_cast_think_begins(RtcwCastThink& t) {
  t.pace = 1;
  t.view_locked = false;
  if (t.stride_frame) {
    t.stride = RtcwStride::kOwn;
    t.stride_frame = false;
  }
}

void rtcw_cast_idle(RtcwCastThink& t, RtcwCastMove& m, int32_t now, bool turned) {
  t.func = RtcwCastFunc::kIdle;
  t.follow = -1;
  forget_ways(m);
  if (turned) t.changed_at = now;
}

void rtcw_cast_chase_start(RtcwCastThink& t, int32_t entity, float reach, bool slow) {
  t.func = RtcwCastFunc::kChase;
  t.follow = entity;
  t.reach = reach;
  t.slow = slow;
  t.is_goto = false;
}

void rtcw_cast_chase_idle_start(RtcwCastThink& t, RtcwCastMove& m, int32_t entity, float reach) {
  forget_ways(m);
  t.func = RtcwCastFunc::kChaseIdle;
  t.follow = entity;
  t.reach = reach;
}

void rtcw_cast_turned(RtcwCastThink& t, RtcwCastMove& m, int32_t now) {
  forget_ways(m);
  t.changed_at = now;
}

RtcwChaseStep rtcw_cast_chase_step(const RtcwCastThink& t, const RtcwChaseNow& now) {
  using S = RtcwChaseStep;
  if (t.follow < 0) return S::kIdle;
  if (!now.ready) return now.waits && now.now < kRtcwJoinWaitMs ? S::kHold : S::kIdle;
  if (t.is_goto && now.now > t.asked_until) return S::kIdle;
  if (!(t.slow && now.distance < t.reach && now.grounded)) return S::kMove;
  return now.scripted ? S::kIdle : S::kHold;
}

RtcwChaseIdleStep rtcw_cast_chase_idle_step(const RtcwCastThink& t, const RtcwChaseNow& now) {
  using S = RtcwChaseIdleStep;
  if (t.follow < 0) return S::kIdle;
  if (!now.ready || (t.is_goto && now.now > t.asked_until)) return S::kWait;
  return now.distance > t.reach ? S::kChase : S::kStay;
}

float rtcw_cast_pace_for_distance(RtcwStride stride, bool crouching, float distance, float reach,
                                  const RtcwSpeeds& speeds) {
  float speed = speeds.run;
  Falloff fall = kRunFall;
  if (stride == RtcwStride::kWalk) {
    speed = speeds.walk;
    fall = kWalkFall;
  } else if (stride == RtcwStride::kCrouch || crouching) {
    speed = speeds.crouch;
    fall = kCrouchFall;
  }
  const float left = distance - reach < 1 ? 1 : distance - reach;
  const float covered = speed * fall.ahead_s;
  if (covered <= left) return 1;
  return fall.floor + (1 - fall.floor) * (left / covered);
}

void rtcw_cast_chase_slows(RtcwCastThink& t, float distance, bool crouching,
                           const RtcwSpeeds& speeds) {
  if (t.slow && t.reach > 0 && t.reach < kSlowReach)
    t.pace = rtcw_cast_pace_for_distance(t.stride, crouching, distance, t.reach, speeds);
}

RtcwGotoOut rtcw_cast_goto(RtcwCastThink& t, RtcwCastMove& m, RtcwScriptStatus& status,
                           const RtcwGotoNow& now) {
  const bool same_think = status.goto_entity >= 0 && status.goto_id == t.changed_at;
  if (same_think && now.chasing_named) {
    const float within = t.slow ? t.reach : kGoto.passed;
    if (now.to_chased < within) {
      t.asked_until = 0;
      rtcw_cast_idle(t, m, now.now, false);
      return RtcwGotoOut::kDone;
    }
    t.asked_until = now.now + kGoto.ask_ms;
    return RtcwGotoOut::kGoing;
  }
  if (now.marker < 0) return RtcwGotoOut::kNoMarker;
  if (now.to_marker < (now.cast ? kRtcwReachCast : kGoto.slowing)) return RtcwGotoOut::kDone;
  status.goto_entity = now.marker;
  const bool slow = now.cast || !now.nostop;
  float reach = slow ? kGoto.slowing : kGoto.nostop;
  if (now.cast) reach = kRtcwReachCast;
  rtcw_cast_chase_start(t, now.marker, reach, slow);
  t.is_goto = !now.cast;
  t.asked_until = std::numeric_limits<int32_t>::max();
  status.goto_id = t.changed_at;
  return RtcwGotoOut::kStarted;
}

bool rtcw_cast_goto_stride(RtcwCastThink& t, RtcwGotoOut out, RtcwStride stride, bool nostop,
                           bool moving) {
  const bool reached = out == RtcwGotoOut::kDone || out == RtcwGotoOut::kNoMarker;
  if (reached && (nostop || !moving)) return true;
  t.stride = stride;
  t.stride_frame = true;
  return false;
}

int32_t rtcw_cast_ways() { return (tfl::kDefault & ~tfl::kJumpPad) | tfl::kSlime; }

int32_t rtcw_cast_goal_area(const ge::gen3::Aas& aas, const RtcwCastMove* of, int32_t now,
                            sh::Vec3f at) {
  if (of != nullptr && of->area_at > now - kGoal.fresh_ms) return of->area;
  const int32_t area = rtcw_cast_point_area(aas, at);
  return area == 0 && of != nullptr ? of->area : area;
}

RtcwMoveOut rtcw_cast_move_to(ge::gen3::BotLib& lib, RtcwCastThink& t, RtcwCastMove& m,
                              const RtcwMoveBody& body, const RtcwMoveGoal& goal) {
  RtcwMoveOut out;
  ge::gen3::BotHands& hands = lib.hands[static_cast<size_t>(body.slot)];
  ge::gen3::BotMoveInit init;
  init.origin = body.origin;
  init.velocity = body.velocity;
  init.view_offset = {0, 0, body.view_height};
  init.view = body.view;
  init.entity = init.client = body.slot;
  init.think_time = body.think_s;
  init.presence = body.ducked ? ge::gen3::kAasPresenceCrouch : ge::gen3::kAasPresenceStand;
  if (body.on_ground) init.flags |= ge::gen3::botmfl::kOnGround;
  if (body.knocked) init.flags |= ge::gen3::botmfl::kTeleported;
  if (body.water_jump) init.flags |= ge::gen3::botmfl::kWaterJump;
  ge::gen3::bot_move_begin(m.ms, init);
  m.ms.look_ahead = true;
  m.blocked = false;
  const bool new_point = !m.has_went || !(m.went == goal.at);
  if (body.running_speed < kGoal.slow_runner || new_point) forget_ways(m);
  if (new_point) {
    m.went = goal.at;
    m.has_went = true;
  }
  if (body.route_by_hand && goal.marker) {
    sh::Vec3f dir = goal.at - body.origin;
    const float distance = sh::normalize(dir);
    const float speed = distance < kByHand.near
                            ? kByHand.least + kByHand.rise * (distance / kByHand.near)
                            : ge::gen3::kBotMostSpeed;
    ge::gen3::bot_move(hands, dir, speed);
    out.view_set = true;
    out.ideal = ge::gen3::to_angles(dir);
    return out;
  }
  ge::gen3::BotGoal g;
  g.origin = goal.at;
  g.area = goal.area;
  g.entity = goal.entity;
  g.mins = {-kGoal.half, -kGoal.half, -kGoal.half};
  g.maxs = {kGoal.half, kGoal.half, kGoal.half};
  g.no_slow_approach = goal.entity >= 0 && goal.entity == t.follow && !t.slow;
  const ge::gen3::BotMoveResult r =
      ge::gen3::bot_move_to_goal(lib, m.ms, &g, goal.ways != 0 ? goal.ways : rtcw_cast_ways());
  m.blocked = r.blocked;
  if (r.failure) {
    out.failure = true;
    forget_ways(m);
    ge::gen3::bot_move(hands, {}, 0);
    return out;
  }
  out.on_obstacle = (r.flags & ge::gen3::botmr::kOnObstacle) != 0;
  if (r.flags & (ge::gen3::botmr::kMovementView | ge::gen3::botmr::kSwimView)) {
    out.view_set = true;
    out.ideal = r.view;
    t.view_locked = true;
    t.lock = r.view;
    return out;
  }
  if (body.fired) return out;
  out.view_set = true;
  sh::Vec3f along = body.velocity;
  if (sh::length(r.dir) < 0.5f)
    along = goal.at - body.origin;
  else if (sh::normalize(along) <= 1)
    along = r.dir;
  out.ideal = ge::gen3::to_angles(along);
  if (!body.walk_forward && (r.flags & ge::gen3::botmr::kLookAhead))
    out.ideal = round_corner(out.ideal, r.look);
  return out;
}

}  // namespace shooters_edge::server
