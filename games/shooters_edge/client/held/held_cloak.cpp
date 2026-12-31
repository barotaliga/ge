// The held weapon as glass while the player is unseen (held_cloak.hpp).
//
// ge:summary Steps the held weapon's glass: the ring seen taken, the jumps, the classic look
// ge:keywords held-cloak ring invisibility cloak_hand cloak_of step_cloak demo-jump
// ge:skill shooter held-weapons
// ge:test tests/shooters_edge_held_cloak_test.cpp
#include "shooters_edge/client/held/held_cloak.hpp"

#include <cmath>
#include <cstdint>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

namespace {

constexpr int32_t kRingItem = 524288;  // the ring in Quake's items word
// A step of the clock further than this from the one asked for, s, is a jump.
constexpr double kJumpS = 0.5;

bool jumped(const HeldCloak& c, int player, double t) {
  return c.player != player || t < c.at || t - c.at > kJumpS;
}

}  // namespace

CloakSeen cloak_of(const DemoState& s, HeldCloak& c, double t) {
  if (third_generation(s.format)) return {.on = s.cloak_left_s >= 0, .left_s = s.cloak_left_s};
  if (s.format == DemoFormat::q2) return {};
  const bool on = (s.stats[kStatItems] & kRingItem) != 0 && s.stats[kStatHealth] > 0;
  if (!on || jumped(c, s.player, t))
    c.from = -1;
  else if (!c.worn)
    c.from = t;
  c.worn = on;
  const double left = c.from >= 0 ? kCloakLasts - (t - c.from) : -1;
  return {.on = on, .left_s = left};
}

void cloak_hand(HeldCloak& c, const CloakSeen& seen, int player, bool quake,
                const view::ViewSettings& settings, double t, double dt, view::HandFrame& f) {
  const bool on = seen.on && settings.cloak && !settings.classic;
  const bool fresh = jumped(c, player, t);
  c.player = player;
  c.at = t;
  ge::viewmodel::step_cloak(c.now, on, seen.left_s, dt);
  if (fresh) c.now.share = on ? 1.0f : 0.0f;
  f.cloak = c.now.share;
  f.cloak_falter = c.now.falter;
  if (settings.classic && quake && seen.on) f.drawn = false;
}

}  // namespace shooters_edge::client
