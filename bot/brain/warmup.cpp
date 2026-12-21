// The warm-up show (warmup.hpp).
//
// ge:summary The warm-up show: laps and rocket jumps drawn, the view swung round on some hops
// ge:keywords warmup warm-up show laps rocket-jump back-hop swing
// ge:skill bots shooterbots
// ge:test tests/bot_warmup_test.cpp
#include "bot/brain/warmup.hpp"

#include <algorithm>
#include <cmath>

#include "shooter/usercmd.hpp"
#include "shooter/world.hpp"
#include "shooterbots/aim.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/nav.hpp"

namespace sebot::brain {

namespace {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

constexpr double kGoal_s = 15;      // a goal not reached in this long is let go
constexpr double kArm_s = 15;       // this long for its items, then laps
constexpr double kLaps_s = 20;      // and this long at laps before it looks for items again
constexpr float kLapFar = 700;      // a lap's node this far off or more, units
constexpr double kRedraw_s = 1;     // nothing drawn: this long to the next draw
constexpr int kLapDraws = 8;        // laps drawn for one that keeps out of the water
constexpr float kReached = 56;      // a goal within this across is reached, units
constexpr float kReachedUp = 40;    // and this up or down
constexpr float kFit = 70;          // under this health it goes for its items
constexpr double kBackShare = 0.3;  // the share of hops flown facing back
constexpr float kSwing_s = 0.3f;    // the view right round in this long
constexpr float kRound = 180;
constexpr float kRise = 48;        // a rocket jump of the map lands this much up, units
constexpr double kPlayGap_s = 6;   // between two rocket jumps for the fun of it
constexpr double kLook_s = 0.3;    // no room for one here: looked for again after this long
constexpr double kAskGap_s = 0.5;  // between two asks for the launcher for one
constexpr float kPlayPitch = 78;   // their shot: at the floor he runs off, behind him
constexpr float kPlayRoom = 120;   // the room over his head one takes, units
constexpr float kPlaySafe = 160;   // no floor by lava or slime within this of one, units

bool near(sh::Vec3f a, sh::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return dx * dx + dy * dy <= kReached * kReached && std::fabs(dz) <= kReachedUp;
}

float across(sh::Vec3f a, sh::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y;
  return std::sqrt(dx * dx + dy * dy);
}

// Somewhere to stand and be seen from: no water, no mover's top, no trap.
bool dry(const sb::Fighter& f, const sb::NavGraph& g, int32_t n) {
  const auto i = static_cast<size_t>(n);
  const sb::NavNode& node = g.nodes[i];
  if (node.swim || node.wet || node.mover >= 0 || node.ride >= 0 || node.links == 0) return false;
  return !(f.trap != nullptr && i < f.trap->size() && (*f.trap)[i]);
}

// A rocket jump worth showing, off `from`: up onto something; none out of a pit, none that needs a
// mover.
bool show_jump(const sb::NavGraph& g, const sb::NavNode& from, const sb::NavLink& l) {
  return l.kind == sb::NavKind::rocket && l.escape < 0 && l.mover < 0 &&
         g.nodes[static_cast<size_t>(l.to)].origin.z - from.origin.z >= kRise;
}

// A rocket jump he takes, from a takeoff he can get to: its link (-1 none) and its takeoff.
int32_t draw_jump(WarmupShow& w, const sb::Fighter& f, const sb::NavGraph& g, int32_t& from) {
  const sb::NavJumper& jumper = f.bot.pilot.pilot.set.jumper;
  w.picks.clear();
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sb::NavNode& node = g.nodes[n];
    const auto id = static_cast<int32_t>(n);
    if (!f.reach.reached(id) || !dry(f, g, id)) continue;
    for (int32_t k = node.first_link; k < node.first_link + node.links; k++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(k)];
      if (!show_jump(g, node, l) || !jumper.takes(l) || !dry(f, g, l.to)) continue;
      w.picks.push_back(id);
      w.picks.push_back(k);
    }
  }
  if (w.picks.empty()) return -1;
  const size_t at = ge::core::pick_index(w.rng, w.picks.size() / 2) * 2;
  from = w.picks[at];
  return w.picks[at + 1];
}

// Room for a rocket jump anywhere: nothing low overhead, no floor by lava or slime near.
bool room_to_play(const sb::Fighter& f, sh::Vec3f at) {
  sh::MoveWorld* world = f.bot.pilot.world;
  if (world == nullptr) return false;
  if (sh::player_trace(*world, at, {at.x, at.y, at.z + kPlayRoom}).fraction < 1) return false;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  for (const sb::NavNode& n : g.nodes) {
    if (across(n.origin, at) > kPlaySafe) continue;
    for (int32_t k = n.first_link; k < n.first_link + n.links; k++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(k)];
      if (l.brink || l.brink_side) return false;
    }
  }
  return true;
}

int32_t draw_lap(WarmupShow& w, const sb::Fighter& f, const sb::NavGraph& g, sh::Vec3f at) {
  w.picks.clear();
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const auto id = static_cast<int32_t>(n);
    if (across(g.nodes[n].origin, at) < kLapFar || !f.reach.reached(id) || !dry(f, g, id)) continue;
    w.picks.push_back(id);
  }
  // One he gets to with dry feet.
  for (int tries = 0; tries < kLapDraws && !w.picks.empty(); tries++) {
    const int32_t goal = w.picks[ge::core::pick_index(w.rng, w.picks.size())];
    const std::vector<int32_t> way = f.reach.path_to(goal);
    if (std::all_of(way.begin(), way.end(), [&](int32_t n) {
          const sb::NavNode& node = g.nodes[static_cast<size_t>(n)];
          return !node.swim && !node.wet;
        }))
      return goal;
  }
  return -1;
}

