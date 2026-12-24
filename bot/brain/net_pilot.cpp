// The net at a bot's hands (net_pilot.hpp): the goals off the route, the decisions held, the stall.
//
// ge:summary net_pilot_step's decisions held between draws, the route's goals, the stall's
// ge:summary hand-back
// ge:keywords net-pilot net_pilot_step net_goals stall hand-back held-decision
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_pilot_test.cpp
#include "bot/brain/net_pilot.hpp"

#include <algorithm>
#include <utility>

namespace ge::shooterbots {

namespace {

float dist(Vec3f a, Vec3f b) { return length(a - b); }

// The first point on `path` (from `at`, walked segment by segment) that lies `reach` from `at` in a
// straight line; the path's end when none does. `from` is the segment the walk starts at.
Vec3f point_at(std::span<const Vec3f> path, Vec3f at, float reach, size_t& from) {
  Vec3f prev = from > 0 && from <= path.size() ? path[from - 1] : at;
  for (size_t i = from; i < path.size(); ++i) {
    const Vec3f next = path[i];
    if (dist(next, at) >= reach) {
      // Along prev..next, the first place `reach` from `at` (halving: the distance only grows
      // from below `reach` to above it along this piece, near enough for a goal).
      float lo = 0, hi = 1;
      for (int k = 0; k < 12; ++k) {
        const float mid = 0.5f * (lo + hi);
        const Vec3f p = prev + (next - prev) * mid;
        (dist(p, at) < reach ? lo : hi) = mid;
      }
      from = i;
      return prev + (next - prev) * hi;
    }
    prev = next;
  }
  from = path.size();
  return path.empty() ? at : path.back();
}

float wrap(float d) {
  while (d > 180) d -= 360;
  while (d <= -180) d += 360;
  return d;
}

}  // namespace

void net_pilot_init(NetPilot& p, std::shared_ptr<const Net> net, uint32_t seed) {
  p = NetPilot{};
  p.net = std::move(net);
  p.rng = core::make_rng(seed ^ 0x7f4a7c15u);
  if (p.net) net_prepare(*p.net, p.scratch);
}

bool net_goals(std::span<const Vec3f> path, Vec3f at, Vec3f& near, Vec3f& far) {
  if (path.empty()) return false;
  size_t from = 0;
  near = point_at(path, at, kNetGoalNear, from);
  far = point_at(path, at, kNetGoalFar, from);
  return dist(far, at) > 8;
}

bool net_pilot_mode(PilotMode m) {
  return m == PilotMode::walk || m == PilotMode::strafe || m == PilotMode::hop;
}

int net_pilot_weapon(NetPilot& p, const MoveWorld& world, Vec3f origin, Vec3f velocity,
                     std::span<const Vec3f> path, float yaw, float pitch, uint32_t ready) {
  if (!p.net || (ready & 0x1feu) == 0) return 0;
  NetSelf self;
  self.origin = origin;
  self.velocity = velocity;
  self.yaw = yaw;
  self.pitch = pitch;
  if (!net_goals(path, origin, self.goal_near, self.goal_far))
    self.goal_near = self.goal_far = origin;
  self.match = p.match;
  self.arms = p.arms;
  self.talk = p.talk;
  self.now = p.now;
  net_view(world, self, p.view);
  net_run(*p.net, p.view, p.scores, p.scratch);
  // The fire head sits after the move's nine scores and the jump's two; its pick 0 holds.
  const std::span<const float> fire = std::span<const float>(p.scores).subspan(11, kNetFirePicks);
  int best = 0;
  for (int k = 1; k <= kNetWeaponSlots; ++k)
    if ((ready >> k & 1u) != 0 &&
        (best == 0 || fire[static_cast<size_t>(k)] > fire[static_cast<size_t>(best)]))
      best = k;
  p.stats.weapon_asks++;
  return best;
}

bool net_pilot_step(NetPilot& p, const MoveWorld& world, Vec3f origin, Vec3f velocity,
                    std::span<const Vec3f> path, float yaw, float pitch, bool pilot_turn, int msec,
                    MoveCmd& cmd) {
  const double dt = msec / 1000.0;
  p.clock += dt;
  p.stats.commands++;
  Vec3f near, far;
  const bool goals = p.net && pilot_turn && net_goals(path, origin, near, far);
  if (!goals || p.clock < p.back_until) {
    p.driving = false;
    p.held_left = 0;
    p.stalling = false;
    return false;
  }
  if (!p.driving) {  // taking over: the view from where the bot's hand left it
    p.yaw = yaw;
    p.pitch = pitch;
    p.held_left = 0;
    p.yaw_rate = 0;
    p.pitch_rate = 0;
  }
  // The stall: over each window, the bot got hardly anywhere from where it began (standing, or
  // circling in one place) with the route's end still to reach, however near it is: people's
  // recordings always run on past a goal, so a net a few steps short of its last one may stand.
  if (!p.stalling) {
    p.stall_from = p.clock;
    p.stall_at = origin;
    p.stalling = true;
  }
  if (p.clock - p.stall_from >= kNetStallS) {
    const bool stalled = dist(origin, p.stall_at) < kNetStallUnits;
    p.stall_from = p.clock;
    p.stall_at = origin;
    if (stalled) {
      p.stats.hand_backs++;
      p.back_until = p.clock + kNetBackS;
      p.driving = false;
      p.held_left = 0;
      p.stalling = false;
      return false;
    }
  }
  if (p.held_left <= 0) {
    NetSelf self;
    self.origin = origin;
    self.velocity = velocity;
    self.yaw = p.yaw;
    self.pitch = p.pitch;
    self.goal_near = near;
    self.goal_far = far;
    self.match = p.match;
    self.arms = p.arms;
    self.talk = p.talk;
    self.now = p.now;
    net_view(world, self, p.view);
    net_run(*p.net, p.view, p.scores, p.scratch);
    p.held = net_draw(p.scores, p.rng);
    p.held_left = kNetDecide;
    p.stats.decisions++;
  }
  p.held_left--;
  // The ease: a first-order step toward the pick, its share dt / (ease + dt) (no exponential).
  const double share = p.turn_ease_s > 0 ? dt / (p.turn_ease_s + dt) : 1.0;
  p.yaw_rate += (p.held.yaw_rate - p.yaw_rate) * share;
  p.pitch_rate += (p.held.pitch_rate - p.pitch_rate) * share;
  p.yaw = wrap(p.yaw + static_cast<float>(p.yaw_rate * dt));
  p.pitch =
      std::clamp(static_cast<float>(p.pitch + p.pitch_rate * dt), kNetPitchLow, kNetPitchHigh);
  cmd.angles = {p.pitch, p.yaw, 0};
  cmd.forward = static_cast<int16_t>(kNetKey * static_cast<float>(p.held.forward));
  cmd.side = static_cast<int16_t>(kNetKey * static_cast<float>(p.held.side));
  cmd.up = 0;
  cmd.buttons =
      static_cast<uint8_t>((cmd.buttons & ~kButtonJump) | (p.held.jump ? kButtonJump : 0));
  p.driving = true;
  p.stats.driven++;
  return true;
}

}  // namespace ge::shooterbots
