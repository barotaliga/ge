// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bots on a grappling hook's way (q3_bot_move.hpp § The grappling hook's way):
// the walk to the throwing spot, the throw, and the ride, each frame's verdict on the ride read
// from the hook's progress by one pure rule (`ride_verdict`).
//
// ge:summary Quake III Arena's bots on a grappling hook's way: walk up, aim, throw, ride, let go
// ge:keywords q3 bot-move grapple grappling-hook bot_grapple travel-grapplehook hook-ride
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_bot_move_internal.hpp"

namespace shooters_edge::server {
namespace detail::q3_bot_moving {

namespace {

// The ride's numbers: units and seconds.
struct HookLimits {
  float landing = 48;      // flat distance from the way's end where the ride may finish
  float closing = 1;       // units a frame the pull must still bring it nearer there
  float slack = 2;         // a pull that brings it less than this nearer is getting nowhere
  float patience = 0.4f;   // seconds the hook may be gone or getting nowhere before it is let go
  float aim = 2;           // degrees off the end's direction the throw allows, each way
  float on_spot = 5;       // units from the way's start where it throws
  float clear = 16;        // units short of the end a line may stop and still count as clear
  float ease_within = 70;  // nearer the start than this it slows, 4 units/s a unit
  float stride = 400;      // its walking speed farther off
};
constexpr HookLimits kHook;

enum class Ride : uint8_t { hold, finished, lost };

// One frame of the ride. `hook`: 0 none out, 1 flying, 2 pulling; `gap` the flat distance to the
// way's end now, `before` last frame's; `seen` the clock it last made progress, `now` the clock.
// `progress` is set when the hook is out and working.
Ride ride_verdict(int32_t hook, float gap, float before, float seen, float now, bool& progress) {
  progress = false;
  const bool landing = hook != 0 && gap < kHook.landing;
  if (landing) return before - gap < kHook.closing ? Ride::finished : Ride::hold;
  const bool nowhere = hook == 0 || (hook == 2 && gap > before - kHook.slack);
  if (!nowhere) {
    progress = true;
    return Ride::hold;
  }
  return seen < now - kHook.patience ? Ride::lost : Ride::hold;
}

}  // namespace

int32_t Mover::hook_state() const {
  if ((ms.flags & q3mfl::kGrapplePull) != 0) return 2;
  const auto thrown = [this](const Q3BotEntity& e) {
    return e.seen && e.state.kind == lib.missile_kind && e.state.weapon == lib.grapple_weapon;
  };
  const auto& all = lib.entities.entities;
  return std::any_of(all.begin(), all.end(), thrown) ? 1 : 0;
}

void Mover::grapple_let_go(const Q3AasWay& last) {
  if (is(last, Q3Travel::grapple)) return;
  ms.flags &= ~q3mfl::kActiveGrapple;
  ms.grapple_seen = 0;
}

Mover::R Mover::grapple(const Q3AasWay& w) {
  R r;
  const bool done = (ms.flags & q3mfl::kGrappleReset) != 0;
  if (done) {
    ms.flags &= ~q3mfl::kActiveGrapple;
    return r;
  }
  r.weapon = hands.weapon = lib.grapple_weapon;
  r.flags |= q3mr::kMovementWeapon;
  if ((ms.flags & q3mfl::kActiveGrapple) != 0) {
    hook_ride(w);
    return r;
  }
  hook_walk_up(w, r);
  return r;
}

void Mover::hook_ride(const Q3AasWay& w) {
  const float gap = std::sqrt(length_sq(flat_to(w.end, ms.origin)));
  bool progress = false;
  const Ride v =
      ride_verdict(hook_state(), gap, ms.grapple_distance, ms.grapple_seen, lib.time, progress);
  if (v != Ride::hold) {  // let go: this way is over, the next is chosen afresh
    ms.flags = (ms.flags & ~q3mfl::kActiveGrapple) | q3mfl::kGrappleReset;
    ms.way_until = 0;
    return;
  }
  if (progress) ms.grapple_seen = lib.time;
  ms.grapple_distance = gap;
  act(q3act::kAttack);
}

void Mover::hook_walk_up(const Q3AasWay& w, R& r) {
  ms.grapple_seen = lib.time;
  const sh::Vec3f eye = ms.origin + ms.view_offset;
  r.view = gc::q3_to_angles(w.end - eye);
  r.flags |= q3mr::kMovementView;
  const bool swimming = (ms.flags & q3mfl::kSwimming) != 0;
  sh::Vec3f to_spot = swimming ? w.start - ms.origin : flat_to(w.start, ms.origin);
  const float left = sh::normalize(to_spot);
  const bool aimed = std::fabs(turn_between(r.view.x, ms.view.x)) < kHook.aim &&
                     std::fabs(turn_between(r.view.y, ms.view.y)) < kHook.aim;
  if (left >= kHook.on_spot || !aimed) {
    check_blocked(to_spot, true, r);
    move(to_spot, left < kHook.ease_within ? 4 * left : kHook.stride);
    r.dir = to_spot;
  } else {
    const Q3AasWorldHit line = trace(eye, {}, {}, w.end, ms.entity, gc::kQ3Solid);
    if (std::sqrt(length_sq(w.end - line.end)) > kHook.clear) {
      r.failure = true;  // something stands between it and the end
      return;
    }
    act(q3act::kAttack);
    ms.flags |= q3mfl::kActiveGrapple;
    ms.grapple_distance = 999999;
  }
  // Wandered into another area before the throw: the way is chosen again.
  const int32_t here = ge::gen3::aas_area_at(aas, ms.origin);
  if (here != 0 && here != ms.way_area) ms.way_until = 0;
}

}  // namespace detail::q3_bot_moving
}  // namespace shooters_edge::server
