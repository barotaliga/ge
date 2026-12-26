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

constexpr float kShoreFar = 384;  // a bank farther than this across is looked for only...
constexpr float kShoreWide =
    1536;  // ...when there is none nearer, and then this far (the last map's lake)
constexpr float kShoreUp = 56;      // a bank this far over him is climbed out onto
constexpr float kShoreDown = 24;    // and one this far under him walked down to
constexpr size_t kShoreTries = 32;  // the nearest this many are tried
constexpr double kLeap_s = 1;       // out of it no longer than this in the air is a leap out of it
constexpr double kRoute_s = 2.5;    // the route has this long to take him out
constexpr double kLookAgain_s = 0.5;  // the bank chosen anew this often
constexpr double kDiveAgain_s = 3;    // and a swim out along the bed this often
constexpr size_t kLegsOut = 4;        // a route is a way out when it is out of it in this many legs
constexpr float kBankNearer = 48;     // a bank this much nearer than the route's end of it is taken
constexpr double kShoreTry_s = 4;     // a bank not got up on in this long is given up for the next
constexpr float kSameBank = 56;       // with every place this near to it
constexpr double kIslet_s = 30;       // back in it again and again, never out of it for this long,
constexpr int kIsletTimes = 3;        // got up on one bank this often: an islet, no way on from it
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

// How far his route takes to be out of the lava or slime, from `at`; -1 when it is not within a few
// legs.
float leaves_harm(const Pilot& p, sh::Vec3f at) {
  float far = 0;
  for (size_t k = p.k + 1; k < p.route.size() && k <= p.k + kLegsOut; k++) {
    const auto n = static_cast<size_t>(p.route[k]);
    far += flat(p.g->nodes[n].origin - at);
    if (n >= p.g->harm.size() || p.g->harm[n] == 0) return far;
    at = p.g->nodes[n].origin;
  }
  return -1;
}

}  // namespace

bool wades(const Pilot& p) {
  for (size_t k = p.k; k < p.route.size() && k <= p.k + kLegsOut; k++) {
    const auto n = static_cast<size_t>(p.route[k]);
    if (n < p.g->waded.size() && p.g->waded[n] != 0) return true;
  }
  return false;
}

std::vector<int32_t> islets(const NavGraph& g, std::span<const int32_t> got_up) {
  std::vector<int32_t> out;
  for (const int32_t a : got_up) {
    const sh::Vec3f at = g.nodes[static_cast<size_t>(a)].origin;
    const auto times = std::count_if(got_up.begin(), got_up.end(), [&](int32_t b) {
      return flat(g.nodes[static_cast<size_t>(b)].origin - at) < kSameBank;
    });
    if (times >= kIsletTimes) out.push_back(a);
  }
  return out;
}

