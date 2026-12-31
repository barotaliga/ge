// Return to Castle Wolfenstein's character blocked on its way (rtcw_cast_block.hpp).
//
// ge:summary Return to Castle Wolfenstein's character blocked on its way: the look, the step aside
// ge:keywords rtcw cast blocked avoid obstruction step-aside
// ge:skill shooter
// ge:test tests/rtcw_cast_block_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_block.hpp"

#include "core/libm/libm.hpp"
#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace core = ge::core;

using Kind = RtcwBlockHost::Blocker::Kind;

// The look: its rest, its one run, how near a run that hardly moved is, and the script's ear.
struct Look {
  int32_t rest_ms;
  int32_t run_ms;
  float hardly_moved;
  float heard_within;
};
constexpr Look kLook{300, 600, 10, 128};

// Another character: the speed it walks away at, how lately an asking still counts, and how long
// it steps aside when asked.
struct Others {
  float walking_away;
  int32_t asked_lately_ms;
  int32_t aside_ms;
};
constexpr Others kOthers{10, 500, kRtcwAsideMs};

// The search's rest: a fixed part and a random part, and the random grace taken off.
struct Rest {
  int32_t least_ms;
  int32_t spread_ms;
  int32_t grace_ms;
};
constexpr Rest kRest{50, 500, 500};

// A fan of headings: how far out and in what steps, in degrees.
struct Fan {
  int32_t out;
  int32_t step;
};
constexpr Fan kTowardGoal{140, 35}, kAnywhere{300, 60};

// The trial of a heading: runs, their length, the push, and the route slack it may add.
struct Heading {
  int32_t runs;
  int32_t run_ms;
  int8_t push;
  int32_t route_slack;
};
constexpr Heading kHeading{5, 400, 127, 200};

// How long it steps aside: from an entity, from a client (least and random spread, ms).
struct Steer {
  int32_t least_ms;
  int32_t spread_ms;
};
constexpr Steer kFromEntity{100, 200}, kFromClient{300, 400};

// Made way for: the speed it stands under, and the slack on an asking under way.
struct Way {
  float standing;
  int32_t asking_slack_ms;
};
constexpr Way kWay{5, 100};
// The health under which a tram car is a prop.
constexpr int32_t kTramPropHealth = 999;

// The swap of the fan's side: every half of this period.
constexpr int32_t kSidePeriodMs = 1000;
// The drop onto the ground of a copy that ended in the air.
constexpr float kDrop = 32;
// The score of an end on the way to a goal: this, less its distance from the goal.
constexpr float kGoalScore = 99999;

int32_t no_dice(void*) { return 0; }

sh::Vec3f origin_of(const gc::RtcwPlayerState& ps) {
  return {ps.origin[0], ps.origin[1], ps.origin[2]};
}

float distance(sh::Vec3f a, sh::Vec3f b) { return sh::length(a - b); }

// Whether a run from `from` that stopped at `end` went past `goal`.
bool went_past(sh::Vec3f from, sh::Vec3f goal, sh::Vec3f end) {
  if (distance(from, goal) >= distance(from, end)) return false;
  sh::Vec3f before = goal - from, after = goal - end;
  sh::normalize(before);
  sh::normalize(after);
  return sh::dot(before, after) < 0;
}

// Whether a touch ends a run: what it heads for (reached), or what stops it.
RtcwRunStop touch_stop(int32_t e, int32_t ground, int32_t hit, const RtcwRunHost& host) {
  if (e == ground) return RtcwRunStop::kNone;
  if (e == hit) return RtcwRunStop::kReached;
  if (e == gc::kRtcwEntityWorld) return RtcwRunStop::kNone;
  return host.stops(host.ctx, e) ? RtcwRunStop::kStopped : RtcwRunStop::kNone;
}

// Whether a character standing in the way counts as the blocker; it may be asked to step aside.
bool character_blocks(const RtcwBlockNow& now, int32_t e, const RtcwBlockHost::Blocker& other,
                      const RtcwBlockHost& host) {
  if (e == now.follow) return false;
  if (sh::length(other.velocity) > kOthers.walking_away) {
    sh::Vec3f away = other.velocity, toward = other.origin - origin_of(now.ps);
    sh::normalize(away);
    sh::normalize(toward);
    if (sh::dot(away, toward) > 0) return false;
  }
  RtcwBlock& b = *other.block;
  bool blocks = b.aside_until > now.now - kOthers.asked_lately_ms;
  if (!b.keeps_place) return blocks;
  if (host.ask(host.ctx, e, b.aside_at)) {
    b.aside_until = now.now + kOthers.aside_ms;
  } else {
    b.aside_until = now.now - 1;
    blocks = true;
  }
  return blocks;
}

}  // namespace