void let_go(WarmupShow& w, sb::Fighter& f) {
  if (w.on) f.objective = -1;
  w.on = false;
  w.from = w.goal = -1;
}

}  // namespace

void warmup_plan(WarmupShow& w, sb::Fighter& f, sh::Vec3f at, float health, bool waits, double t) {
  const sb::NavGraph* g = f.bot.pilot.pilot.g;
  // The match on, dead, a foe in hand, or his reach not yet worked out: his own game.
  if (!waits || health <= 0 || g == nullptr || f.reach_at < 0 || f.mode != sb::FightMode::roam) {
    let_go(w, f);
    if (!waits) w.arm_t = -1, w.lap_until = 0;
    return;
  }
  if (w.on) {
    const bool late = t - w.goal_t > kGoal_s || t < w.goal_t;
    if (!late && w.from >= 0 && near(at, g->nodes[static_cast<size_t>(w.from)].origin)) {
      w.from = -1;  // at the takeoff: the jump
      w.goal_t = t;
    }
    if (!late && w.from < 0 && near(at, g->nodes[static_cast<size_t>(w.goal)].origin)) {
      w.laps += w.rocket ? 0 : 1;
      let_go(w, f);
    } else if (late) {
      let_go(w, f);
    }
  }
  if (!w.on) {
    if (t < w.draw_t) return;
    const bool armed = f.bot.pilot.pilot.set.jumper.rockets;
    if (t >= w.lap_until && (health < kFit || !armed)) {
      if (w.arm_t < 0) w.arm_t = t;
      if (t - w.arm_t < kArm_s) return;  // for his items, as in a match
      w.lap_until = t + kLaps_s;
    }
    w.arm_t = -1;
    // A rocket jump of the map and a lap by turns.
    const int32_t jump = armed && health >= kFit && !w.rocket ? draw_jump(w, f, *g, w.from) : -1;
    w.rocket = jump >= 0;
    w.goal = w.rocket ? g->links[static_cast<size_t>(jump)].to : draw_lap(w, f, *g, at);
    if (w.goal < 0) {
      w.draw_t = t + kRedraw_s;
      return;
    }
    w.on = true;
    w.goal_t = t;
  }
  f.objective = w.from >= 0 ? w.from : w.goal;
}

void warmup_command(WarmupShow& w, const sb::Fighter& f, sh::Vec3f at, bool onground, float health,
                    double t, int msec, sh::MoveCmd& cmd) {
  const bool hop = w.on && f.bot.pilot.pilot.mode == sb::PilotMode::hop && !f.bot.aiming;
  if (hop && !w.hopping) {
    w.turned = ge::core::chance(w.rng, kBackShare);
    if (w.turned) w.back_hops++;
  }
  w.hopping = hop;
  const float step = kRound / kSwing_s * static_cast<float>(msec) / 1000.0f;
  w.swing = hop && w.turned ? std::min(kRound, w.swing + step) : std::max(0.0f, w.swing - step);
  if ((cmd.buttons & sh::kButtonAttack) != 0 || f.bot.aiming) w.swing = 0;  // his own view to shoot
  // Off a hop's floor with the launcher up: the shot behind him with the jump, for the fun of it.
  const sb::Pilot& p = f.bot.pilot.pilot;
  const bool grounded =
      hop ? (cmd.buttons & sh::kButtonJump) != 0 : onground && p.mode == sb::PilotMode::walk;
  const bool plays = w.on && !w.rocket && !f.bot.aiming && p.set.jumper.rockets && health >= kFit &&
                     t >= w.play_t && (cmd.buttons & sh::kButtonAttack) == 0;
  if (plays && !f.bot.pilot.rocket_ready && cmd.impulse == 0 && t >= w.ask_t) {
    cmd.impulse = static_cast<uint8_t>(launcher_number(*f.arsenal));  // it comes up for the next
    w.ask_t = t + kAskGap_s;
  }
  if (plays && grounded && f.bot.pilot.rocket_ready) {
    w.play_t = t + kLook_s;
    if (room_to_play(f, at)) {
      w.play_t = t + kPlayGap_s;
      const float yaw = cmd.angles.y;
      cmd.angles = {kPlayPitch, sh::quantize_angle(yaw + kRound), 0};
      sb::turn_axes(cmd.forward, cmd.side, yaw, cmd.angles.y);
      cmd.buttons |= sh::kButtonAttack | sh::kButtonJump;
      w.swing = kRound;  // he looks back down at the floor he left
      w.turned = true;
      w.play_jumps++;
      return;
    }
  }
  if (w.swing <= 0) return;
  const float from = cmd.angles.y;
  cmd.angles.y = sh::quantize_angle(from + w.swing);
  sb::turn_axes(cmd.forward, cmd.side, from, cmd.angles.y);
}

std::string warmup_report(const WarmupShow& w, int rocket_jumps) {
  if (w.laps + w.play_jumps + w.back_hops == 0) return "";
  return " warm-up: " + std::to_string(w.laps) + " laps, " + std::to_string(w.play_jumps) +
         " rocket jumps for fun, " + std::to_string(rocket_jumps) + " of the map's, " +
         std::to_string(w.back_hops) + " back hops";
}

}  // namespace sebot::brain
