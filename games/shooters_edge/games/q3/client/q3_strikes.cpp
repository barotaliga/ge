// Quake III Arena's shots as strikes on a slime (q3_strikes.hpp).
//
// ge:summary Reads a scene's effects and lines into slime strikes, each with its own key
// ge:keywords q3_strikes strike_key rail bullet pellet lightning-bolt rocket grenade bfg kamikaze
// ge:skill shooter water
// ge:test tests/shooters_edge_q3_strikes_test.cpp
#include "shooters_edge/games/q3/client/q3_strikes.hpp"

#include <cstdint>

#include "bsp/map.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;
using ge::shooter::Vec3f;
using ge::water::Matter;

constexpr int32_t kFreshMs = 400;  // a rail's line and a blast older than this are over

// How hard a kind of shot meets the surface, and how wide.
struct Hit {
  Matter matter;
  double push, radius;
};
constexpr Hit kRail = {Matter::energy, 0.8, 0.12};
constexpr Hit kBolt = {Matter::energy, 0.5, 0.14};
constexpr Hit kRound = {Matter::metal, 0.12, 0.05};
constexpr Hit kPellet = {Matter::metal, 0.08, 0.04};
constexpr Hit kBlast = {Matter::energy, 1.5, 0.55};

LiquidStrike strike(const Hit& hit, const Vec3f& from, const Vec3f& to) {
  LiquidStrike s;
  s.matter = hit.matter;
  s.push = hit.push;
  s.radius = hit.radius;
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
  ge::bsp::to_engine(a, s.from);
  ge::bsp::to_engine(b, s.to);
  return s;
}

bool bursts_hard(int32_t weapon) {
  return weapon == gc::kQ3RocketLauncher || weapon == gc::kQ3GrenadeLauncher ||
         weapon == gc::kQ3Bfg || weapon == gc::kQ3ProxLauncher;
}

}  // namespace

void q3_strikes(const Q3Scene& scene, std::vector<LiquidStrike>& out) {
  const auto told_once = [&](LiquidStrike s, int32_t born_ms, uint64_t salt) {
    s.key = strike_key(born_ms / 1000.0, s.to, salt);
    out.push_back(s);
  };
  for (const Q3SceneEffect& e : scene.effects) {
    const int32_t age_ms = scene.time_ms - e.born_ms;
    if (age_ms < 0 || age_ms > kFreshMs) continue;
    if (e.kind == Q3EffectKind::rail) {
      told_once(strike(kRail, e.at, e.to), e.born_ms, 1);
    } else if (e.kind == Q3EffectKind::kamikaze ||
               (e.kind == Q3EffectKind::burst && bursts_hard(e.weapon))) {
      LiquidStrike s = strike(kBlast, e.at, e.at);
      s.blast = true;
      told_once(s, e.born_ms, 2);
    } else if (e.from_muzzle) {  // a bullet, into a wall or a body
      told_once(strike(kRound, e.to, e.at), e.born_ms, 3);
    }
  }
  uint64_t pellet = 16;
  for (const Q3SceneLine& l : scene.lines) {
    if (l.weapon == gc::kQ3Shotgun) {
      told_once(strike(kPellet, l.from, l.to), scene.time_ms, ++pellet);
    } else if (l.weapon == gc::kQ3LightningGun) {
      LiquidStrike s = strike(kBolt, l.from, l.to);
      s.held = uint64_t(uint32_t(l.owner)) + 1;
      out.push_back(s);
    }
  }
}

}  // namespace shooters_edge::client
