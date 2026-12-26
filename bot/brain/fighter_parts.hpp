// THE FIGHTER IN PARTS (fighter.hpp): what fighter.cpp shares with the files it is split over,
// each defined in its own: what an item is worth and which one is gone for (fighter_items.cpp), and
// the bridges and doors that change the way (fighter_doors.cpp), and the goal handed to the pilot
// (fighter_goto.cpp). The fighter's own parts
// (`fighter_parts`): only those and fighter.cpp include this.
//
// ge:summary The fighter in parts: item worth and choice, the bridges and doors on the way
// ge:keywords fighter fighter-parts protection strength item_value door_shut best_item
// ge:keywords chain_after on_the_way pack_near watch_bridges locked_errands door_errand
// ge:keywords go_to go_item item_passed
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_fight_test.cpp
#pragma once

#include <cstdint>

#include "ai/why.hpp"
#include "bot/brain/brink.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots::fighter_parts {

// A short goal on the way (`on_the_way`): within this many units.
inline constexpr float kOnTheWay = 256;

inline float protection(float type, float value) { return type * value; }

inline float strength(const Stats& st) { return st.health + protection(st.armortype, st.armor); }

// WHAT AN ITEM IS WORTH AND WHICH ONE IS GONE FOR (fighter_items.cpp).
double item_value(const ItemSpot& it, const Stats& st);
// Whether a campaign's item lies there to be taken: believed there, and its model shown. (Not by
// its solid: a view made of a game's rows or of the network's tells none.)
bool item_lies(const BotView& s, const ItemSpot& it);
// What part of a full health box's worth this one has, by what it heals (Quake II's vials).
double health_part(const ItemSpot& it);
bool door_shut(const ge::shooterbots::BotView& s, const ItemSpot& it);
int32_t best_item(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                  sh::Vec3f me, double t, bool heal, const sh::Vec3f* enemy, ge::ai::Why* why,
                  int32_t skip = -1);
// A player in a small match with nothing better than what he spawned with: a gun first.
bool arms_first(const Fighter& f, const Stats& st);
// Item `i` is a gun that stays, and he has it: no goal to him.
bool gun_had(const Fighter& f, const Stats& st, int32_t i);
int32_t chain_after(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st, int32_t i,
                    double t, bool heal, const sh::Vec3f* enemy);
int32_t on_the_way(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                   sh::Vec3f me, sh::Vec3f velocity, double t);
// Why item `i` is no short goal on the way now (a literal: "the goal", "a mate's", "behind its
// run", ...), or null when it is one (distance aside: within kOnTheWay, the nearest wins).
const char* on_the_way_bar(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                           sh::Vec3f me, sh::Vec3f velocity, double t, int32_t i);
int32_t pack_near(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                  sh::Vec3f me, float reach);

// THE GOAL HANDED TO THE PILOT (fighter_goto.cpp).
// Goes to node `node`; with `then` (a node, `chains`) on through it (the point `at`) to `then`.
void go_to(Fighter& f, int32_t node, int32_t then = -1, sh::Vec3f at = {});
// Goes for item `i`: through its button first while its door is shut. With `then` (an item,
// `chains`) and `i` there to take, on through it to `then` without a stop.
void go_item(Fighter& f, const ge::shooterbots::BotView& s, int32_t i, int32_t then = -1);
// THE KEY ITEMS PASSED (the decision log's `item_passed`): each key item within kOnTheWay that is
// not the short goal taken (`near`), and why: not known there, not looked for (`unasked`) or the
// first thing that bars it (on_the_way_bar).
void item_passed(Fighter& f, const ge::shooterbots::BotView& s, const Stats& st, sh::Vec3f me,
                 sh::Vec3f velocity, double t, int32_t near, const char* unasked, ge::ai::Why* why);

// THE BRIDGES AND DOORS ON THE WAY (fighter_doors.cpp).
void watch_bridges(Fighter& f, const ge::shooterbots::BotView& s, int me);
bool locked_errands(const Fighter& f);
// Records the errand's start and end on `why` (the decision `door_errand`: the door, its button,
// shot or touched, and why it ended: open, no way but through it, its time up).
void door_errand(Fighter& f, const ge::shooterbots::BotView& s, double t,
                 ge::ai::Why* why = nullptr);
// (`fields`) THE ERRAND KNOWN BEFORE THE DOOR: the way to the goal item read off its field starts
// with a button whose door rests shut: that door's errand begun now, from wherever the fighter
// stands (door_errand runs it on), not when the route meets the door.
void field_errand(Fighter& f, const ge::shooterbots::BotView& s, double t,
                  ge::ai::Why* why = nullptr);
// (`bridgebutton`) The button that runs bridge `k` out (-1 none), and the errand to it when the
// route planned crosses that bridge while it is in.
int32_t bridge_button_of(Fighter& f, size_t k);
void bridge_errand(Fighter& f, double t);
// (`noroute`) The goal item the pilot finds no route to: through a bridge's button, or set aside.
// `no_route_to`: the node the pilot found no route to on its last steps (-1: none), going for item
// `item` (-1: none).
void noroute_watch(Fighter& f, sh::Vec3f me, double t, int32_t no_route_to, int32_t item,
                   ge::ai::Why* why);
