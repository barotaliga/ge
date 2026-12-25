// The steps against a monster's own attack: rules and declarations in foe_dance.hpp.
//
// ge:summary The feet against an ogre, a knight and a fiend: in and out of its reach, off its leap
// ge:keywords foe_dance dance_in leap sidestep walk-up
// ge:skill shooterbots bots
// ge:test tests/bot_foe_dance_test.cpp
#include "bot/brain/foe_dance.hpp"

#include <cmath>

#include "bot/brain/dodge.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kFrom = 500;       // walked up to from this near, units
constexpr float kLevel = 40;       // and no higher or lower than this
constexpr float kAhead_s = 0.15f;  // his own run and its, seen this far on (keys take that to turn)
constexpr float kLeaping = 400;    // coming on faster than this it is in the air, units/s
constexpr float kKeys = 320;
constexpr float kOther = 200;  // another monster this near ends the dance, units

// The keys off the monster: straight back, else aslant, else to a side, else past it, the first
// with floor to go to and nobody standing there (between two knights he held the back key against
// the one behind until they had him).
bool dance_out(const BotView& s, sh::Vec3f at, float yaw, int side, int me, sh::MoveCmd& cmd) {
  constexpr float kStep = 40;  // units
  const float turn = static_cast<float>(side);
  const float ways[] = {180,        180 - 45 * turn, 180 + 45 * turn, 90 * turn,
                        -90 * turn, 45 * turn,       -45 * turn};
  for (const float w : ways) {  // degrees to his right of the view
    if (!dodge_clear(s.sv, at, yaw - w + 90, 1, me)) continue;
    const double h = static_cast<double>(yaw - w) * (ge::core::kPi / 180.0);
    const sh::Vec3f to{at.x + static_cast<float>(ge::core::libm::cos(h)) * kStep,
                       at.y + static_cast<float>(ge::core::libm::sin(h)) * kStep, at.z};
    if (sh::trace_move(s.sv, at, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNormal, me)
            .fraction < 1)
      continue;
    const double off = static_cast<double>(w) * (ge::core::kPi / 180.0);
    const float f = static_cast<float>(ge::core::libm::cos(off));
    const float r = static_cast<float>(ge::core::libm::sin(off));
    cmd.forward = sh::quantize_axis(f > 0.1f ? kKeys : f < -0.1f ? -kKeys : 0.0f);
    // Straight back he still dodges.
    if (w != 180) cmd.side = sh::quantize_axis(r > 0 ? kKeys : -kKeys);
    return true;
  }
  return false;
}

}  // namespace

bool dance_in(const FoeDance& d, bool in, float dist) { return in ? dist > d.near : dist >= d.far; }

bool foe_dance(Fighter& f, const BotView& s, int me, float yaw, bool blast, sh::MoveCmd& cmd) {
  if (f.arsenal->dance == nullptr) return false;
  const sh::Edict& foe = s.sv.edicts[static_cast<size_t>(f.bot.target)];
  if (foe.modelindex <= 0 || static_cast<size_t>(foe.modelindex) >= s.models.size()) return false;
  const FoeDance d = f.arsenal->dance(s.models[static_cast<size_t>(foe.modelindex)]);
  if (d.far <= 0 && !d.leaps) return false;
  const Contact* seen = nullptr;
  for (const Contact& k : f.bot.senses.contacts)
    if (k.ent == f.bot.target && k.visible) seen = &k;
  if (seen == nullptr) return false;
  const sh::WorldEntity& own = s.world.entities[static_cast<size_t>(me)];
  const float dx = own.origin.x - foe.origin.x, dy = own.origin.y - foe.origin.y;
  const float dist = std::fmax(1.0f, std::sqrt(dx * dx + dy * dy));
  const float coming = (seen->course.x * dx + seen->course.y * dy) / dist;
  if (d.leaps) {
    if (coming < kLeaping) {
      f.leap_side = 0;
      return false;
    }
    if (f.leap_side == 0) {
      // The side he is already moving to, when it is clear.
      const int going = cmd.side < 0 ? -1 : 1;
      f.leap_side = dodge_clear(s.sv, own.origin, yaw, going, me)    ? going
                    : dodge_clear(s.sv, own.origin, yaw, -going, me) ? -going
                                                                     : 0;
    }
    if (f.leap_side == 0) return false;
    cmd.forward = 0;
    cmd.side = sh::quantize_axis(static_cast<float>(f.leap_side) * 400);
    f.press_note = "leap-side";
    f.stats.leaps_stepped++;
    return true;
  }
  if (blast || dist > kFrom || std::fabs(own.origin.z - foe.origin.z) > kLevel) {
    f.dance_on = true;
    return false;
  }
  // Another one close by: no dance between the two, back from both.
  for (const Contact& k : f.bot.senses.contacts) {
    if (k.ent == f.bot.target || !k.visible || k.ent <= s.sv.set.maxclients) continue;
    const float kx = own.origin.x - static_cast<float>(k.seen.x);
    const float ky = own.origin.y - static_cast<float>(k.seen.y);
    if (kx * kx + ky * ky < kOther * kOther) return false;
  }
  const float leaving = (own.velocity.x * dx + own.velocity.y * dy) / dist;
  f.dance_on = dance_in(d, f.dance_on, dist + (leaving - coming) * kAhead_s);
  if (f.dance_on) {
    // Forward is the right of a view a quarter turn left of it.
    if (f.mode == FightMode::retreat || !dodge_clear(s.sv, own.origin, yaw + 90, 1, me))
      return false;
    cmd.forward = sh::quantize_axis(kKeys);
    f.press_note = "dance-in";
  } else {
    if (!dance_out(s, own.origin, yaw, cmd.side < 0 ? -1 : 1, me, cmd)) return false;
    f.press_note = "dance-out";
  }
  f.stats.danced++;
  f.backing = true;
  return true;
}

bool off_its_head(const Fighter& f, const BotView& s, int me, float yaw, sh::MoveCmd& cmd) {
  constexpr float kLow = 40, kHigh = 130;  // his middle over its own on top of it, units
  constexpr float kMiddle = 4;  // this near its middle no way is off it more than another
  const sh::WorldEntity& own = s.world.entities[static_cast<size_t>(me)];
  if ((own.flags & sh::kFlagOnGround) == 0) return false;
  const sh::Edict& foe = s.sv.edicts[static_cast<size_t>(f.bot.target)];
  const float up = own.origin.z - foe.origin.z;
  const float dx = own.origin.x - foe.origin.x, dy = own.origin.y - foe.origin.y;
  const float off = std::fmax(std::fabs(dx), std::fabs(dy));  // the two boxes, 16 each way
  if (up < kLow || up > kHigh || off >= 32) return false;
  if (off < kMiddle) {  // straight on, wherever he looks
    cmd.forward = sh::quantize_axis(kKeys);
    cmd.side = 0;
    return true;
  }
  const double way = ge::core::libm::atan2(static_cast<double>(dy), static_cast<double>(dx)) -
                     static_cast<double>(yaw) * (ge::core::kPi / 180.0);
  const float ahead = static_cast<float>(ge::core::libm::cos(way));
  const float right = static_cast<float>(-ge::core::libm::sin(way));
  constexpr float kAslant = 0.38f;  // a key each for a way nearer to it than a half quarter
  cmd.forward = sh::quantize_axis(ahead > kAslant ? kKeys : ahead < -kAslant ? -kKeys : 0.0f);
  cmd.side = sh::quantize_axis(right > kAslant ? kKeys : right < -kAslant ? -kKeys : 0.0f);
  return true;
}

}  // namespace ge::shooterbots
