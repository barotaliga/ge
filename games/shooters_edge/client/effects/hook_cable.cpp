// The grapple's cable (hook_cable.hpp).
//
// ge:summary The grapple's cable: its keeping by holder or by hook, and its links placed
// ge:keywords grapple cable hook hook-cable take_hook_cable draw_hook_cables links
// ge:skill shooter render
// ge:test tests/shooters_edge_hook_cable_test.cpp
#include "shooters_edge/client/effects/hook_cable.hpp"

#include <algorithm>

#include "core/prng.hpp"
#include "shooters_edge/client/effects/chain.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

constexpr size_t kMostCables = 128;
constexpr int kCableEntities = -(1 << 24);  // the links' numbers, down from here
// Map units between two tellings' hooks that are still one's: a tenth of a second of its flight,
// and what a door it rides may add.
constexpr float kSameHook = 100;
// One this near may be his a few slow frames on: his chain then waits for the next telling.
constexpr float kMaybeHook = 400;
// A cable no one is named for starts at the player when it starts this near him: the hand's
// reach and what he moved since it was told.
constexpr float kInHand = 80;
// A link's model reaches this far each way from its middle.
constexpr float kHalfLink = 16;

// Our hook's ring behind its origin, units (content/models/shots: `shot_hook`).
constexpr float kOwnRing = 9;

bool is_own(const HookCable& c, const sh::Vec3f& me_at, int me_entity) {
  return me_entity > 0 && (c.entity == me_entity ||
                           (c.entity == 0 && (c.placed || sh::length(c.from - me_at) < kInHand)));
}

// Our chain lasts as long as its hook is seen: between two tellings, and while he hangs so near it
// that none are told; and it goes with it.
void follow_hook(const FxState& s, HookCable& c, int me_entity, double t) {
  float nearest = kMaybeHook;
  for (const HookSeen& k : s.hooks) {
    if (k.owner > 0 && k.owner != me_entity) continue;
    const float off = sh::length(k.at - c.to);
    nearest = std::min(nearest, off);
    if (off < kSameHook || k.owner == me_entity) {
      c.to = k.at;
      c.until = t + kHookCableS;
      c.followed = true;
      return;
    }
  }
  if (c.followed && nearest >= kMaybeHook) c.until = t - 1;
}

// One cable's links from the gun (or the hand) at `from` to its hook at `to`.
void lay_links(const FxState& s, int segment, sh::Vec3f from, sh::Vec3f to, ge::core::Rng& roll,
               int& entity, std::vector<Placed>& into) {
  const bool ours = s.on.own_things;
  if (const float long_u = sh::length(to - from); ours && long_u > kOwnRing + 1)
    to = to - (to - from) * (kOwnRing / long_u);
  // Ours has one length: with the hook at the gun's mouth a piece would stand out past them.
  if (ours && sh::length(to - from) < static_cast<float>(kChainStep)) return;
  if (const float long_u = sh::length(to - from); long_u > kHalfLink) {
    // The first link's near end at the gun, not its middle, and the last one's at the hook.
    const sh::Vec3f half = (to - from) * (kHalfLink / long_u);
    from = from + half;
    to = to + half;
  }
  Chain chain;
  chain.modelindex = segment;
  chain.fit = chain.no_shadow = true;
  chain.still = ours;
  chain.pitch_up = s.models == nullptr || s.models->alias_pitch_up;
  place_chain(from, to, chain, roll, entity, into);
}

}  // namespace

const HookCable* own_hook_cable(const FxState& s, const sh::Vec3f& me_at, int me_entity, double t) {
  for (const HookCable& c : s.hook_cables)
    if (t <= c.until && is_own(c, me_at, me_entity)) return &c;
  return nullptr;
}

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
  s.own_laid = {};
  if (s.hook_cables.empty()) return;
  ge::core::Rng roll = ge::core::make_rng(s.seed++);
  int entity = kCableEntities;
  const bool ours = s.on.own_things;
  for (HookCable& c : s.hook_cables) {
    const bool mine = is_own(c, me_at, me_entity);
    if (mine && ours) follow_hook(s, c, me_entity, t);
    if (t > c.until) continue;
    if (mine && !c.placed) {
      c.offset = c.from - me_at;
      c.placed = true;
    }
    sh::Vec3f from = mine ? me_at + c.offset : c.from;
    if (mine && s.gun_end.drawn) from = s.gun_end.at;
    FxState::OwnLaid laid{
        .segment = segment, .to = c.to, .roll = roll, .entity = entity, .first = out.models.size()};
    lay_links(s, segment, from, c.to, roll, entity, out.models);
    laid.count = out.models.size() - laid.first;
    if (mine) s.own_laid = laid;
  }
}

void lay_own_cable_again(FxState& s, std::vector<Placed>& models) {
  FxState::OwnLaid laid = s.own_laid;
  if (laid.count == 0 || !s.gun_end.drawn || laid.first + laid.count > models.size()) return;
  std::vector<Placed> links;
  lay_links(s, laid.segment, s.gun_end.at, laid.to, laid.roll, laid.entity, links);
  const size_t both = std::min(links.size(), laid.count);
  const auto at = models.begin() + static_cast<std::ptrdiff_t>(laid.first);
  std::copy_n(links.begin(), both, at);
  if (links.size() < laid.count)
    models.erase(at + static_cast<std::ptrdiff_t>(both),
                 at + static_cast<std::ptrdiff_t>(laid.count));
  else
    models.insert(models.end(), links.begin() + static_cast<std::ptrdiff_t>(both), links.end());
  s.own_laid = {};
}

}  // namespace shooters_edge::client