// The world's line from `a` to `b` clear (no player stops it).
inline bool clear_line(const BotView& s, sh::Vec3f a, sh::Vec3f b) {
  return sh::trace_move(s.sv, a, {}, {}, b, sh::kTraceNoMonsters, -1).fraction >= 1;
}

// Whether item `i` is set aside as a goal now (`noroute`).
inline bool route_lost(const Fighter& f, int32_t i, double t) {
  return i >= 0 && i == f.noroute_item && t < f.noroute_until;
}
// No side step for a shot this long after the brink guard last held him on a ledge.
constexpr double kBrinkStill_s = 0.8;
// Whether the brink guard (brink.hpp) has the feet: walking, strafing, hopping, standing or
// waiting; and (`runupbrink`) a jump's run-up not pressing the jump this command, so a run that
// overshoots its takeoff (dm2's launcher gap, its takeoff 7 units from the lip) is braked there;
// and (`jumpbrink`) the run at a jump over a pit while it heads off the jump's line.
inline bool brink_feet_free(const Fighter& f, const sh::MoveCmd& cmd) {
  if (f.shore >= 0 || !f.dive.empty()) return false;  // (`harmout`) the way out is over it
  const PilotMode pm = f.bot.pilot.pilot.mode;
  // Nor a jump off a mover's top (`route_on_mover`): the guard sees the lava under it, not the top,
  // and held him 8 units short of the takeoff on boss1's ferry, round after round.
  if ((pm == PilotMode::run_up || pm == PilotMode::jump) && route_on_mover(f.bot.pilot.pilot))
    return false;
  if (pm == PilotMode::run_up)
    return f.features[Feature::runupbrink] && (cmd.buttons & sh::kButtonJump) == 0;
  if (pm == PilotMode::jump)
    return f.features[Feature::jumpbrink] && f.bot.pilot.pilot.off_jump &&
           (cmd.buttons & sh::kButtonJump) == 0;
  return pm == PilotMode::walk || pm == PilotMode::strafe || pm == PilotMode::hop ||
         pm == PilotMode::idle || pm == PilotMode::arrived || pm == PilotMode::wait;
}
// (`jumpbrink`) The time a key pressed now takes to come down, which the brink's stop leaves room
// for: a finger changed from W to S, on the ground (in the air the keys brake little or nothing).
// And (`thinfloor`) the pace on a thin floor over the pit; (`ledgestop`) the ledge his way keeps
// to.
inline BrinkHand brink_hand(const Fighter& f, int flags, sh::Vec3f at) {
  if ((flags & sh::kFlagOnGround) == 0) return {};
  const Pilot& p = f.bot.pilot.pilot;
  const bool walks = p.mode == PilotMode::walk && p.g != nullptr && p.k + 1 < p.route.size();
  const NavLink* on = p.g != nullptr && p.k + 1 < p.route.size()
                          ? pilot_parts::link_of(*p.g, p.route[p.k], p.route[p.k + 1])
                          : nullptr;
  BrinkHand hand{.late_s = f.features[Feature::jumpbrink] ? 0.07f : 0.f,
                 .thin_run = f.features[Feature::thinfloor] ? 170.f : 0.f,
                 .drop = f.features[Feature::ledgestop] ? pilot_parts::kept_ledge(p, at) : 0.f,
                 .board = on != nullptr ? on->mover : -1,
                 .step_to = walks && f.features[Feature::thinfloor]
                                ? &p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].origin
                                : nullptr};
  hand.hop = p.set.lip_walk > 0;
  // A platform to board that is not here yet: its lip is stopped at in good time, the whole of what
  // a hand takes from one key to the other (e3m4's trains over their well: he slid off its edge
  // some ten times a map).
  if (p.g != nullptr)
    for (size_t q = p.k; q < p.k + 3 && q + 1 < p.route.size(); q++) {
      const NavLink* l = pilot_parts::link_of(*p.g, p.route[q], p.route[q + 1]);
      if (l != nullptr && l->kind == NavKind::ride &&
          !nav_on_mover_top(f.bot.pilot.now, p.g->nodes[static_cast<size_t>(p.route[q])].origin)) {
        hand.late_s = 2 * hand.late_s;
        break;
      }
    }
  if (walks && f.features[Feature::thinfloor])
    for (size_t q = p.k > 0 ? p.k - 1 : 0, n = 0; q <= p.k + 1; q++)
      hand.way[n++] = &p.g->nodes[static_cast<size_t>(p.route[q])].origin;
  return hand;
}
// THE BRINK (fighter_goto.cpp): with the feet free, on the ground or in the air between a stair's
// steps, a hop's landings or a knock, no key carries him into lava or slime (in the air a wish
// against the run still brakes at the full acceleration: the air's cap is on the speed gained, not
// lost). Whether it changed the keys.
bool brink_hold(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, sh::MoveCmd& cmd);

// THE WEAPON (fighter_weapon.cpp): the best loaded at `range`, asked for by its number, at most
// one in `kImpulseGap_s` (`now`: at once); a blast weapon only while `blast_ok` (a companion's foe
// far enough from every player, companion.hpp).
inline constexpr double kImpulseGap_s = 0.5;
void choose_weapon(Fighter& f, const Stats& st, float range, double t, ai::Why* why,
                   bool blast_ok = true, bool now = false);

}  // namespace ge::shooterbots::fighter_parts
