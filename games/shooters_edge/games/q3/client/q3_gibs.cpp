// A body burst apart in Quake III Arena, piece by piece: q3_gibs.hpp.
//
// ge:summary Quake III's gibs thrown and stepped: the legs of a piece's fall, its bounce and rest
// ge:keywords q3 gibs q3-gibs thrown step bounce rest drip sink
// ge:skill shooter render classic
// ge:test tests/shooters_edge_q3_gibs_test.cpp
#include "shooters_edge/games/q3/client/q3_gibs.hpp"

#include <cstdint>

#include "core/prng.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

constexpr float kFall = 800;         // units a second, each second
constexpr float kThrowAcross = 250;  // either way, on each level axis
constexpr float kThrowUp = 250;      // upwards, give or take as much again
constexpr float kRestsUnder = 40;    // upward units a second left on a floor
constexpr int32_t kLivesMs = 5000, kLivesMoreMs = 3000;
constexpr int32_t kSinksMs = 1000;
constexpr float kSinks = 16;

constexpr const char* kModels[kQ3GibParts] = {
    "models/gibs/skull.md3",
    "models/gibs/brain.md3",
    "models/gibs/abdomen.md3",
    "models/gibs/arm.md3",
    "models/gibs/chest.md3",
    "models/gibs/fist.md3",
    "models/gibs/foot.md3",
    "models/gibs/forearm.md3",
    "models/gibs/intestine.md3",
    "models/gibs/leg.md3",
    "models/weapons2/shells/m_shell.md3",
    "models/weapons2/shells/s_shell.md3",
};
// What follows the head, in the order thrown.
constexpr Q3GibPart kBody[kQ3GibPieces - 1] = {
    Q3GibPart::abdomen, Q3GibPart::arm,       Q3GibPart::chest, Q3GibPart::fist, Q3GibPart::foot,
    Q3GibPart::forearm, Q3GibPart::intestine, Q3GibPart::leg,   Q3GibPart::leg,
};

float seconds_on_leg(const Q3Gib& gib, int32_t at_ms) {
  return float(at_ms - gib.since_ms) * 0.001f;
}

}  // namespace

const char* q3_gib_model(Q3GibPart part) { return kModels[size_t(part) % kQ3GibParts]; }

std::array<Q3Gib, kQ3GibPieces> q3_gibs_thrown(const Vec3f& at, int32_t now_ms, uint32_t seed) {
  ge::core::Rng rng = ge::core::make_rng(seed);
  const auto either_way = [&rng](float most) {
    return float(ge::core::range(rng, -double(most), double(most)));
  };
  std::array<Q3Gib, kQ3GibPieces> pieces;
  for (size_t n = 0; n < pieces.size(); ++n) {
    Q3Gib& gib = pieces[n];
    if (n == 0) {
      gib.part = ge::core::chance(rng, 0.5) ? Q3GibPart::skull : Q3GibPart::brain;
    } else {
      gib.part = kBody[n - 1];
    }
    gib.from = gib.seen = at;
    gib.speed = {either_way(kThrowAcross), either_way(kThrowAcross),
                 kThrowUp + either_way(kThrowUp)};
    gib.since_ms = gib.seen_ms = now_ms;
    gib.ends_ms = now_ms + kLivesMs + ge::core::int_in(rng, 0, kLivesMoreMs - 1);
  }
  return pieces;
}

Vec3f q3_gib_on_leg(const Q3Gib& gib, int32_t at_ms) {
  const float t = seconds_on_leg(gib, at_ms);
  Vec3f at = ge::shooter::mad(gib.from, t, gib.speed);
  at.z -= 0.5f * kFall * t * t;
  return at;
}

Vec3f q3_gib_speed(const Q3Gib& gib, int32_t at_ms) {
  return {gib.speed.x, gib.speed.y, gib.speed.z - kFall * seconds_on_leg(gib, at_ms)};
}

