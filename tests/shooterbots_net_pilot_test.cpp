// The net at a bot's hands (bot/brain/net_pilot.hpp): the route's goals, the modes the
// net may drive in, a net's keys driving a body along a straight route, and a stall handed back.
//
// ge:summary Tests: net_goals on a route, net_pilot_step driving a body and handing a stall back
// ge:keywords net-pilot net_goals net_pilot_step stall hand-back test
// ge:skill shooterbots bots
#include <memory>
#include <vector>

#include "bot/brain/net_pilot.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/pmove.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

struct OpenFloor {
  sh::HullData point, clip;
  sh::MoveWorld world;
  OpenFloor() {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, 4096},  {{-1, 0, 0}, 4096}, {{0, 1, 0}, 4096},
                {{0, -1, 0}, 4096}, {{0, 0, 1}, 0},     {{0, 0, -1}, 64}};
    const std::vector<sh::Brush> brushes = {b};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-4096, -4096, -64};
    world.solids[0].maxs = {4096, 4096, 0};
    world.count = 1;
  }
};

// A net that answers the same whatever it sees: move pick `move` (3 x (forward + 1) + side + 1),
// no jump, hold fire (but of the weapons, the rocket launcher (7) first, then the shotgun (2)), no
// turn.
std::shared_ptr<const sb::Net> constant(int move) {
  auto n = std::make_shared<sb::Net>();
  n->view_version = sb::kNetViewVersion;
  n->inputs = sb::kNetInputs;
  sb::NetLayer l;
  l.inputs = sb::kNetInputs;
  l.outputs = sb::kNetOutputs;
  l.weights.assign(static_cast<size_t>(sb::kNetInputs) * sb::kNetOutputs, 0.0f);
  l.biases.assign(sb::kNetOutputs, 0.0f);
  l.biases[static_cast<size_t>(move)] = 40;
  l.biases[9] = 40;  // jump: no
  constexpr size_t kYaw = 11 + sb::kNetFirePicks;
  l.biases[11] = 40;                      // fire: hold
  l.biases[11 + 7] = 20;                  // ... else the rocket launcher
  l.biases[11 + 2] = 10;                  // ... else the shotgun
  l.biases[kYaw] = 40;                    // yaw: still
  l.biases[kYaw + sb::kNetYawBins] = 40;  // pitch: still
  n->layers.push_back(std::move(l));
  return n;
}

// A body on the floor driven `seconds` along a straight route east by `p`; the last origin.
sh::Vec3f drive(sb::NetPilot& p, const OpenFloor& f, double seconds, int& driven) {
  sh::MoveState st;
  st.origin = {0, 0, 24};
  const sh::MoveSettings move;
  st.maxspeed = move.maxspeed;
  driven = 0;
  for (int i = 0; i < static_cast<int>(seconds * 1000 / 13); ++i) {
    const std::vector<sh::Vec3f> path = {st.origin + sh::Vec3f{256, 0, 0}, {3000, 0, 24}};
    sh::MoveCmd cmd;
    cmd.msec = 13;
    if (sb::net_pilot_step(p, f.world, st.origin, st.velocity, path, 0, 0, true, 13, cmd)) driven++;
    sh::run_command(st, cmd, move, f.world);
  }
  return st.origin;
}

}  // namespace

TEST(goals_lie_on_the_route_at_their_reach) {
  const std::vector<sh::Vec3f> path = {{100, 0, 0}, {100, 1000, 0}};
  sh::Vec3f near, far;
  CHECK(sb::net_goals(path, {0, 0, 0}, near, far));
  CHECK(std::fabs(sh::length(near) - sb::kNetGoalNear) < 1);
  CHECK(std::fabs(sh::length(far) - sb::kNetGoalFar) < 1);
  CHECK(std::fabs(near.x - 100) < 0.01f && std::fabs(far.x - 100) < 0.01f);
  // A route shorter than the far reach gives its end; none at all gives no goals.
  const std::vector<sh::Vec3f> shorter = {{300, 0, 0}};
  CHECK(sb::net_goals(shorter, {0, 0, 0}, near, far) && far.x == 300);
  CHECK(!sb::net_goals({}, {0, 0, 0}, near, far));
}

