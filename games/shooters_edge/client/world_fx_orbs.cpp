// THE ENERGY BALLS (client/world_fx.hpp's `missile_orb`, `monster_orb`, `fly_orb`): what a plasma
// gun, a blaster, a great cannon or a creature throws, drawn as the engine's balls of light
// (render/orb.hpp) in place of the game's sprite or model while the trails' switch is on (r_trails,
// r_missiles for a creature's). The light each throws on the world stays the caller's; the strand
// behind it is world_fx_trails.cpp's.
//
// A ball is as old as the frames it has been seen: it grows out of the barrel by its age, so its
// first frame, whose way nobody knows yet, draws nothing.
//
// ge:summary Energy balls in flight: which look and tint each game's glowing shot flies as
// ge:keywords orb energy-ball plasma blaster hyperblaster bfg scrag vore enforcer laser missile_orb
// ge:keywords monster_orb fly_orb r_trails r_missiles
// ge:skill render shooter
// ge:test tests/shooters_edge_trails_test.cpp
#include <algorithm>

#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_fx_internal.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;

namespace {

constexpr uint32_t kVoidBall = 0xa030ff;

}  // namespace

ShotOrb missile_orb(const Missile& m) {
  static const gr::OrbLook* const kPlasma = gr::orb_look("orb.plasma");
  static const gr::OrbLook* const kBolt = gr::orb_look("orb.bolt");
  static const gr::OrbLook* const kCannon = gr::orb_look("orb.cannon");
  if (m.bfg) return {kCannon, 0};
  if (m.plasma) return {kPlasma, 0};
  // A bolt, or a shot its game marks by its bits alone and gives a bolt's colour.
  if (m.bolt || (m.q2_mark != 0 && m.tint != 0)) return {kBolt, m.tint};
  return {};
}

ShotOrb monster_orb(effects::MonsterShot kind) {
  static const gr::OrbLook* const kSpit = gr::orb_look("orb.spit");
  static const gr::OrbLook* const kBolt = gr::orb_look("orb.bolt");
  static const gr::OrbLook* const kPlasma = gr::orb_look("orb.plasma");
  switch (kind) {
    case effects::MonsterShot::acid:
      return {kSpit, 0};
    case effects::MonsterShot::laser:
      return {kBolt, 0};
    case effects::MonsterShot::void_ball:
      return {kPlasma, kVoidBall};
    default:
      return {};
  }
}

void fly_orb(FxState& s, FxFrame& out, int entity, const ShotOrb& shot, const double at[3],
             const double way[3], double t) {
  auto [it, fresh] = s.orbs.try_emplace(entity, FxState::OrbSeen{t, t});
  it->second.seen = t;
  std::erase_if(out.models, [entity](const Placed& p) { return p.entity == entity; });
  if (fresh || (way[0] == 0 && way[1] == 0 && way[2] == 0)) return;
  gr::Orb o;
  for (int k = 0; k < 3; ++k) {
    o.at[k] = at[k];
    o.way[k] = float(way[k]);
  }
  o.age_s = float(t - it->second.born);
  o.look = shot.look;
  o.tint = shot.tint;
  o.seed = uint32_t(entity) * 2654435761u + uint32_t(it->second.born * 1000);
  out.orbs.push_back(o);
}

}  // namespace shooters_edge::client
