// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bots moving, the parts their files share (q3_bot_move.hpp): the masks and
// reaches, the small vector helpers, and `Mover`, one bot's frame through the moving. Not part of
// the public API.
//
// ge:summary Quake III Arena's bots moving: the Mover and helpers q3_bot_move*.cpp share
// ge:keywords q3 bot-move mover
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include "shooters_edge/q3/server/q3_bot_move.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"

namespace shooters_edge::server {
namespace detail::q3_bot_moving {
namespace gc = ge::classic;

constexpr int32_t kSolidMask = gc::kQ3Solid | gc::kQ3PlayerClip;
constexpr int32_t kLiquids = gc::kQ3Lava | gc::kQ3Slime | gc::kQ3Water;
constexpr float kAvoidFor = 6;  // seconds a way given up on is avoided
constexpr int32_t kAvoidTries = 4, kMostSpots = 32;
constexpr sh::Vec3f kUp{0, 0, 1};
// A train leg's platform beside the way's start: its sides this near, and the start's feet from
// this far below its top (a stand height over it) to this far above.
constexpr float kLegReach = 32, kLegBelow = 16, kLegAbove = 160;

inline sh::Vec3f flat_to(sh::Vec3f to, sh::Vec3f from) { return {to.x - from.x, to.y - from.y, 0}; }

inline float length_sq(sh::Vec3f v) { return sh::dot(v, v); }

// The angle from `b` to `a` in degrees, the short way round.
inline float turn_between(float a, float b) {
  float d = a - b;
  if (a > b) {
    if (d > 180.0f) d -= 360.0f;
  } else if (d < -180.0f) {
    d += 360.0f;
  }
  return d;
}

inline int32_t kind_of(const Q3AasWay& w) { return w.kind & kQ3TravelKindMask; }
inline bool is(const Q3AasWay& w, Q3Travel t) { return kind_of(w) == static_cast<int32_t>(t); }

// What each kind of way is to the moving, by its number (0 and anything past the table: none of
// these): seconds it is kept before the bot chooses again, and whether an avoid spot is also
// checked against its middle stretch (only the kinds that keep to the floor between their ends).
struct KindTraits {
  float keep;
  bool floor_between;
};
constexpr KindTraits kTraits[] = {
    {8, true},    // 0: no kind
    {8, true},    // invalid
    {5, true},    // walk
    {5, true},    // crouch
    {5, true},    // barrier jump
    {5, false},   // jump
    {6, true},    // ladder
    {5, false},   // walk off a ledge
    {5, true},    // swim
    {5, true},    // water jump
    {5, false},   // teleport
    {10, false},  // elevator
    {6, false},   // rocket jump
    {6, false},   // BFG jump
    {8, false},   // grapple
    {8, true},    // double jump
    {8, true},    // ramp jump
    {8, true},    // strafe jump
    {10, false},  // jump pad
    {10, false},  // bobbing platform
};
inline KindTraits traits(int32_t kind) {
  const bool known = kind >= 0 && static_cast<size_t>(kind) < std::size(kTraits);
  return known ? kTraits[static_cast<size_t>(kind)] : KindTraits{8, true};
}
inline float keep_for(int32_t kind) { return traits(kind).keep; }
inline bool checks_between(int32_t kind) { return traits(kind).floor_between; }

// A speed that falls off as the bot nears a point `d` away: `base` short of `top` at the point,
// `rate` a unit back from it, no slower than `top` from `most` units away.
inline float approach_speed(float top, float base, float rate, float d, float most) {
  return top - (base - rate * std::min(d, most));
}

// The squared distance from `p` to the segment `a`..`b`: to the foot of `p` on the segment's line,
// or, when the foot lies past an end on some axis (the first such axis decides), to the end
// nearer the foot along that axis.
inline float segment_distance_sq(sh::Vec3f p, sh::Vec3f a, sh::Vec3f b) {
  sh::Vec3f along = b - a;
  sh::normalize(along);
  const sh::Vec3f foot = sh::mad(a, sh::dot(p - a, along), along);
  const auto past = [&](int k) {
    const float lo = std::min(a[k], b[k]), hi = std::max(a[k], b[k]);
    return foot[k] > hi || foot[k] < lo;
  };
  constexpr int kAxes[] = {0, 1, 2};
  const int* first = std::find_if(std::begin(kAxes), std::end(kAxes), past);
  if (first == std::end(kAxes)) return length_sq(p - foot);
  const int k = *first;
  const sh::Vec3f end = std::fabs(foot[k] - a[k]) < std::fabs(foot[k] - b[k]) ? a : b;
  return length_sq(p - end);
}

// One bot's frame through the moving: the library, its state and its hands.
struct Mover {
  Q3BotLib& lib;
  Q3BotMoveState& ms;
  const Q3Aas& aas;
  Q3BotHands& hands;