TEST(the_net_drives_only_the_grounds_walks) {
  CHECK(sb::net_pilot_mode(sb::PilotMode::walk) && sb::net_pilot_mode(sb::PilotMode::hop));
  CHECK(!sb::net_pilot_mode(sb::PilotMode::ride) && !sb::net_pilot_mode(sb::PilotMode::swim));
  CHECK(!sb::net_pilot_mode(sb::PilotMode::jump) && !sb::net_pilot_mode(sb::PilotMode::arrived));
  sb::NetPilot off;
  sb::net_pilot_init(off, nullptr, 1);
  const OpenFloor f;
  sh::MoveCmd cmd;
  cmd.forward = 123;
  const std::vector<sh::Vec3f> path = {{3000, 0, 24}};
  CHECK(!sb::net_pilot_step(off, f.world, {0, 0, 24}, {}, path, 0, 0, true, 13, cmd));
  CHECK(cmd.forward == 123);  // the pilot's, untouched
  sb::NetPilot on;
  sb::net_pilot_init(on, constant(7), 1);
  CHECK(!sb::net_pilot_step(on, f.world, {0, 0, 24}, {}, path, 0, 0, false, 13, cmd));
  CHECK(cmd.forward == 123);
}

TEST(a_net_that_runs_ahead_drives_the_body_along_the_route) {
  const OpenFloor f;
  sb::NetPilot p;
  sb::net_pilot_init(p, constant(7), 1);  // ahead, no side key
  int driven = 0;
  const sh::Vec3f end = drive(p, f, 2.0, driven);
  CHECK(end.x > 400);  // a run's speed east
  CHECK(std::fabs(end.y) < 1);
  CHECK(driven == static_cast<int>(2.0 * 1000 / 13));
  CHECK(p.stats.hand_backs == 0);
  CHECK(p.stats.decisions == (driven + sb::kNetDecide - 1) / sb::kNetDecide);
}

TEST(a_net_that_stands_still_hands_back_to_the_pilot) {
  const OpenFloor f;
  sb::NetPilot p;
  sb::net_pilot_init(p, constant(4), 1);  // no key at all
  int driven = 0;
  drive(p, f, 3.0, driven);
  CHECK(p.stats.hand_backs >= 1);
  CHECK(driven < static_cast<int>(3.0 * 1000 / 13));
}

TEST(a_net_that_stands_a_few_steps_short_of_the_routes_end_hands_back) {
  const OpenFloor f;
  sb::NetPilot p;
  sb::net_pilot_init(p, constant(4), 1);  // no key at all
  const std::vector<sh::Vec3f> path = {{120, 0, 24}};
  sh::MoveCmd cmd;
  int driven = 0;
  const int commands = static_cast<int>(3.0 * 1000 / 13);
  for (int k = 0; k < commands; ++k)
    driven += sb::net_pilot_step(p, f.world, {0, 0, 24}, {}, path, 0, 0, true, 13, cmd) ? 1 : 0;
  CHECK(p.stats.hand_backs == 1);
  CHECK(driven > 0 && driven < commands * 2 / 3);
}

TEST(the_net_names_the_weapon_it_would_fire_with_among_those_loaded) {
  const OpenFloor f;
  sb::NetPilot p;
  sb::net_pilot_init(p, constant(7), 1);
  const std::vector<sh::Vec3f> path = {{256, 0, 24}, {3000, 0, 24}};
  const auto ask = [&](uint32_t ready) {
    return sb::net_pilot_weapon(p, f.world, {0, 0, 24}, {}, path, 0, 0, ready);
  };
  CHECK(ask(1u << 2 | 1u << 7) == 7);  // the launcher, best of the two
  CHECK(ask(1u << 2 | 1u << 5) == 2);  // no launcher: the shotgun, next best
  CHECK(ask(1u << 1) == 1);            // the axe alone
  CHECK(ask(0) == 0);                  // nothing loaded
  CHECK(p.stats.weapon_asks == 3 && p.held_left == 0);
}
