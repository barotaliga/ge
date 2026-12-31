// Our grapple in the hand (held_hook.hpp).
//
// ge:summary Whether the player's own hook is out, how far off, and how his reel turns
// ge:keywords watch_hook held-grapple hook-out reel
// ge:skill held-weapons shooter
// ge:test tests/shooters_edge_hook_cable_test.cpp
#include "shooters_edge/client/held/held_hook.hpp"

#include <vector>

#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

namespace shooters_edge::client {

namespace {

constexpr float kSameHook = 100;    // units between two frames' hooks that are still one's
constexpr double kCatch_s = 0.25;   // the catch, and a moment with the hook home
constexpr double kMeasure_s = 0.1;  // how far off it is is measured this often
constexpr float kTurns = 8;         // units it moved in that time for the reel to turn

}  // namespace

void watch_hook(HeldHook& h, const FxState& fx, double t) {
  const std::vector<HookSeen>& hooks = fx.hooks;
  const ge::shooter::Vec3f& me_at = fx.hook_me_at;
  const int me_entity = fx.hook_me;
  const HookSeen* mine = nullptr;
  for (const HookSeen& k : hooks)
    if (k.owner > 0 && k.owner == me_entity) mine = &k;
  const HookCable* cable = own_hook_cable(fx, me_at, me_entity, t);
  const bool was = h.out;
  const auto look_near = [&](const ge::shooter::Vec3f& last) {
    for (const HookSeen& k : hooks)
      if (mine == nullptr && k.owner == 0 && ge::shooter::length(k.at - last) < kSameHook)
        mine = &k;
  };
  if (was) look_near(h.at);
  if (cable != nullptr) look_near(cable->to);
  h.out = mine != nullptr || cable != nullptr;
  if (h.out) h.at = mine != nullptr ? mine->at : cable->to;
  if (was && !h.out) h.until = t + kCatch_s;
  if (!h.out) return;
  const float off = ge::shooter::length(h.at - me_at);
  if (!was) {
    h.gun = false;
    h.runs = 1;
  } else if (t >= h.seen && t < h.seen + kMeasure_s) {
    return;
  } else {
    h.runs = off > h.off + kTurns ? 1 : off < h.off - kTurns ? -1 : 0;
  }
  h.off = off;
  h.seen = t;
}

}  // namespace shooters_edge::client
