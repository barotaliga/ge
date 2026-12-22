// Out of lava or slime: rules and declarations in harm_out.hpp.
//
// ge:summary The nearest dry floor of a burning pool, and the keys to it or along his route
// ge:keywords harm_out dry_shore lava slime bank climb
// ge:skill shooterbots bots
// ge:test tests/shooterbots_harm_out_test.cpp
#include "bot/brain/harm_out.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "bot/brain/harm_dive.hpp"
#include "bot/brain/water.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kShoreFar = 384;    // a bank farther than this across is not looked for, units
constexpr float kShoreUp = 56;      // a bank this far over him is climbed out onto
constexpr float kShoreDown = 24;    // and one this far under him walked down to
constexpr size_t kShoreTries = 32;  // the nearest this many are tried
constexpr double kLeap_s = 1;       // out of it no longer than this in the air is a leap out of it
constexpr double kRoute_s = 2.5;    // the route has this long to take him out
constexpr double kLookAgain_s = 0.5;  // the bank chosen anew this often
constexpr double kDiveAgain_s = 3;    // and a swim out along the bed this often
constexpr size_t kLegsOut = 4;        // a route is a way out when it is out of it in this many legs
constexpr float kTurn = 8;            // the view's turn a command, degrees
constexpr float kJumpUp = 18;         // a bank higher than a step is jumped at...
constexpr float kJumpNear = 72;       // ...from this near
constexpr float kAcross = 0.38f;      // an axis is pressed with this much of the way along it
constexpr double kDeg = 180.0 / ge::core::kPi;

float flat(sh::Vec3f v) { return std::sqrt(v.x * v.x + v.y * v.y); }

// The keys toward heading `way` (degrees) under the view `yaw`.
void keys_to(double way, float yaw, sh::MoveCmd& cmd) {
  const double rel = (way - yaw) / kDeg;
  const auto ahead = static_cast<float>(ge::core::libm::cos(rel));
  const auto left = static_cast<float>(ge::core::libm::sin(rel));
  cmd.forward = static_cast<int16_t>(std::fabs(ahead) < kAcross ? 0 : ahead > 0 ? 400 : -400);
  cmd.side = static_cast<int16_t>(std::fabs(left) < kAcross ? 0 : left > 0 ? -400 : 400);
}

// Whether his route is out of the lava or slime within a few legs.
bool leaves_harm(const Pilot& p) {
  for (size_t k = p.k + 1; k < p.route.size() && k <= p.k + kLegsOut; k++) {
    const auto n = static_cast<size_t>(p.route[k]);
    if (n >= p.g->harm.size() || p.g->harm[n] == 0) return true;
  }
  return false;
}

}  // namespace

int32_t dry_shore(const NavGraph& g, const std::function<bool(sh::Vec3f, sh::Vec3f)>& clear,
                  sh::Vec3f at) {
  std::vector<std::pair<float, int32_t>> banks;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const NavNode& b = g.nodes[n];
    const sh::Vec3f d = b.origin - at;
    if (b.wet || (n < g.harm.size() && g.harm[n] != 0) || d.z > kShoreUp || d.z < -kShoreDown)
      continue;
    const float far = flat(d);
    if (far > kShoreFar) continue;
    banks.push_back({far + 2 * std::fmax(0.f, d.z - kJumpUp), static_cast<int32_t>(n)});
  }
  const size_t tries = std::min(banks.size(), kShoreTries);
  std::partial_sort(banks.begin(), banks.begin() + static_cast<std::ptrdiff_t>(tries), banks.end());
  for (size_t i = 0; i < tries; i++) {
    const sh::Vec3f to = g.nodes[static_cast<size_t>(banks[i].second)].origin;
    const sh::Vec3f over{at.x, at.y, std::fmax(at.z, to.z) + 1};
    if (!clear(at, over) || !clear(over, {to.x, to.y, over.z})) continue;
    return banks[i].second;
  }
  return -1;
}