RtcwPredict rtcw_cast_predict(gc::RtcwPlayerState ps, gc::RtcwCommand cmd, int32_t frames,
                              int32_t frame_ms, int32_t hit, const RtcwRunHost& host,
                              const sh::Vec3f* hit_at) {
  RtcwPredict out;
  gc::RtcwMoveKeep keep;
  const gc::RtcwMoveRules rules = gc::rtcw_move_rules(gc::RtcwRelease::kSingle);
  gc::RtcwMove m;
  for (int32_t f = 0; f < frames && out.stop == RtcwRunStop::kNone; ++f) {
    m = gc::RtcwMove{};
    m.cmd = cmd;
    m.cmd.server_time = frame_ms;
    m.old_cmd = m.cmd;
    m.no_footsteps = true;
    m.dice = {nullptr, no_dice};
    ps.command_time = 0;
    gc::rtcw_move(ps, keep, m, host.world, rules);
    if (hit < 0) continue;
    for (int i = 0; i < m.touch_count && out.stop == RtcwRunStop::kNone; ++i)
      out.stop = touch_stop(m.touch[i], ps.ground_entity, hit, host);
    if (hit_at == nullptr) continue;
    sh::Vec3f dir;
    rtcw_cast_run_way(origin_of(ps), *hit_at, host.depth > 0, dir);
    cmd = host.command(host.ctx, dir, kRtcwRunSpeed);
  }
  out.end = origin_of(ps);
  out.ground = ps.ground_entity;
  if (out.ground == gc::kRtcwEntityNone) {
    const gc::RtcwTrace t =
        host.world.trace(host.world.ctx, out.end, m.mins, m.maxs, out.end - sh::Vec3f{0, 0, kDrop},
                         ps.client, m.trace_mask);
    if (!t.start_solid && !t.all_solid && t.fraction < 1) {
      out.end = t.end;
      out.ground = t.entity;
    }
  }
  out.touch_count = m.touch_count;
  for (int i = 0; i < m.touch_count; ++i) out.touch[i] = m.touch[i];
  return out;
}

bool rtcw_cast_avoid(RtcwBlock& b, RtcwBlockShared& shared, const RtcwAvoidAsk& ask,
                     const RtcwBlockHost& host, core::Rng& rng, sh::Vec3f& at) {
  if (ask.ps.ground_entity == gc::kRtcwEntityNone && host.run.depth <= 1) return false;
  if (b.search_after > ask.now - core::int_in(rng, 0, kRest.grace_ms - 1)) return false;
  b.search_after = ask.now + kRest.least_ms + core::int_in(rng, 0, kRest.spread_ms - 1);
  if (shared.searched_at == ask.now) return false;
  shared.searched_at = ask.now;

  const bool anywhere = ask.averts || !ask.has_goal;
  const Fan fan = anywhere ? kAnywhere : kTowardGoal;
  const int32_t side = anywhere || ask.now % kSidePeriodMs < kSidePeriodMs / 2 ? 1 : -1;
  const int32_t last = ask.wide ? fan.out : 0;
  const sh::Vec3f from = origin_of(ask.ps);
  const int32_t route = ask.has_goal ? host.travel(host.ctx, from) : 0;
  float best = 0;
  for (int32_t turn = -fan.out; turn <= last; turn += fan.step) {
    if (turn == 0 && !anywhere) continue;
    gc::RtcwCommand cmd = ask.cmd;
    cmd.forward_move = kHeading.push;
    cmd.right_move = 0;
    cmd.up_move = 0;
    cmd.angles[1] =
        gc::rtcw_angle_to_short(ask.ps.view_angles[1] + static_cast<float>(turn * side));
    const RtcwPredict p =
        rtcw_cast_predict(ask.ps, cmd, kHeading.runs, kHeading.run_ms, -1, host.run);
    float score = distance(p.end, ask.averts ? ask.danger : from);
    if (ask.has_goal && !ask.averts) score = kGoalScore - distance(p.end, ask.goal);
    if (score <= best || p.ground == gc::kRtcwEntityNone) continue;
    if (host.hits != nullptr && !host.hits(host.ctx, p.end)) continue;
    if (ask.has_goal && host.travel(host.ctx, p.end) >= route + kHeading.route_slack) continue;
    best = score;
    at = p.end;
  }
  return best > 0;
}