  Mover(Q3BotLib& l, Q3BotMoveState& m)
      : lib(l), ms(m), aas(*l.aas), hands(l.hands[static_cast<size_t>(m.client)]) {}

  float random() { return static_cast<float>(ge::core::next(lib.rng)); }
  float crandom() { return 2.0f * (random() - 0.5f); }

  void move(sh::Vec3f dir, float speed) { q3_bot_move(hands, dir, speed); }
  void act(int32_t bit) { q3_bot_act(hands, bit); }

  const Q3AasWay& way(int32_t n) const;
  const Q3AasAreaSettings& settings(int32_t area) const;
  bool has_ways(int32_t area) const { return settings(area).way_count > 0; }

  Q3AasWorldHit trace(sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to, int32_t pass,
                      int32_t mask) const;
  int32_t contents(sh::Vec3f p) const;
  Q3AasHit body_line(sh::Vec3f from, sh::Vec3f to, int32_t presence, int32_t pass) const;

  // --- movers -----------------------------------------------------------------------------

  static int32_t model_of(const Q3AasWay& w) { return w.face & 0xFFFF; }
  const Q3BotModel& model(int32_t n) const;
  bool mover_origin(int32_t n, sh::Vec3f& at) const;
  int32_t entity_model(int32_t e) const { return q3_bot_entity_model(lib.entities, e); }

  bool on_mover(const Q3AasWay& w) const;
  bool mover_down(const Q3AasWay& w) const;
  sh::Vec3f mover_bottom(const Q3AasWay& w) const;
  void bob_ends(const Q3AasWay& w, sh::Vec3f& start, sh::Vec3f& end, sh::Vec3f& now) const;
  bool beside_start(const Q3AasWay& w) const;

  // --- places -----------------------------------------------------------------------------

  float gap_distance(sh::Vec3f origin, sh::Vec3f dir, int32_t pass) const;

  bool barrier_jump(sh::Vec3f dir, float speed);

  void check_blocked(sh::Vec3f dir, bool check_floor, Q3BotMoveResult& r) const;

  int32_t stood_on() const;

  bool air_control(sh::Vec3f goal, sh::Vec3f& dir, float& speed) const;

  // --- choosing the way -------------------------------------------------------------------

  bool travel_allowed(const Q3AasWay& w, int32_t allowed) const;

  int32_t avoided_by(sh::Vec3f origin, const Q3AasWay& w,
                     const std::vector<Q3BotAvoidSpot>& spots) const;
  struct Avoid {
    int32_t way = 0, tries = 0;
    float until = 0;
  };

  int32_t way_to_goal(sh::Vec3f origin, int32_t area, int32_t last_goal_area, int32_t last_area,
                      const Avoid& avoid, const Q3BotGoal& goal, int32_t allowed,
                      int32_t move_allowed, const std::vector<Q3BotAvoidSpot>* spots,
                      int32_t* flags);

  Avoid avoid_of() const { return {ms.avoid_way, ms.avoid_tries, ms.avoid_until}; }

  void avoid_later(int32_t n);

  // --- the kinds of way -------------------------------------------------------------------

  using R = Q3BotMoveResult;

  R walk(const Q3AasWay& w);

  R crouch(const Q3AasWay& w);

  R barrier(const Q3AasWay& w);
  R barrier_air(const Q3AasWay& w);

  R swim(const Q3AasWay& w);

  R water_jump(const Q3AasWay& w);

  R water_jump_air(const Q3AasWay& w);

  R off_ledge(const Q3AasWay& w);
  R off_ledge_air(const Q3AasWay& w);

  sh::Vec3f run_up_point(const Q3AasWay& w) const;