bool harm_out(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  const Pilot& p = f.bot.pilot.pilot;
  const bool on = f.features[Feature::harmout] && p.g != nullptr;
  const bool burning = on && in_harm(s, self.origin, self.waterlevel);
  if (burning) f.burnt_at = t;
  // A leap out of it is part of the way out: he keeps his bank until he stands (e3m3, e1m4: let
  // go at the top of every leap, he fell back in and began again until he died).
  const bool leaping = on && self.waterlevel == 0 && t - f.burnt_at < kLeap_s &&
                       (s.sv.edicts[static_cast<size_t>(me)].flags & sh::kFlagOnGround) == 0;
  if (!burning && !leaping) {
    f.shore = -1;
    f.dive.clear();
    f.harm_since = t;
    return false;
  }
  if (leaping && f.shore < 0 && f.dive.empty()) return false;
  // The rocket's way out is the pilot's own, and a flight's keys are its proof's.
  if (p.mode == PilotMode::air || p.mode == PilotMode::grenade || p.mode == PilotMode::ride)
    return false;
  // The route's way out is given a moment, then up onto the nearest bank (e2m5's slime: his way led
  // along the floor under it, and he pressed on a wall of the pool until he died).
  // A route on through it is no way out (e3m2: his next place to fight from was in the lava, and he
  // walked up and down in it, a stride from its edge, until he died).
  const bool on_way =
      t - f.harm_since < kRoute_s && leaves_harm(p) &&
      (p.mode == PilotMode::walk || p.mode == PilotMode::swim || p.mode == PilotMode::hop) &&
      p.k + 1 < p.route.size();
  if (on_way) {
    f.shore = -1;
    // Nothing else has his feet, and nothing holds them still (e3m2: he stood in the lava to look
    // up at a button).
    if (f.bot.target < 0 && (cmd.forward != 0 || cmd.side != 0)) return false;
    const sh::Vec3f d = p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].origin - self.origin;
    keys_to(ge::core::libm::atan2(d.y, d.x) * kDeg, cmd.angles.y, cmd);
    f.stats.harm_outs++;
    return true;
  }
  // Through the world as it stands: the map's own has e3m3's stair up, which had gone back down
  // into the lava with him over it, and he burnt inside it with no way out.
  const auto clear = [&](sh::Vec3f a, sh::Vec3f b) {
    return sh::trace_move(s.sv, a, sh::kPlayerMins, sh::kPlayerMaxs, b, sh::kTraceNoMonsters, me)
               .fraction >= 1;
  };
  if (dive_keys(f.dive, self.origin, f.bot.yaw, f.bot.pitch, cmd)) {
    f.stats.harm_outs++;
    return true;
  }
  if (f.shore < 0 || t >= f.shore_again) {
    f.shore = dry_shore(*p.g, clear, self.origin);
    f.shore_again = t + kLookAgain_s;
  }
  if (f.shore < 0) {
    // No bank from here: along the bed to one, looked for once in a while.
    if (self.waterlevel < 2 || t < f.dive_again) return false;
    f.dive_again = t + kDiveAgain_s;
    f.dive = dive_out(
        *p.g, clear, [&](sh::Vec3f q) { return sh::world_contents(s.sv, q) <= sh::kContentsWater; },
        self.origin);
    if (!dive_keys(f.dive, self.origin, f.bot.yaw, f.bot.pitch, cmd)) return false;
    f.stats.harm_outs++;
    return true;
  }
  const sh::Vec3f d = p.g->nodes[static_cast<size_t>(f.shore)].origin - self.origin;
  const double way = ge::core::libm::atan2(d.y, d.x) * kDeg;
  const auto turn = static_cast<float>(std::remainder(way - f.bot.yaw, 360.0));
  f.bot.yaw += std::clamp(turn, -kTurn, kTurn);
  f.bot.pitch += std::clamp(-f.bot.pitch, -kTurn, kTurn);
  cmd.angles = {f.bot.pitch, f.bot.yaw, 0};
  keys_to(way, f.bot.yaw, cmd);
  if (self.waterlevel >= 2 || (d.z > kJumpUp && flat(d) < kJumpNear))
    cmd.buttons |= sh::kButtonJump;
  else
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  f.stats.harm_outs++;
  return true;
}

}  // namespace ge::shooterbots
