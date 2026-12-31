// A CHAIN of one model along a line, as the classic games lay it: Quake's bolts (the lightning
// gun's, the big monster's, the boss's) and Quake II's cables (a parasite's drain, a medic's line,
// the grapple). A link every kChainStep units, as many as the length over it rounded up, each
// turned along the line at a fresh roll every frame (world_fx.hpp's `place_chain` places them).
// Loose (Quake's bolts) each link starts kChainStep after the last, the last one overshooting the
// end; fitted (Quake II's cables) the first starts at the start and the last kChainStep short of
// the end, the rest spread evenly between (one alone at the start).
//
// ge:summary A chain of one model along a line: links every 30 units, loose or fitted to the end
// ge:keywords chain bolt cable segment lightning-bolt chain_links chain_share place_chain
// ge:skill shooter render
// ge:test tests/shooters_edge_q2_model_fx_test.cpp
#pragma once

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

inline constexpr double kChainStep = 30;
struct Chain {
  int modelindex = 0;
  bool fit = false;
  bool no_shadow = false;
  bool still = false;  // no link rolls: a forged chain's, which lie one in the next
  bool pitch_up =
      true;  // a positive pitch tips the link's far end up (WorldModels::alias_pitch_up)
};
inline int chain_links(double length) {
  return length > 0 ? static_cast<int>(std::ceil(length / kChainStep)) : 0;
}
// Where link `i` of `n` starts, as a share of the way along `length` units.
// A `still` chain's lie a whole step apart from its start; only the last overlaps, to end where the
// chain does.
inline double chain_share(int i, int n, double length, bool fit, bool still = false) {
  if (length <= 0) return 0;
  if (still) return std::clamp(i * kChainStep, 0.0, std::max(length - kChainStep, 0.0)) / length;
  if (!fit) return i * kChainStep / length;
  return n < 2 ? 0 : (length - kChainStep) * i / (n - 1) / length;
}

}  // namespace shooters_edge::client
