// The strikes of a frame's effects (acid_strikes.hpp).
//
// ge:summary FxFrame's blows, beams and liquid hits turned into strikes
// ge:keywords acid_strikes strike blast bolt rail round
// ge:skill shooter water
// ge:test tests/shooters_edge_acid_strikes_test.cpp
#include "shooters_edge/client/effects/acid_strikes.hpp"

#include <algorithm>

#include "shooters_edge/client/effects/world_fx.hpp"

namespace shooters_edge::client {

namespace {

using ge::water::Matter;

constexpr double kFreshS = 0.4;  // a rail's line and a blast older than this are over
constexpr double kBlastPush = 1.5, kBlastM = 0.55;
constexpr double kRailPush = 0.8, kRailM = 0.12;
constexpr double kBoltPush = 0.5, kBoltM = 0.14;
constexpr double kRoundPush = 0.12, kRoundM = 0.05;
constexpr double kRoundLine = 0.3;  // m either side of where a round went in

}  // namespace

void acid_strikes(const FxFrame& fx, double t_s, std::vector<LiquidStrike>& out) {
  out.clear();
  for (const BodyBlow& b : fx.blows) {
    if (!b.blast() || t_s - b.t > kFreshS || b.t > t_s) continue;
    LiquidStrike s;
    s.blast = true;
    s.matter = Matter::energy;
    s.push = kBlastPush;
    s.radius = kBlastM;
    std::copy(b.at, b.at + 3, s.from);
    std::copy(b.at, b.at + 3, s.to);
    s.key = strike_key(b.t, b.at);
    out.push_back(s);
  }
  for (const HeldBeam& b : fx.beams) {
    // The drawn extras of a shot (a rail's spiral, an arc across the prongs), and a fixture of the
    // map: a laser.
    if (b.across || b.laser || b.trail_radius_m > 0) continue;
    const bool once = b.q2_trail;
    if (once && (t_s - b.shot.born_s > kFreshS || b.shot.born_s > t_s)) continue;
    if (!once && b.shot.end_s >= 0) continue;  // let go, fading
    LiquidStrike s;
    s.matter = Matter::energy;
    s.push = once ? kRailPush : kBoltPush;
    s.radius = once ? kRailM : kBoltM;
    std::copy(b.shot.from, b.shot.from + 3, s.from);
    std::copy(b.shot.to, b.shot.to + 3, s.to);
    if (once)
      s.key = strike_key(b.shot.born_s, b.shot.to);
    else
      s.held = uint64_t(uint32_t(b.entity)) + 1;
    out.push_back(s);
  }
  // The modern look's rail: a line laid in the frame it was fired in.
  static const ge::render::StrandLook* const kRail = ge::render::strand_look("strand.rail");
  for (const TrailLine& r : fx.trail_lines) {
    if (r.look != kRail) continue;
    LiquidStrike s;
    s.matter = Matter::energy;
    s.push = kRailPush;
    s.radius = kRailM;
    std::copy(r.from, r.from + 3, s.from);
    std::copy(r.to, r.to + 3, s.to);
    s.key = strike_key(t_s, r.to);
    out.push_back(s);
  }
  uint64_t n = 0;
  for (const LiquidHit& h : fx.liquid_hits) {
    if (!h.slime) continue;
    LiquidStrike s;
    s.push = kRoundPush;
    s.radius = kRoundM;
    std::copy(h.at, h.at + 3, s.from);
    std::copy(h.at, h.at + 3, s.to);
    s.from[1] += kRoundLine;
    s.to[1] -= kRoundLine;
    s.key = strike_key(t_s, h.at, ++n);
    out.push_back(s);
  }
}

}  // namespace shooters_edge::client
