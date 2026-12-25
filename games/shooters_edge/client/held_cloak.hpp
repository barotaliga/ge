// THE HELD WEAPON OF A PLAYER NOBODY SEES: while his own ring, cloak or invisibility lasts, the
// weapon in the hand and the hands themselves are clear glass (render/viewmodel.hpp's
// `HeldDraw::cloak`), whichever weapon it is, ours or the game's own.
//
// - WHO IS UNSEEN, and for how long yet: a map played here from the player's status (its `cloak`
//   seconds); a joined server's or a recording's Quake player from the items he was sent, the
//   seconds counted from the moment it was seen taken (kCloakLasts; one already worn when first
//   seen says nothing of its end); the third family's from `DemoState::cloak_left_s`. Quake II has
//   no such power.
// - THE TIMES are viewmodel/cloak.hpp's: it sweeps on, falters over the last seconds and sweeps
//   back. A player newly watched, a recording jumped or a match just joined shows it as it stands.
// - THE CLASSIC LOOK draws what the game first drew: Quake's player holds nothing on the screen
//   while he wears the ring, in either renderer; the third family draws its own.
// - `r_viewmodel_cloak` 0: the weapon stays solid.
//
// ge:summary The held weapon turned to glass while the player is unseen: who is, how long, the look
// ge:keywords held-cloak ring invisibility unseen cloak r_viewmodel_cloak see-through-weapon glass
// ge:keywords cloak_hand cloak_of cloak-lasts invisible ring see-through held-weapon glass
// ge:skill shooter held-weapons
// ge:test tests/shooters_edge_held_cloak_test.cpp
#pragma once

#include "shooters_edge/view/hand.hpp"
#include "viewmodel/cloak.hpp"

namespace shooters_edge::client {

struct DemoState;

// Quake's ring and the third family's invisibility each last this long, s.
inline constexpr double kCloakLasts = 30;

struct CloakSeen {
  bool on = false;
  double left_s = -1;  // seconds left of it (below 0: not known)
};

struct HeldCloak {
  ge::viewmodel::Cloak now;
  int player = -1;    // whose hand it was last step (-1: none yet)
  double at = 0;      // and when, s
  bool worn = false;  // the ring was worn last step,
  double from = -1;   // and when it was seen taken, s (-1: it was not)
};

// What a joined server or a recording says of the player looked through at `t` s. Read before
// `cloak_hand` steps `c`.
CloakSeen cloak_of(const DemoState& s, HeldCloak& c, double t);

// `player`'s hand `f` at `t` s, `dt` since the last. `quake`: a Quake game's own rules of what the
// classic look shows.
void cloak_hand(HeldCloak& c, const CloakSeen& seen, int player, bool quake,
                const view::ViewSettings& settings, double t, double dt, view::HandFrame& f);

}  // namespace shooters_edge::client
