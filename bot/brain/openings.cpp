// ge:summary Openings: the unseen places a stretch further on would show, by direction, and the
// ge:summary pick
// ge:keywords openings opening_look opening_choose opening_bin look-ahead line-of-sight
// ge:skill shooterbots bots
// ge:test tests/shooterbots_openings_test.cpp
#include "bot/brain/openings.hpp"

#include <cmath>
#include <cstddef>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr double kAhead = 120;      // seen from this much further along the route, units
constexpr double kNear = 96;        // a place nearer than this opens nothing
constexpr double kFar = 1000;       // nor does one further than this
constexpr double kHigh = 300;       // nor one this far above or below
constexpr double kHalfWorth = 400;  // a place this far counts half what one beside him does
constexpr double kEnough = 1;       // less opening than this is not looked into
constexpr double kKept = 1.3;       // the one looked into is held up by this
constexpr double kAgain_s = 0.15;   // worked out again this often
constexpr size_t kEvery = 3;        // one node in so many is asked (they lie a step apart)
constexpr float kHead = 22;         // where a head shows over a node
constexpr double kReach = 256;      // the spot looked at lies this far off
constexpr double kSteepest = 0.3;   // and no steeper than this
// How much the bins beside one count for it, by how far off they are.
constexpr std::array<double, 3> kSpread = {1, 0.7, 0.4};

int around(int bin) { return (bin + kOpeningBins) % kOpeningBins; }

bool sees(const BotView& s, int me, sh::Vec3f from, sh::Vec3f to) {
  return sh::trace_move(s.sv, from, {}, {}, to, sh::kTraceNoMonsters, me).fraction >= 1;
}

// The place `far` units along the route from `at`; false when the route is much shorter.
bool along_route(const sb::Pilot& p, sh::Vec3f at, double far, sh::Vec3f& out) {
  double left = far;
  out = at;
  for (const sh::Vec3f& q : sb::pilot_path(p, at, nullptr)) {
    const sh::Vec3f d = q - out;
    const double len = std::sqrt(static_cast<double>(d.x) * static_cast<double>(d.x) +
                                 static_cast<double>(d.y) * static_cast<double>(d.y) +
                                 static_cast<double>(d.z) * static_cast<double>(d.z));
    if (len >= left) {
      if (len > 0) out = out + d * static_cast<float>(left / len);
      return true;
    }
    left -= len;
    out = q;
  }
  return left <= far * 0.5;
}

OpeningBins gather(const Fighter& f, const BotView& s, int me, sh::Vec3f eye, sh::Vec3f next) {
  OpeningBins bins;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  for (size_t i = 0; i < g.nodes.size(); i += kEvery) {
    const sh::Vec3f o = g.nodes[i].origin;
    const sh::Vec3f head{o.x, o.y, o.z + kHead};
    const double dx = static_cast<double>(head.x - eye.x);
    const double dy = static_cast<double>(head.y - eye.y);
    const double dz = static_cast<double>(head.z - eye.z);
    const double flat = std::sqrt(dx * dx + dy * dy);
    if (flat < kNear || flat > kFar || std::fabs(dz) > kHigh) continue;
    if (sees(s, me, eye, head) || !sees(s, me, next, head)) continue;
    const auto b =
        static_cast<size_t>(opening_bin(ge::core::libm::atan2(dy, dx) * (180.0 / ge::core::kPi)));
    const double worth = 1 / (1 + flat / kHalfWorth);
    bins.weight[b] += worth;
    bins.slope[b] += worth * dz / flat;
  }
  return bins;
}

}  // namespace

int opening_bin(double yaw) {
  return around(static_cast<int>(std::floor((yaw + 180) / 360 * kOpeningBins)) % kOpeningBins);
}

double opening_yaw(int bin) { return (bin + 0.5) / kOpeningBins * 360 - 180; }

int opening_choose(const OpeningBins& bins, int kept) {
  int best = -1;
  double most = kEnough;
  for (int b = 0; b < kOpeningBins; b++) {
    double v = bins.weight[static_cast<size_t>(b)];
    for (int k = 1; k < static_cast<int>(kSpread.size()); k++)
      v += kSpread[static_cast<size_t>(k)] * (bins.weight[static_cast<size_t>(around(b + k))] +
                                              bins.weight[static_cast<size_t>(around(b - k))]);
    if (kept >= 0 && (b == kept || b == around(kept + 1) || b == around(kept - 1))) v *= kKept;
    if (v < most) continue;
    most = v;
    best = b;
  }
  return best;
}

bool opening_look(Fighter& f, const BotView& s, int me, sh::Vec3f at, sh::Vec3f eye, double t,
                  sh::Vec3f& out) {
  Opening& o = f.opening;
  if (t >= o.again_at) {
    o.again_at = t + kAgain_s;
    const int kept = o.bin;
    o.bin = -1;
    sh::Vec3f next;
    if (along_route(f.bot.pilot.pilot, at, kAhead, next)) {
      next.z += f.bot.senses.set.view_height;
      const OpeningBins bins = gather(f, s, me, eye, next);
      o.bin = opening_choose(bins, kept);
      if (o.bin >= 0) {
        double weight = 0, slope = 0;
        for (const int b : {around(o.bin - 1), o.bin, around(o.bin + 1)}) {
          weight += bins.weight[static_cast<size_t>(b)];
          slope += bins.slope[static_cast<size_t>(b)];
        }
        const double rise =
            weight > 0 ? std::fmax(-kSteepest, std::fmin(kSteepest, slope / weight)) : 0;
        const double yaw = opening_yaw(o.bin) * (ge::core::kPi / 180);
        o.off = {static_cast<float>(kReach * ge::core::libm::cos(yaw)),
                 static_cast<float>(kReach * ge::core::libm::sin(yaw)),
                 static_cast<float>(kReach * rise)};
      }
    }
  }
  out = eye + o.off;
  return o.bin >= 0;
}

}  // namespace ge::shooterbots
