// The fire of rtcw_fire.hpp: its numbers, and its nozzles handed to the shared stream.
//
// ge:summary The numbers of a campaign's and a match's fire, and nozzles fed to the shared stream
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_fire flamethrower fire jet nozzle flame-law
// ge:skill shooter render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"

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

// The two games' streams, as measured. Each burns until it would have gone so far unslowed.
constexpr sh::FlameLaw kCampaign{.launch = 950,
                                 .launch_weak = 0.3f,
                                 .drag = 950,
                                 .push = 0.5f,
                                 .push_cone = 0.01f,
                                 .life = 1300.0f / 950,
                                 .gap = 4,
                                 .most = 30,
                                 .widest = 140,
                                 .widest_weak = 0.3f,
                                 .throat = 230,
                                 .swell = 0.6f,
                                 .wall_most = 20};
constexpr sh::FlameLaw kMatch{.launch = 1200,
                              .launch_weak = 0.5f,
                              .drag = 2400,
                              .drag_after = 0.02f,
                              .life = 2550.0f / 1200,
                              .gap = 4,
                              .most = 50,
                              .widest = 140,
                              .widest_weak = 0,
                              .throat = 130,
                              .swell = 0.3f,
                              .turn = 2};

// Which flames of a jet join, and how many pictures the eye may stand in a frame.
struct Gathering {
  ge::particles::FireJoin join;
  float cover_most;
  float crowd;
};
constexpr Gathering kCampaignGathers{
    {.reach = 0.2f, .young = 0.2f, .size_gap = 40, .born_gap_s = 0.05f, .cosine = 0.999f}, 3, 2};
constexpr Gathering kMatchGathers{
    {.reach = 0.35f, .young = 0.1f, .size_gap = 40, .born_gap_s = 0.1f, .cosine = 0.99f}, 9, 0};

}  // namespace

ge::particles::FireLook rtcw_fire_look(const RtcwFire& fire, const sh::FlameJet& jet,
                                       bool classic) {
  constexpr float kNever = 1e9f;
  const float young = rtcw_flame_young(jet.law);
  const Gathering& gathers = fire.laws.single ? kCampaignGathers : kMatchGathers;
  ge::particles::FireLook look{
      .pilot_s = young / 3,
      .pilot_width = 1,
      .jet_s = young * 1.3f,
      .jet_width = 0.5f,
      .jet_most = jet.law.widest / 4 * sh::weakened(jet.law.widest_weak, jet.told.force),
      .jet_rise = 0.2f,
      .jet_fall = 0.05f,
      .billow_s = young / 5,
      .film_s = jet.law.life,
      .billow_least = 12,
      .billow_ratio = 1.481f,
      .cover = 0.6f,
      .cover_most = gathers.cover_most,
      .near_fade = 0,
      .crowd = gathers.crowd,
      .crowd_size = 30,
      .crowd_line = 0.1f,
      .join = gathers.join};
  if (classic) look.let_go_s = 0;
  if (rtcw_is_pilot(fire, jet)) {  // the blue cone alone
    look.pilot_width = 2;
    look.jet_s = 0;
    look.billow_s = kNever;
    look.join.reach = 0;
  }
  return look;
}

RtcwFireLaws rtcw_fire_laws(RtcwRelease release) {
  if (release == RtcwRelease::kSingle)
    return {.single = true,
            .gun = kCampaign,
            .pilot = pilot_of(kCampaign, 0.5f, 1, 300),
            .meets_water = false};
  return {.single = false,
          .gun = kMatch,
          .pilot = pilot_of(kMatch, 0.1f, 4.5f, 0),
          .meets_water = true};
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
