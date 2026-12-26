// GOING TO A NODE AND FOR AN ITEM (fighter_parts.hpp): the pilot's goal set from the fighter's,
// on through a chain's pickup, never into a trap or the water for a fight; an item gone for through
// its button or its dive; the key items passed on the way, and why.
//
// ge:summary The fighter's goal handed to the pilot: a node, an item, a chain, the items passed
// ge:keywords fighter go_to go_item item_passed chains chain-goal goal-node dive button-first
// ge:keywords trap-guard pass-reasons item-passed brink_hold
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_fight_test.cpp
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "bot/brain/beams.hpp"
#include "bot/brain/bot.hpp"
#include "bot/brain/brink.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/perch.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots::fighter_parts {

namespace {

// A chain's pickup run through (`chains`): the item still believed there this long after is the
// news of its taking still to come, not a miss to go back for, s.
constexpr double kViaNews_s = 0.6;

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

}  // namespace

// Goes to node `node`; with `then` (a node, `chains`) on through it (the point `at`) to `then`.
void go_to(Fighter& f, int32_t node, int32_t then, sh::Vec3f at) {
  if (node < 0) return;
  if (f.reach_at >= 0 && !f.reach.reached(node)) return;  // no way there from here
  // Never into a trap (a pit no way on foot leads back out of) from outside it: a fight's place
  // to stand or a foe's last spot down there would drop him in for good. The way through the map
  // keeps its goal: an exit is often one (base1's, down a lift's shaft).
  if (f.trap && node != f.objective && static_cast<size_t>(node) < f.trap->size() &&
      (*f.trap)[static_cast<size_t>(node)]) {
    const int32_t here = f.reach_from;  // the node his reach was worked out from: where he stands
    if (here < 0 || static_cast<size_t>(here) >= f.trap->size() ||
        !(*f.trap)[static_cast<size_t>(here)])
      return;
  }
  // Nor down into the water from dry ground for a fight (base1: a soldier on the river's bank
  // walked him off its edge back into the river he had just climbed out of). The way through the
  // map keeps its goal wherever it is, and outside a fight every goal does.
  if (f.wet && f.mode != FightMode::roam && node != f.objective &&
      static_cast<size_t>(node) < f.wet->size() && (*f.wet)[static_cast<size_t>(node)]) {
    const int32_t here = f.reach_from;
    if (here >= 0 && static_cast<size_t>(here) < f.wet->size() &&
        !(*f.wet)[static_cast<size_t>(here)])
      return;
  }
  sb::Pilot& p = f.bot.pilot.pilot;
  const sb::PilotMode pm = p.mode;
  const bool active = pm != sb::PilotMode::idle && pm != sb::PilotMode::arrived;
  if (f.features[sb::Feature::chains]) {
    if (then == node) then = -1;
    if (active && node == f.goal_node) {
      if (p.via_k >= 0 && p.route[static_cast<size_t>(p.via_k)] == node) {
        // Through it already: on to the chain's goal, or another, or none.
        if (then == p.goal) return;
        sb::pilot_unchain(p);
        f.bot.pilot.goals.assign(1, p.goal);
        f.chain_node = -1;
        if (then >= 0 && sb::bot_chain(f.bot, then, at)) f.chain_node = then;
        return;
      }
      if (p.goal == node) {  // on the way to it: chained on now, if asked
        if (then >= 0 && sb::bot_chain(f.bot, then, at)) {
          f.chain_node = then;
          f.stats.chained++;
        }
        return;
      }
      // Just run through it on a chain: the pickup's news is a moment off.
      if (node == p.via_left && p.clock_s - p.via_left_at < kViaNews_s) return;
      // (otherwise the pilot is on to a goal the fighter has left: planned again below)
    } else if (active && p.goal == node && node == f.chain_node) {
      // The chain's goal is the goal now (its pickup run through, or taken): on, no plan again.
      if (p.via_k >= 0) {
        p.via_left = p.route[static_cast<size_t>(p.via_k)];
        p.via_left_at = p.clock_s;
        p.via_k = -1;
      }
      f.goal_node = node;
      f.chain_node = -1;
      if (then >= 0 && sb::bot_chain(f.bot, then, at)) {
        f.chain_node = then;
        f.stats.chained++;
      }
      return;
    } else if (pm == sb::PilotMode::arrived && node == f.goal_node) {
      // Standing on it (waiting for it): on to the next when there is one.
      if (then >= 0 && sb::bot_chain(f.bot, then, at)) {
        f.chain_node = then;
        f.stats.chained++;
      }
      return;
    }
    f.goal_node = node;
    f.chain_node = then;
    if (then >= 0) f.stats.chained++;
    sb::bot_goal(f.bot, node, then, at);
    return;
  }
  if (node == f.goal_node && pm != sb::PilotMode::idle && pm != sb::PilotMode::arrived) return;
  if (node == f.goal_node && pm == sb::PilotMode::arrived) return;  // standing on it
  f.goal_node = node;
  sb::bot_goal(f.bot, node);
}