Q3GibStep q3_gib_step(Q3Gib& gib, ge::bsp::BrushTracer* world, int32_t now_ms) {
  Q3GibStep step;
  if (gib.resting) return step;
  const int32_t was_ms = gib.seen_ms;
  gib.seen_ms = now_ms;
  const Vec3f next = q3_gib_on_leg(gib, now_ms);
  ge::bsp::Trace way;
  if (world != nullptr) {
    const float from[3] = {gib.seen.x, gib.seen.y, gib.seen.z};
    const float to[3] = {next.x, next.y, next.z};
    const float point[3] = {0, 0, 0};
    way = world->trace(from, to, point, point, gc::kQ3Solid);
  }
  // No world, or nothing in the way: it flew the whole leg.
  if (world == nullptr || !(way.fraction < 1)) {
    gib.seen = next;
    gib.flown_ms += now_ms - was_ms;
    step.flew = true;
    return step;
  }
  step.at = {way.end[0], way.end[1], way.end[2]};
  if ((uint32_t(world->contents(way.end)) & gc::kQ3NoDrop) != 0) {
    step.lost = true;
    return step;
  }
  step.struck = true;
  step.first = !gib.stained;
  gib.stained = true;
  step.facing = {way.plane.n[0], way.plane.n[1], way.plane.n[2]};
  // Its speed at the whole millisecond it struck, turned off the surface; the next leg is
  // counted from this frame.
  const int32_t struck_ms = was_ms + int32_t(float(now_ms - was_ms) * way.fraction);
  const Vec3f coming = q3_gib_speed(gib, struck_ms);
  const float into = ge::shooter::dot(coming, step.facing);
  gib.speed = ge::shooter::mad(coming, -2.0f * into, step.facing) * gib.kept;
  gib.from = step.at;
  gib.since_ms = now_ms;
  gib.resting = way.all_solid || (step.facing.z > 0 && gib.speed.z < kRestsUnder);
  return step;
}

Q3GibDrips q3_gib_drips(int32_t from_ms, int32_t to_ms) {
  Q3GibDrips drips;
  drips.first = kQ3GibDripMs * ((from_ms + kQ3GibDripMs) / kQ3GibDripMs);
  drips.to_ms = to_ms;
  return drips;
}

Q3Shells q3_shells_thrown(int32_t weapon, const Vec3f& at, const Vec3f& view, int32_t now_ms,
                          int32_t lie_ms, bool wet, uint32_t seed, const Vec3f& carry) {
  Q3Shells out;
  const bool one = weapon == gc::kQ3Machinegun;
  if ((!one && weapon != gc::kQ3Shotgun) || lie_ms <= 0) return out;
  ge::core::Rng rng = ge::core::make_rng(seed);
  const auto about = [&rng](float middle, float spread) {
    return middle + float(ge::core::range(rng, -double(spread), double(spread)));
  };
  const ge::shooter::ViewAxes way = ge::shooter::angle_vectors(view);
  const float slowed = wet ? 0.1f : 1.0f;
  out.count = one ? 1 : 2;
  for (uint32_t n = 0; n < out.count; ++n) {
    Q3Gib& shell = out.shells[n];
    shell.part = one ? Q3GibPart::machinegun_shell : Q3GibPart::shotgun_shell;
    // Ahead, to the right and up, by the shooter's own axes.
    const float ahead = one ? 0.0f : about(60, 60);
    const float right = one ? about(50, 40) : about(n == 0 ? -40.0f : 40.0f, 10);
    const float up = about(100, 50);
    // Its throw, slowed in water, on top of the shooter's own speed.
    shell.speed = (way.forward * ahead + way.right * right + way.up * up + carry) * slowed;
    shell.from = shell.seen =
        at + way.forward * 8.0f + way.right * (one ? 4.0f : 0.0f) + way.up * 24.0f;
    // The machinegun's has been on its way for up to 15 ms already.
    shell.since_ms = now_ms - (one ? ge::core::int_in(rng, 0, 15) : 0);
    shell.seen_ms = now_ms;
    const int32_t more = ge::core::int_in(rng, 0, std::max(one ? lie_ms / 4 : lie_ms, 1) - 1);
    shell.ends_ms = now_ms + (one ? lie_ms : 3 * lie_ms) + more;
    shell.kept = one ? 0.4f * slowed : 0.3f;
    shell.stained = true;  // it stains nothing
    shell.lay = {float(ge::core::int_in(rng, 0, 31)), float(ge::core::int_in(rng, 0, 31)),
                 float(ge::core::int_in(rng, 0, 31))};
    shell.turning = one ? Vec3f{2, 1, 0} : Vec3f{1, 0.5f, 0};
  }
  return out;
}

Vec3f q3_gib_turned(const Q3Gib& gib) {
  return ge::shooter::mad(gib.lay, float(gib.flown_ms) * 0.001f, gib.turning);
}

Vec3f q3_gib_shown(const Q3Gib& gib, int32_t now_ms) {
  Vec3f at = gib.seen;
  const int32_t left_ms = gib.ends_ms - now_ms;
  if (gib.resting && left_ms < kSinksMs) at.z -= kSinks * (1.0f - float(left_ms) / float(kSinksMs));
  return at;
}

}  // namespace shooters_edge::client
