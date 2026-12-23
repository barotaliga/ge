// The fire of rtcw_fire.hpp: its numbers, and its nozzles handed to the shared stream.
//
// ge:summary The numbers of a campaign's and a match's fire, and nozzles fed to the shared stream
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_fire flamethrower fire jet nozzle flame-law
// ge:skill shooter render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_fire.hpp"

#include <algorithm>

#include "gen3/figure.hpp"

namespace ge::classic {

namespace {

namespace sh = ge::shooter;
using V3 = std::array<float, 3>;

sh::Vec3f vec(const V3& v) { return {v[0], v[1], v[2]}; }
V3 three(sh::Vec3f v) { return {v.x, v.y, v.z}; }

// A law of what `gun` says, that is over once a flame is `share` of the gun's young age. It leaves
// at `pace` of the gun's speed, twice as dense.
sh::FlameLaw pilot_of(const sh::FlameLaw& gun, float share, float pace, float rise) {
  sh::FlameLaw law = gun;
  law.launch *= pace;
  law.life = rtcw_flame_young(gun) * share;
  law.throat = law.life * law.launch;
  law.widest = gun.widest / gun.life * law.life;
  law.gap = gun.gap / 2 * pace;
  law.rise = rise;
  return law;
}

RtcwFireLaws campaign_fire() {
  RtcwFireLaws laws;
  sh::FlameLaw& gun = laws.gun;
  gun.launch = gun.drag = 950;
  gun.launch_weak = gun.widest_weak = 0.3f;
  gun.push = 0.5f;
  gun.push_cone = 0.01f;
  gun.life = 1300 / gun.launch;
  gun.gap = 4;
  gun.most = 30;
  gun.widest = 140;
  gun.throat = 230;
  gun.swell = 0.6f;
  gun.wall_most = 20;
  laws.pilot = pilot_of(gun, 0.5f, 1, 300);
  return laws;
}

RtcwFireLaws match_fire() {
  RtcwFireLaws laws;
  laws.single = false;
  laws.meets_water = true;
  sh::FlameLaw& gun = laws.gun;
  gun.launch = 1200;
  gun.launch_weak = 0.5f;
  gun.drag = 2400;
  gun.drag_after = 0.02f;
  gun.life = 2550 / gun.launch;
  gun.gap = 4;
  gun.most = 50;
  gun.widest = 140;
  gun.widest_weak = 0;
  gun.throat = 130;
  gun.swell = 0.3f;
  gun.turn = 2;
  laws.pilot = pilot_of(gun, 0.1f, 4.5f, 0);
  return laws;
}

}  // namespace

RtcwFireLaws rtcw_fire_laws(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? campaign_fire() : match_fire();
}

void rtcw_fire_step(RtcwFire& fire, std::span<const RtcwNozzle> nozzles, int32_t now_ms,
                    const RtcwFlameSweep& sweep) {
  const double now = now_ms / 1000.0;
  if (now < fire.now) sh::clear_flames(fire);
  for (const RtcwNozzle& n : nozzles) {
    if (sweep(n.at, n.at, n.entity).stuck) continue;  // its mouth is in a wall
    sh::feed_flames(fire,
                    {.holder = n.entity,
                     .law = n.burns ? fire.laws.gun : fire.laws.pilot,
                     .at = vec(n.at),
                     .way = vec(n.way),
                     .look = vec(n.facing),
                     .force = n.force},
                    now);
  }
  sh::step_flames(fire, now, [&](int32_t holder, sh::Vec3f from, sh::Vec3f to, float) {
    const RtcwFlameMet met = sweep(three(from), three(to), holder);
    if (met.sky || (met.stuck && fire.laws.single)) return sh::FlameHit{};
    return sh::FlameHit{.share = met.part, .normal = vec(met.normal), .solid = met.stuck};
  });
  // A pilot flame goes out as the fire starts.
  std::erase_if(fire.jets,
                [&fire](const sh::FlameJet& j) { return !j.open && rtcw_is_pilot(fire, j); });
}

RtcwBreath rtcw_zombie_breath(const RtcwEntityState& zombie, int32_t now_ms) {
  constexpr int32_t kBurnsWithin = 1, kBreathesOut = 0x10000, kTakesIn = 500;
  constexpr int32_t kEvery = 1000, kBurst = 200;
  if (zombie.frame != kBurnsWithin) return {};
  if (zombie.time >= now_ms) {
    const bool burst = (now_ms + zombie.number * 100) % kEvery <= kBurst;
    return {.burns = burst, .force = burst ? 0.4f : 0.1f};
  }
  const bool out =
      (zombie.flags & kBreathesOut) != 0 && now_ms - zombie.effect_times[2] >= kTakesIn;
  return out ? RtcwBreath{.burns = true, .force = 0.3f} : RtcwBreath{};
}

bool rtcw_level_fire(const RtcwEntityState& told, const std::array<float, 3>& angles,
                     RtcwNozzle& out) {
  const bool trap = told.type == kRtcwTypeFireTrap;
  if (trap && (told.flags & kRtcwFlagBurns) == 0) return false;
  out = {.entity = told.number, .burns = true, .force = trap ? 0.6f : 1.0f};
  std::copy_n(trap ? told.origin : told.pos.base, 3, out.at.begin());
  // An emitter hung on a tag is told its turns in the tag's own order.
  const float(&set)[3] = told.apos.base;
  const V3 turned = trap ? V3{set[0], set[1], set[2]} : V3{angles[1], angles[0], angles[2]};
  out.way = out.facing = ge::gen3::figure_axes(turned.data())[0];
  return true;
}

}  // namespace ge::classic