// THE KEY ITEMS PASSED (the decision log's `item_passed`): each key item (an armour, the mega,
// the quad, the launcher) there within kOnTheWay that is not the short goal taken, and why: not
// known there (believed taken: knowledge.hpp), the short
// goal not looked for (`unasked`: its goal near, retreating, ...) or the first thing that bars it
// (on_the_way_bar). One decision an item; the log keeps a row when its reason changes.
void item_passed(Fighter& f, const ge::shooterbots::BotView& s, const Stats& st, sh::Vec3f me,
                 sh::Vec3f velocity, double t, int32_t near, const char* unasked,
                 ge::ai::Why* why) {
  for (size_t k = 0; k < f.items.size(); k++) {
    const ItemSpot& it = f.items[k];
    const auto i = static_cast<int32_t>(k);
    const int kind = it.kind == ItemKind::armor3                                       ? 0
                     : it.kind == ItemKind::armor2                                     ? 1
                     : it.kind == ItemKind::mega                                       ? 2
                     : it.kind == ItemKind::quad                                       ? 3
                     : it.kind == ItemKind::weapon && it.weapon == f.arsenal->launcher ? 4
                                                                                       : -1;
    // There on the server (its model sent), whatever the fighter believes: the record's truth.
    const bool there = it.ent >= 0 && static_cast<size_t>(it.ent) < s.world.entities.size() &&
                       s.world.entities[static_cast<size_t>(it.ent)].modelindex > 0;
    if (kind < 0 || !there || i == f.goal_item) continue;
    const float d = dist(me, it.at);
    if (d > kOnTheWay) continue;
    const char* bar = i == near     ? "taken on the way"
                      : !it.present ? "not known there"
                      : unasked     ? unasked
                                    : on_the_way_bar(f, s, st, me, velocity, t, i);
    if (bar == nullptr) bar = "farther than another";
    for (size_t r = 0; r < std::size(kPassReasons); r++)
      if (std::strcmp(kPassReasons[r], bar) == 0) f.stats.passed[kind][r]++;
    if (!why || i == near) continue;
    why->decide("item_passed");
    why->fact("item", i);
    why->fact("dist", d);
    why->fact("health", st.health);
    why->fact("x", me.x);
    why->fact("y", me.y);
    why->fact("z", me.z);
    why->choose(bar, it.label.c_str());
  }
}

// Goes for item `i`: through its button first while its door is shut. With `then` (an item,
// `chains`) and `i` there to take, on through it to `then` without a stop.
void go_item(Fighter& f, const ge::shooterbots::BotView& s, int32_t i, int32_t then) {
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  if (f.goal_item != i) f.stats.goal_changes++;
  f.goal_item = i;
  if (it.dive && f.reach_at >= 0 && !f.reach.reached(it.node)) {
    // Through the water: to the dive's node, then the field (fighter_command) takes it in.
    f.unlocking = false;
    if (f.last_dive != i) f.dives++;
    f.last_dive = i;
    f.diving = i;
    go_to(f, it.dive_node);
    return;
  }
  f.diving = -1;
  const bool unlock = door_shut(s, it) && it.button_node >= 0;
  if (unlock && !f.unlocking) f.buttons++;
  f.unlocking = unlock;
  int32_t then_node = -1;
  if (then >= 0 && then != i && !unlock && it.present) {
    const ItemSpot& n = f.items[static_cast<size_t>(then)];
    const bool by_dive = n.dive && f.reach_at >= 0 && !f.reach.reached(n.node);
    if (n.node >= 0 && n.node != it.node && !by_dive && !door_shut(s, n)) then_node = n.node;
  }
  f.chain_item = then_node >= 0 ? then : -1;
  go_to(f, unlock ? it.button_node : it.node, then_node, it.at);
}