int32_t rtcw_cast_blocker(const RtcwBlockNow& now, const RtcwPredict& run,
                          const RtcwBlockHost& host) {
  int32_t found = -1;
  const bool hardly = distance(origin_of(now.ps), run.end) < kLook.hardly_moved;
  for (int i = 0; i < run.touch_count; ++i) {
    const int32_t e = run.touch[i];
    const RtcwBlockHost::Blocker other = host.blocker(host.ctx, e);
    bool blocks = false;
    switch (other.kind) {
      case Kind::kScriptMover:
      case Kind::kPlayer:
        blocks = true;
        break;
      case Kind::kEntity:
        blocks = hardly;
        break;
      case Kind::kCharacter:
        blocks = character_blocks(now, e, other, host);
        break;
    }
    if (blocks) found = e;
  }
  return found;
}

bool rtcw_cast_blocked(RtcwBlock& b, RtcwBlockShared& shared, const RtcwBlockNow& now,
                       const RtcwBlockHost& host, core::Rng& rng, sh::Vec3f& dir) {
  if (b.steer_until < now.now) {
    if (b.steer_until >= now.now - kLook.rest_ms) return false;
    const int32_t looked = b.steer_until;
    b.steer_until = now.now - 1;  // rests unless it finds something to step aside from
    const bool still = now.ps.velocity[0] == 0 && now.ps.velocity[1] == 0 &&
                       now.ps.velocity[2] == 0 && now.last_cmd.forward_move == 0 &&
                       now.last_cmd.right_move == 0;
    if (still) return false;
    const int32_t hit = now.goal_entity >= 0 ? now.goal_entity : now.self;
    const RtcwPredict run = rtcw_cast_predict(now.ps, now.cmd, 1, kLook.run_ms, hit, host.run);
    if (run.stop != RtcwRunStop::kStopped) return false;
    if (now.has_goal && went_past(origin_of(now.ps), now.goal, run.end)) return false;
    const int32_t blocker = rtcw_cast_blocker(now, run, host);
    if (blocker < 0) return false;
    const RtcwBlockHost::Blocker what = host.blocker(host.ctx, blocker);
    if (what.named && distance(origin_of(now.ps), what.origin) < kLook.heard_within &&
        host.heard(host.ctx, blocker)) {
      b.steer_until = looked;  // its script handles it: the look goes on next frame
      return false;
    }
    RtcwAvoidAsk ask;
    ask.ps = now.ps;
    ask.cmd = now.last_cmd;
    ask.now = now.now;
    ask.has_goal = now.has_goal;
    ask.goal = now.goal;
    ask.wide = blocker >= kRtcwGameClients;
    ask.averts = now.averts;
    ask.danger = now.danger;
    sh::Vec3f to;
    if (!rtcw_cast_avoid(b, shared, ask, host, rng, to)) return false;
    b.steer_yaw = ge::gen3::yaw_of(to - origin_of(now.ps));
    const Steer s = blocker >= kRtcwGameClients ? kFromEntity : kFromClient;
    b.steer_until = now.now + s.least_ms + core::int_in(rng, 0, s.spread_ms - 1);
  }
  const double yaw = static_cast<double>(b.steer_yaw) * (ge::gen3::kPi / 180.0);
  dir = {static_cast<float>(core::libm::cos(yaw)), static_cast<float>(core::libm::sin(yaw)), 0};
  return true;
}

bool rtcw_cast_same_side(int32_t a, int32_t b, bool held) {
  if (a == b) return true;
  const auto neutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
  return (a == neutral || b == neutral) && !held;
}

bool rtcw_cast_makes_way(const RtcwBlock& other, bool same_side, float speed, int32_t now) {
  if (!same_side || other.keeps_place || speed >= kWay.standing) return false;
  return other.aside_until < now + kWay.asking_slack_ms;
}

bool rtcw_cast_uses(const RtcwTouchedMover& m) {
  if (!m.brush || m.fixed || m.prop) return false;
  return !m.tram || m.health >= kTramPropHealth;
}

}  // namespace shooters_edge::server
