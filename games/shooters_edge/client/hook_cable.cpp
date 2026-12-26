// The grapple's cable (hook_cable.hpp).
//
// ge:summary The grapple's cable: its keeping by holder or by hook, and its links placed
// ge:keywords grapple cable hook hook-cable take_hook_cable draw_hook_cables links
// ge:skill shooter render
// ge:test tests/shooters_edge_hook_cable_test.cpp
#include "shooters_edge/client/hook_cable.hpp"

#include <algorithm>

#include "core/prng.hpp"
#include "shooters_edge/client/chain.hpp"
#include "shooters_edge/client/world_fx.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

constexpr size_t kMostCables = 128;
constexpr int kCableEntities = -(1 << 24);  // the links' numbers, down from here
// Map units between two tellings' hooks that are still one's: a tenth of a second of its flight,
// and what a door it rides may add.
constexpr float kSameHook = 100;
// A cable no one is named for starts at the player when it starts this near him: the hand's
// reach and what he moved since it was told.
constexpr float kInHand = 80;

}  // namespace

bool take_hook_cable(FxState& s, const Effect& e, double t) {
  if (e.name != kHookCable) return false;
  std::vector<HookCable>& all = s.hook_cables;
  std::erase_if(all, [t](const HookCable& c) { return t > c.until; });
  auto c = std::ranges::find_if(all, [&](const HookCable& k) {
    if (e.entity > 0 || k.entity > 0) return k.entity == e.entity;
    return sh::length(k.to - e.end) < kSameHook;
  });
  if (c == all.end()) {
    if (all.size() >= kMostCables) return true;  // one more is dropped
    c = all.emplace(all.end());
  }
  *c = {.entity = e.entity,
        .from = e.at,
        .to = e.end,
        .offset = e.way,
        .placed = sh::dot(e.way, e.way) > 0,
        .until = t + kHookCableS};
  return true;
}

void draw_hook_cables(FxState& s, int segment, const sh::Vec3f& me_at, int me_entity, double t,
                      FxFrame& out) {
  if (s.hook_cables.empty()) return;
  ge::core::Rng roll = ge::core::make_rng(s.seed++);
  int entity = kCableEntities;
  for (HookCable& c : s.hook_cables) {
    if (t > c.until) continue;
    const bool mine =
        me_entity > 0 && (c.entity == me_entity ||
                          (c.entity == 0 && (c.placed || sh::length(c.from - me_at) < kInHand)));
    if (mine && !c.placed) {
      c.offset = c.from - me_at;
      c.placed = true;
    }
    Chain chain;
    chain.modelindex = segment;
    chain.fit = chain.no_shadow = true;
    chain.pitch_up = s.models == nullptr || s.models->alias_pitch_up;
    place_chain(mine ? me_at + c.offset : c.from, c.to, chain, roll, entity, out.models);
  }
}

}  // namespace shooters_edge::client