namespace {

// Kept at a lip by the guard for two seconds, a floor of his way a few steps off: the dry floor
// round to it felt out (`way_round_lip`) and walked with care. Whether he goes it now.
bool goes_round_lip(Fighter& f, const BotView& s, int me, double t, bool held, sh::MoveCmd& cmd) {
  constexpr double kMakesUp_s = 2;  // held this long before he feels his way
  constexpr double kGiven_s = 4;    // to walk it
  constexpr double kAgain_s = 2;    // felt for again this long after no way was found
  constexpr double kRocks_s = 1;    // not held for this long he has left the lip
  constexpr float kRocks = 48;      // and so he has this far from where he was first held, units
  constexpr size_t kNodes = 4;      // the next so many of his way are tried
  constexpr float kOn = 5;          // this near a spot he is over it, units
  constexpr double kPace = 130;
  const Pilot& p = f.bot.pilot.pilot;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(me)];
  const bool walks = f.features[Feature::thinfloor] && p.mode == PilotMode::walk &&
                     p.g != nullptr && (d.flags & sh::kFlagOnGround) != 0;
  if (f.lip_way.empty()) {
    // Held at it again and again counts as well: he rocks on his heels there, back and to again.
    const float fx = d.origin.x - f.lip_from.x, fy = d.origin.y - f.lip_from.y;
    if (f.lip_since >= 0 && (t - f.brinked_at > kRocks_s || fx * fx + fy * fy > kRocks * kRocks))
      f.lip_since = -1;
    if (!held || !walks) return false;
    if (f.lip_since < 0) {
      f.lip_since = t;
      f.lip_from = d.origin;
    }
    if (t - f.lip_since < kMakesUp_s) return false;
    for (size_t q = std::min(p.k + kNodes, p.route.size() - 1); f.lip_way.empty() && q > p.k; q--)
      f.lip_way = way_round_lip(s.sv, *p.g, me, d.origin,
                                p.g->nodes[static_cast<size_t>(p.route[q])].origin);
    f.lip_since = f.lip_way.empty() ? t + kAgain_s - kMakesUp_s : -1;
    f.lip_until = t + kGiven_s;
    if (f.lip_way.empty()) return false;
  }
  const auto off = [&](sh::Vec3f o) {
    return std::sqrt((o.x - d.origin.x) * (o.x - d.origin.x) +
                     (o.y - d.origin.y) * (o.y - d.origin.y));
  };
  while (!f.lip_way.empty() && off(f.lip_way.front()) < kOn) f.lip_way.erase(f.lip_way.begin());
  if (t > f.lip_until) f.lip_way.clear();
  if (f.lip_way.empty()) return false;
  const sh::Vec3f to = f.lip_way.front();
  const double yaw = cmd.angles.y * (ge::core::kPi / 180.0);
  const double c = ge::core::libm::cos(yaw), n = ge::core::libm::sin(yaw);
  const double ux = (to.x - d.origin.x) / off(to), uy = (to.y - d.origin.y) / off(to);
  cmd.forward = static_cast<int16_t>(kPace * (ux * c + uy * n));
  cmd.side = static_cast<int16_t>(kPace * (ux * n - uy * c));
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  return true;
}

}  // namespace

