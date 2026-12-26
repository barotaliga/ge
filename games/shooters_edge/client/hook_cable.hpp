// THE GRAPPLE'S CABLE, one for every game whose players throw a hook (Quake II's capture the flag,
// and classic remix's `cr_grapple` in the others): a server tells where a cable runs ten times a
// second, from the hand to the hook, and it is drawn until a fifth of a second after the last
// telling as a chain of links (client/chain.hpp), each at a new roll every frame. The player's own
// starts at him as he is drawn, not where the server last had him.
//
// A server that names whose cable it is keys it by him; one that does not (a named trail on the
// QuakeWorld wire) has it known by its hook: a cable whose far end lies near the last one's is the
// same, retold, and one that starts at the player is his own. Where the hand is off the holder's
// origin is told, or taken as it stands when the player's own is first drawn.
//
// ge:summary The grapple's cable drawn as links in every game: taken from the server, kept, placed
// ge:keywords grapple cable hook hook-cable te_grapple_cable take_hook_cable draw_hook_cables
// ge:keywords cr_grapple segment links chain
// ge:skill shooter render
// ge:test tests/shooters_edge_hook_cable_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooter/pmove.hpp"

namespace shooters_edge::client {

struct FxState;
struct FxFrame;
struct Effect;

inline constexpr std::string_view kHookCable = "te_grapple_cable";
inline constexpr double kHookCableS = 0.2;  // s a telling holds

struct HookCable {
  int entity = 0;                // whose, 0 not told
  ge::shooter::Vec3f from, to;   // map units: the hand, the hook
  ge::shooter::Vec3f offset;     // the hand off his origin, for the player's own
  bool placed = false;           // `offset` is known
  double until = 0;              // the picture's clock
};

// Keeps the cable `e` tells of; false when it is another effect.
bool take_hook_cable(FxState& s, const Effect& e, double t);

// The cables that hold at `t` placed as links of model `segment`. `me_at` is the player's own
// origin as drawn and `me_entity` his number (0: no player's view).
void draw_hook_cables(FxState& s, int segment, const ge::shooter::Vec3f& me_at, int me_entity,
                      double t, FxFrame& out);

}  // namespace shooters_edge::client
