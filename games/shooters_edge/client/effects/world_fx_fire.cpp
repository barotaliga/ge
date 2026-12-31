// A FLAMETHROWER'S FIRE DRAWN (thrown_fire.hpp is where it is): each flame of the stream a
// lick of soft glow, laid afresh every frame where the stream has it, bright yellow at the nozzle,
// then orange, and dull red as it thins out; and the light of each jet on the walls near
// it. A burning body (`ge_burning`) throws a few flames off itself. The same in every look: the
// original had no such weapon to match.
//
// ge:summary A flamethrower's fire and a burning body drawn as glows, with their light
// ge:keywords world-fx flamethrower thrown-fire burning flame glow light ge_flame ge_burning
// ge:skill render shooter
#include <algorithm>
#include <cmath>

#include "core/prng.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_fx;

namespace {

constexpr double kLickShare = 0.55;  // a lick's size, of the flame's width
constexpr double kLickAside = 0.3;   // how far off the flame's middle it burns, of the same
constexpr double kNarrowU = 7;       // a flame in the throat is drawn no narrower
constexpr double kThinU = 30;        // wider than this a flame's light is spread thinner
constexpr double kPoolStep = 0.1;    // the pool's longest step, s
constexpr double kBornAt = 0.1, kStepShare = 0.55;  // fully shown for the one frame it lives
constexpr double kLightU = 260;                     // a jet's light reaches this far
constexpr double kLitFlameU = 40;  // flames narrower than this are the jet's bright part

struct Heat {
  float share;  // of its life
  float r, g, b;
  float bright;
};
// Linear colours of a flame through its life.
constexpr Heat kCooling[] = {{0.0f, 1.0f, 0.62f, 0.22f, 0.9f},
                             {0.25f, 1.0f, 0.36f, 0.05f, 0.8f},
                             {0.6f, 1.0f, 0.16f, 0.01f, 0.5f},
                             {1.0f, 0.6f, 0.05f, 0.0f, 0.1f}};

Heat heat_at(float share) {
  for (size_t i = 1; i < std::size(kCooling); ++i) {
    const Heat &a = kCooling[i - 1], &b = kCooling[i];
    if (share > b.share) continue;
    const float k = (share - a.share) / (b.share - a.share);
    return {share, a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k,
            a.bright + (b.bright - a.bright) * k};
  }
  return kCooling[std::size(kCooling) - 1];
}

ge::render::Particle glow(const double p[3], double size_m, const Heat& h) {
  ge::render::Particle q{};
  for (int k = 0; k < 3; ++k) q.p[k] = static_cast<float>(p[k]);
  q.size = static_cast<float>(size_m);
  q.tint[0] = h.r;
  q.tint[1] = h.g;
  q.tint[2] = h.b;
  q.kelvin = -h.bright;
  q.opacity = 1;
  q.glow = 1;
  return q;
}

}  // namespace

void take_flame_line(const FxScene& l, FxState& s, const Effect& e, double t) {
  tell_fire(s.thrown, e.entity, e.at, e.end, t, fire_holder(l));
}

void throw_burning(const double at[3], FxState& s, effects::Particles& births) {
  ge::core::Rng roll{s.seed++};
  for (int i = 0; i < 6; ++i) {
    double p[3];
    for (int k = 0; k < 3; ++k) p[k] = at[k] + (ge::core::next(roll) - 0.5) * (k == 1 ? 1.1 : 0.7);
    ge::render::Particle q = glow(p, 0.35 + 0.3 * ge::core::next(roll), heat_at(0.3f));
    q.v[1] = static_cast<float>(0.8 + ge::core::next(roll));
    q.life = 0.35f;
    q.cool_s = 0.2f;
    births.push_back(q);
  }
}

FireHolder fire_holder(const FxScene& l) {
  return [&l](int holder, sh::Vec3f& at) {
    if (holder == l.own) {
      constexpr double u = 1 / ge::bsp::kUnitM;
      at = {static_cast<float>(l.pose.eye.x * u), static_cast<float>(l.pose.eye.z * u),
            static_cast<float>(l.pose.eye.y * u)};
      return true;
    }
    for (const Body& b : l.bodies)
      if (b.entity == holder && b.alive) {
        at = b.origin;
        return true;
      }
    return false;
  };
}

void step_fx_fire(const FxScene& l, FxState& s, double t, double dt, FxFrame& out) {
  if (s.thrown.nozzles.empty() && s.thrown.stream.jets.empty() && s.thrown.burning.empty()) return;
  const sh::Hull* world = l.map != nullptr && !l.map->bsp.world.models.empty()
                              ? &l.map->bsp.world.models[0].hulls[0]
                              : nullptr;
  step_fire(s.thrown, world, t, fire_holder(l));
  constexpr double u = 1 / ge::bsp::kUnitM;
  hum_fire(s.thrown,
           {static_cast<float>(l.pose.eye.x * u), static_cast<float>(l.pose.eye.z * u),
            static_cast<float>(l.pose.eye.y * u)},
           t, drawn_sounds());
  const auto life = static_cast<float>(std::clamp(dt, 0.001, kPoolStep) / kStepShare);
  for (const sh::FlameJet& jet : s.thrown.stream.jets) {
    double mid[3] = {0, 0, 0};
    int lit = 0;
    for (const sh::Flame& f : jet.flames) {
      const float width = sh::flame_width(jet.law, f);
      double p[3];
      put(engine_point(f.at), p);
      // Each flame burns as one lick off its middle, always the same one, so the fire has tongues
      // that go with it.
      ge::core::Rng roll{static_cast<uint32_t>(std::llround(f.lit * 1e4)) * 2654435761u};
      double lick[3];
      for (double& x : lick) x = (ge::core::next(roll) - 0.5) * 2 * kLickAside * double(width);
      for (int k = 0; k < 3; ++k) p[k] += lick[k] * ge::bsp::kUnitM;
      const double wide =
          std::max(double(width) * (kLickShare + 0.3 * ge::core::next(roll)), kNarrowU);
      Heat h = heat_at(sh::flame_age(f) / sh::flame_life(jet.law, f.force));
      h.bright *= static_cast<float>(std::min(1.0, kThinU / wide));
      ge::render::Particle q = glow(p, wide * ge::bsp::kUnitM, h);
      q.life = life;
      q.age = life * static_cast<float>(kBornAt);
      out.births.push_back(q);
      if (width > kLitFlameU) continue;
      for (int k = 0; k < 3; ++k) mid[k] += p[k];
      ++lit;
    }
    if (lit == 0) continue;
    effects::Light light;
    for (int k = 0; k < 3; ++k) light.pos[k] = mid[k] / lit;
    light.radius = kLightU * ge::bsp::kUnitM;
    light.colour[0] = 1;
    light.colour[1] = 0.55;
    light.colour[2] = 0.2;
    light.casts = true;
    out.lights.push_back(light);
  }
}

}  // namespace shooters_edge::client