namespace {

// HELD AT A LIP or before a laser, in a campaign: the guard has kept him on one spot of a walk for
// kHeld_s, so the step ahead is one he will never take. It is missed, and the way planned round it:
// he stood there to the end of the map (city2's lasers, e3m7's shelf by the lava).
void held_at_lip(Fighter& f, Vec3f at, double t) {
  constexpr double kHeld_s = 4, kLetGo_s = 0.5;
  constexpr float kSpot = 24;
  Pilot& p = f.bot.pilot.pilot;
  const Vec3f d = at - f.brink_spot;
  if (p.set.lip_walk <= 0 || p.mode != PilotMode::walk) return;
  if (t - f.brink_last > kLetGo_s || dot(d, d) > kSpot * kSpot) {
    f.brink_spot = at;
    f.brink_since = t;
  } else if (t - f.brink_since > kHeld_s) {
    f.brink_since = t;
    pilot_give_up_step(p);
  }
  f.brink_last = t;
}

}  // namespace

bool brink_hold(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, sh::MoveCmd& cmd) {
  f.brink_note = -1;
  const NavGraph* g = f.bot.pilot.pilot.g;
  if (!f.features[Feature::brink] || g == nullptr) return false;
  beams_note(f.beams, s, me, t, g->mild_beams);
  const auto goal = static_cast<size_t>(f.bot.pilot.pilot.goal);  // (-1: none)
  f.beams.bound.reset();
  if (goal < g->nodes.size()) f.beams.bound = g->nodes[goal].origin;
  // On a still fan's top, in a campaign: off it, whatever its edge looks like (perch.hpp; mine1's
  // shaft, where he stood on the fan to the end of the map).
  const PilotMode pm = f.bot.pilot.pilot.mode;
  if (f.bot.pilot.pilot.set.lip_walk > 0 && (pm == PilotMode::idle || pm == PilotMode::arrived) &&
      perch_keys(s, *g, me, cmd))
    return true;
  const bool flies = pm == PilotMode::run_up || pm == PilotMode::jump || pm == PilotMode::air;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(me)];
  const float faced = cmd.angles.y;
  const bool held = beams_hold(f.beams, s, me, !flies, t, cmd);
  if (cmd.angles.y != faced) f.bot.yaw = cmd.angles.y;  // turned to a leap's lane: his view follows
  if (held) {
    // Waiting for one that swings to go by he is not stuck: the walk he waits to take stays his way
    // (boss1's plate: left for blocked, his way back off it was a leap over the slime).
    constexpr double kWaits_s = 15;  // no more than some rounds of it, s
    if (f.beams.waited_at >= t && t - f.beams.waits_since < kWaits_s)
      f.bot.pilot.pilot.best_s = static_cast<float>(f.bot.pilot.pilot.stats.time_s);
    held_at_lip(f, d.origin, t);
    return true;
  }
  f.keys.across = !f.lip_way.empty() && goes_round_lip(f, s, me, t, false, cmd);
  if (f.keys.across) return false;
  // On his feet and no key held, or none left him by the guard: not on a ramp over lava.
  const auto stands_on_ramp = [&] {
    return pm != PilotMode::jump && pm != PilotMode::air && (d.flags & sh::kFlagOnGround) != 0 &&
           d.waterlevel == 0 && ramp_held(s.sv, *g, me, d.origin, cmd);
  };
  if (stands_on_ramp()) return true;
  // A flight the pilot proved lands safe (a gap trick's, or a hop by one) is not braked.
  const Pilot& p = f.bot.pilot.pilot;
  if (!brink_feet_free(f, cmd) || d.waterlevel != 0 || p.brink_free || p.floor_slides())
    return false;
  const BrinkGuard bg =
      brink_guard(s.sv, *g, me, d.origin, d.velocity, cmd, f.features[Feature::brinkfall],
                  f.bot.pilot.now, brink_hand(f, d.flags, d.origin));
  if (bg.ran)
    f.brink_note = bg.ways + (bg.fall_in ? 20 : bg.run_in ? 10 : 0) + (bg.changed ? 100 : 0);
  f.keys.across = goes_round_lip(f, s, me, t, bg.changed, cmd);
  if (!bg.changed || f.keys.across) return false;
  f.stats.brink++;
  held_at_lip(f, d.origin, t);
  f.brinked_at = t;
  stands_on_ramp();
  return true;
}

}  // namespace ge::shooterbots::fighter_parts
