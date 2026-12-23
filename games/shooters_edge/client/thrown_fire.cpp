// The client's own throw of a flamethrower's fire (thrown_fire.hpp).
//
// ge:summary A flamethrower's fire thrown by the client from the nozzles the rules tell
// ge:keywords thrown-fire flamethrower nozzle tell_fire step_fire
// ge:skill shooter render
// ge:test tests/shooters_edge_q1_flamethrower_test.cpp
#include "shooters_edge/client/thrown_fire.hpp"

#include "shooter/trace.hpp"
#include "shooters_edge/profiles/arsenal.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

// Two lines with no entity are one nozzle's when it can have gone from the one to the other.
constexpr float kSameNozzleU = 120;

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

}  // namespace shooters_edge::client