  sh::Vec3f take_off(const Q3AasWay& w, float from_start);
  R jump(const Q3AasWay& w);

  R jump_air(const Q3AasWay& w);

  R ladder(const Q3AasWay& w);

  R teleport(const Q3AasWay& w);

  void approach(sh::Vec3f dir, float d, float top, float least, R& r);

  void ride(const Q3AasWay& w, bool at_end, R& r);

  bool near_end(const Q3AasWay& w, R& r);
  void wait_for(sh::Vec3f to_start, float d, int32_t why, R& r);

  void board(const Q3AasWay& w, sh::Vec3f to_start, float d1, R& r);
  sh::Vec3f towards_start(const Q3AasWay& w, float& d) const;

  R elevator(const Q3AasWay& w);

  R elevator_air(const Q3AasWay& w);

  R bob(const Q3AasWay& w);

  R bob_air(const Q3AasWay& w);
  bool looks(sh::Vec3f want) const;

  R weapon_jump(const Q3AasWay& w, int32_t weapon, bool aims_first);
  R weapon_jump_air(const Q3AasWay& w);

  R jump_pad(const Q3AasWay& w);

  // The grappling hook's way (q3_bot_move_hook.cpp): what the hook is doing (2 pulling, 1 flying,
  // 0 none), the way's hands, the ride once thrown, the walk up and throw, and letting go off it.
  int32_t hook_state() const;
  R grapple(const Q3AasWay& w);
  void hook_ride(const Q3AasWay& w);
  void hook_walk_up(const Q3AasWay& w, R& r);
  void grapple_let_go(const Q3AasWay& last);

  R jump_pad_air(const Q3AasWay& w);

  // The way's hands on the ground (`air` false) or finishing it in the air.
  R rocket_jump(const Q3AasWay& w) { return weapon_jump(w, lib.rocket_weapon, true); }
  R bfg_jump(const Q3AasWay& w) { return weapon_jump(w, lib.bfg_weapon, false); }
  R nothing(const Q3AasWay&) { return R{}; }

  // Each kind of way's hands on the ground and in the air, by the kind's number.
  using Hands = R (Mover::*)(const Q3AasWay&);
  struct KindHands {
    Hands ground, air;
  };
  static constexpr KindHands kHands[] = {
      {&Mover::nothing, &Mover::nothing},              // 0: no kind
      {&Mover::nothing, &Mover::nothing},              // invalid
      {&Mover::walk, &Mover::walk},                    // walk
      {&Mover::crouch, &Mover::nothing},               // crouch
      {&Mover::barrier, &Mover::barrier_air},          // barrier jump
      {&Mover::jump, &Mover::jump_air},                // jump
      {&Mover::ladder, &Mover::ladder},                // ladder
      {&Mover::off_ledge, &Mover::off_ledge_air},      // walk off a ledge
      {&Mover::swim, &Mover::swim},                    // swim
      {&Mover::water_jump, &Mover::water_jump_air},    // water jump
      {&Mover::teleport, &Mover::nothing},             // teleport
      {&Mover::elevator, &Mover::elevator_air},        // elevator
      {&Mover::rocket_jump, &Mover::weapon_jump_air},  // rocket jump
      {&Mover::bfg_jump, &Mover::weapon_jump_air},     // BFG jump
      {&Mover::grapple, &Mover::grapple},              // grapple
      {&Mover::nothing, &Mover::nothing},              // double jump
      {&Mover::nothing, &Mover::nothing},              // ramp jump
      {&Mover::nothing, &Mover::nothing},              // strafe jump
      {&Mover::jump_pad, &Mover::jump_pad_air},        // jump pad
      {&Mover::bob, &Mover::bob_air},                  // bobbing platform
  };
  R travel(const Q3AasWay& w, bool air);
  R in_goal_area(const Q3BotGoal& goal);
  bool on_entity(R& r);

  int32_t mover_way(int32_t n) const;

  bool keeps_way(const Q3AasWay& w, const Q3BotGoal& goal, int32_t allowed, const R& r);

  void on_ground_or_swimming(const Q3BotGoal& goal, int32_t allowed, R& r);

  void in_air(const Q3BotGoal& goal, int32_t allowed, R& r);
};

}  // namespace detail::q3_bot_moving

}  // namespace shooters_edge::server