int32_t dry_shore(const NavGraph& g, const std::function<bool(sh::Vec3f, sh::Vec3f)>& clear,
                  sh::Vec3f at, std::span<const int32_t> failed) {
  std::vector<std::pair<float, int32_t>> banks;
  for (const float reach : {kShoreFar, kShoreWide}) {
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const NavNode& b = g.nodes[n];
      const sh::Vec3f d = b.origin - at;
      if (b.wet || (n < g.harm.size() && g.harm[n] != 0) || d.z > kShoreUp || d.z < -kShoreDown)
        continue;
      const float far = flat(d);
      if (far > reach) continue;
      const auto by = [&](int32_t k) {
        return flat(g.nodes[static_cast<size_t>(k)].origin - b.origin) < kSameBank;
      };
      if (std::any_of(failed.begin(), failed.end(), by)) continue;
      banks.push_back({far + 2 * std::fmax(0.f, d.z - kJumpUp), static_cast<int32_t>(n)});
    }
    if (!banks.empty()) break;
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
  // (A level of 1 is the last frame's: he is just clear of it.)
  const bool leaping = on && !burning && self.waterlevel <= 1 && t - f.burnt_at < kLeap_s &&
                       (s.sv.edicts[static_cast<size_t>(me)].flags & sh::kFlagOnGround) == 0;
  // Jumping out of the pit under a lift is the way out of what lies in it (e3m6's: lava, a jump's
  // height under the rim, and every other way was a wall).
  if ((!burning && !leaping) || p.rim_s > 0) {
    if (t - f.burnt_at > kIslet_s) f.got_up.clear();
    if (f.shore >= 0 && p.rim_s <= 0) f.got_up.push_back(f.shore);
    f.shore = -1;
    f.shore_again = 0;
    f.shores_failed.clear();
    f.dive.clear();
    f.harm_since = t;
    return false;
  }
  if (leaping && f.shore < 0 && f.dive.empty()) return false;
  // Slime to the waist waded on purpose (nav_breakout.hpp `nav_wade`): his way goes on through it.
  // Not where it ends: he does not wait in it (fact1's, at the foot of a bridge not yet let down,
  // 160 health and armour gone in four seconds).
  const bool there = p.mode == PilotMode::arrived || p.mode == PilotMode::idle;
  if (self.waterlevel <= 2 && !there && wades(p)) {
    f.shore = -1;
    f.harm_since = t;
    return false;
  }
  // The rocket's way out is the pilot's own, and a flight's keys are its proof's.
  if (p.mode == PilotMode::air || p.mode == PilotMode::grenade || p.mode == PilotMode::ride)
    return false;
  // Through the world as it stands: the map's own has e3m3's stair up, which had gone back down
  // into the lava with him over it, and he burnt inside it with no way out.
  const auto clear = [&](sh::Vec3f a, sh::Vec3f b) {
    return sh::trace_move(s.sv, a, sh::kPlayerMins, sh::kPlayerMaxs, b, sh::kTraceNoMonsters, me)
               .fraction >= 1;
  };
  // The route's way out is given a moment, then up onto the nearest bank (e2m5's slime: his way led
  // along the floor under it, and he pressed on a wall of the pool until he died).
  // A route on through it is no way out (e3m2: his next place to fight from was in the lava, and he
  // walked up and down in it, a stride from its edge, until he died).
  // Nor is one longer than the step up onto the bank beside him (the last map's lake: at its lip he
  // turned back for a route across it, over and over).
  const float out = leaves_harm(p, self.origin);
  if (burning && t >= f.shore_again) {
    // Not got up on in a while (e2m5's: a bridge a hand too high over the slime, and he hung under
    // it to the end): another.
    if (f.shore >= 0 && t - f.shore_since > kShoreTry_s) {
      f.shores_failed.push_back(f.shore);
      f.shore = -1;
    }
    // Nor one he has got up on time and again only to be back in it (e3m3's ramp in the lava, no
    // way on from it but a jump he missed: up it and in, twelve minutes, a second's wade from the
    // floor with the button).
    std::vector<int32_t> no_more = islets(*p.g, f.got_up);
    no_more.insert(no_more.end(), f.shores_failed.begin(), f.shores_failed.end());
    int32_t to = dry_shore(*p.g, clear, self.origin, no_more);
    if (to < 0 && !no_more.empty()) {  // none left: from the first again
      f.shores_failed.clear();
      to = dry_shore(*p.g, clear, self.origin);
    }
    if (f.shore < 0 || to < 0 ||
        flat(p.g->nodes[static_cast<size_t>(to)].origin -
             p.g->nodes[static_cast<size_t>(f.shore)].origin) >= kSameBank)
      f.shore_since = t;
    f.shore = to;
    f.shore_again = t + kLookAgain_s;
  }
  const bool bank_nearer =
      f.shore >= 0 &&
      flat(p.g->nodes[static_cast<size_t>(f.shore)].origin - self.origin) + kBankNearer < out;
  // Down in it with no bank to be got onto: along its floor to where the floor leaves it.
  if (burning && self.waterlevel >= 2 && f.dive.empty() && t >= f.floor_again &&
      (f.shore < 0 || !f.shores_failed.empty())) {
    f.dive = floor_out(*p.g, clear, self.origin);
    if (f.dive.empty()) f.floor_again = t + kDiveAgain_s;
  }
  if (!f.dive.empty()) {
    const auto top = [&](const NavMover& m) {
      return s.sv.edicts[static_cast<size_t>(m.ent)].absmax.z;
    };
    if (const auto off = off_the_lift(*p.g, top, f.dive.back(), self.origin)) {
      std::vector<sh::Vec3f> aside{*off, *off};  // (twice: no bank to jump up onto)
      if (!dive_keys(aside, self.origin, f.bot.yaw, f.bot.pitch, cmd)) {
        cmd.forward = cmd.side = 0;
        cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
      }
      f.stats.harm_outs++;
      return true;
    }
  }
  const bool on_way =
      !leaping && f.dive.empty() && t - f.harm_since < kRoute_s && out >= 0 && !bank_nearer &&
      (p.mode == PilotMode::walk || p.mode == PilotMode::swim || p.mode == PilotMode::hop) &&
      p.k + 1 < p.route.size();
  if (on_way) {
    // Nothing else has his feet, and nothing holds them still (e3m2: he stood in the lava to look
    // up at a button).
    if (f.bot.target < 0 && (cmd.forward != 0 || cmd.side != 0)) return false;
    const sh::Vec3f d = p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].origin - self.origin;
    keys_to(ge::core::libm::atan2(d.y, d.x) * kDeg, cmd.angles.y, cmd);
    f.stats.harm_outs++;
    return true;
  }
  if (dive_keys(f.dive, self.origin, f.bot.yaw, f.bot.pitch, cmd)) {
    f.stats.harm_outs++;
    return true;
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
  // Up there his way is planned anew: the one he had set out from the lava leads back into it.
  f.bot.pilot.pilot.plan_on_landing = true;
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
