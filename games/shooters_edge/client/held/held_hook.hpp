// OUR GRAPPLE IN THE HAND, in every game whose players throw a hook. Under Quake II's capture the
// flag it is a weapon of its own; elsewhere (classic remix's `cr_grapple`) a key throws the hook
// whatever is held. Either way ours is drawn in the hand while the player's own hook is out, empty,
// its reel turning, and for the moment it takes to catch the hook as it comes back. A shot of the
// game's weapon meanwhile puts that weapon back in the picture for the rest of the throw.
//
// THE PLAYER'S OWN HOOK is out while a cable of his is told (hook_cable.hpp), or a hook he is named
// for flies (Quake III Arena), and stays out while a hook lies where his last did: a cable is not
// told once he hangs by it.
//
// ge:summary Our grapple in the hand while the player's own hook is out, and its catch
// ge:keywords held-grapple watch_hook held-hook hook-out reel off-hand-hook cr_grapple cr_items
// ge:skill held-weapons shooter
// ge:test tests/shooters_edge_hook_cable_test.cpp
#pragma once

#include "shooter/pmove.hpp"

namespace shooters_edge::client {

struct FxState;

struct HeldHook {
  int place = -1;         // our grapple's place in the held set (-1: none is held in this game)
  bool out = false;       // his hook is out
  double runs = 0;        // how its reel turns: 1 paying out, 0 still, -1 winding him in
  bool gun = false;       // he fired the game's weapon since it was thrown
  double until = 0;       // the picture's clock: the catch is over
  double seen = 0;        // ... and when `off` was measured
  float off = 0;          // units from him to it
  ge::shooter::Vec3f at;  // where it was last seen
};

// `h` brought to time `t` by the hooks and the cables of `fx`'s last step (step_fx).
void watch_hook(HeldHook& h, const FxState& fx, double t);

// The grapple is what the hand shows at `t`.
inline bool shows_hook(const HeldHook& h, double t) {
  return h.place >= 0 && !h.gun && (h.out || t < h.until);
}

}  // namespace shooters_edge::client
