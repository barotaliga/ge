// The client's own throw of a flamethrower's fire (thrown_fire.hpp).
//
// ge:summary A flamethrower's fire thrown by the client from the nozzles the rules tell
// ge:keywords thrown-fire flamethrower nozzle tell_fire step_fire
// ge:skill shooter render
// ge:test tests/shooters_edge_q1_flamethrower_test.cpp
#include "shooters_edge/client/thrown_fire.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>

#include "shooter/trace.hpp"
#include "shooters_edge/profiles/arsenal.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

// Two lines with no entity are one nozzle's when it can have gone from the one to the other.
constexpr float kSameNozzleU = 120;
constexpr float kSameBodyU = 80;  // the same of a burning body

constexpr const char* kFireSound = "ambience/fire1.wav";
constexpr uint32_t kJetHums = 1, kBodyHums = 2;
constexpr float kJetVolume = 0.8f, kBodyVolume = 0.6f, kFireAttenuation = 1.5f;
constexpr float kFullJet = 12;     // flames in a jet at its loudest
constexpr double kCatchesS = 0.4;  // a body's fire is this long in taking hold

sh::FlameLaw picture_law(float reach) {
  sh::FlameLaw law =
      sh::flame_law(reach, profiles::kFlamethrower.life, profiles::kFlamethrower.spread * reach);
  law.gap = kPictureGapU;
  return law;
}

}  // namespace

void tell_fire(ThrownFire& f, int entity, sh::Vec3f from, sh::Vec3f to, double t,
               const FireHolder& holder) {
  FireNozzle* n = nullptr;
  for (FireNozzle& have : f.nozzles)
    if (entity > 0 ? have.holder == entity
                   : have.holder < 0 && sh::length(have.at - from) < kSameNozzleU)
      n = &have;
  if (n == nullptr) {
    n = &f.nozzles.emplace_back();
    n->holder = entity > 0 ? entity : --f.unnamed;
  }
  n->at = from;
  n->way = to - from;
  n->reach = sh::normalize(n->way);
  n->told_s = t;
  n->known = n->holder > 0 && holder && holder(n->holder, n->stood);
}

void step_fire(ThrownFire& f, const sh::Hull* world, double t, const FireHolder& holder) {
  std::erase_if(f.nozzles, [&](const FireNozzle& n) {
    return t - n.told_s > kNozzleHeldS || t < n.told_s - 1 || n.reach <= 0;
  });
  for (const FireNozzle& n : f.nozzles) {
    sh::FlameNozzle now{
        .holder = n.holder, .law = picture_law(n.reach), .at = n.at, .way = n.way, .look = n.way};
    sh::Vec3f stands;
    if (n.known && holder && holder(n.holder, stands)) now.at = n.at + (stands - n.stood);
    sh::feed_flames(f.stream, now, t);
  }
  sh::step_flames(f.stream, t, [world](int32_t, sh::Vec3f from, sh::Vec3f to, float box) {
    if (world == nullptr) return sh::FlameHit{};
    const sh::HullTrace tr = sh::trace_hull(*world, from, to);
    sh::FlameHit hit = sh::flame_stop(from, to, tr.fraction, tr.plane.normal, box);
    hit.solid = tr.startsolid;
    return hit;
  });
}

void tell_burning(ThrownFire& f, sh::Vec3f at, double t) {
  for (BurningBody& b : f.burning)
    if (sh::length(b.at - at) < kSameBodyU) {
      b.at = at;
      b.told_s = t;
      return;
    }
  f.burning.push_back({.number = ++f.burnt, .at = at, .lit_s = t, .told_s = t});
}

void hum_fire(ThrownFire& f, sh::Vec3f ear, double t, DrawnSounds& into) {
  const std::vector<sh::FlameJet>& jets = f.stream.jets;
  for (size_t i = 0; i < jets.size(); ++i) {
    const int32_t holder = jets[i].holder;
    const auto same = [&](const sh::FlameJet& j) { return j.holder == holder; };
    if (std::any_of(jets.begin(), jets.begin() + static_cast<std::ptrdiff_t>(i), same)) continue;
    // All of one holder's fire is one roar: what burns on after he let go, and the next pull.
    DrawnHum h{.id = hum_id(kJetHums, holder), .name = kFireSound};
    float nearest = std::numeric_limits<float>::max();
    size_t flames = 0;
    for (const sh::FlameJet& jet : jets) {
      if (!same(jet)) continue;
      flames += jet.flames.size();
      for (const sh::Flame& flame : jet.flames) {
        const float away = sh::length(flame.at - ear);
        if (away >= nearest) continue;
        nearest = away;
        h.at = flame.at;
      }
    }
    if (flames == 0) continue;
    h.volume = kJetVolume * std::min(1.0f, static_cast<float>(flames) / kFullJet);
    h.attenuation = kFireAttenuation;
    into.hum(h);
  }
  std::erase_if(f.burning, [&](const BurningBody& b) {
    return t - b.told_s > kBurningHeldS || t < b.told_s - 1;
  });
  for (const BurningBody& b : f.burning)
    into.hum({.id = hum_id(kBodyHums, b.number),
              .name = kFireSound,
              .at = b.at,
              .volume =
                  kBodyVolume * static_cast<float>(std::clamp((t - b.lit_s) / kCatchesS, 0.0, 1.0)),
              .attenuation = kFireAttenuation});
}

}  // namespace shooters_edge::client
