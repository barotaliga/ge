// Turning to a hit (blow_look.hpp).
//
// ge:summary The bearing of a blow, its moment, and the look down it (`blowlook`)
// ge:keywords blow-kick blow_spot view-kick
// ge:keywords blow_bearing blow_note blow_look blowlook turn-to-hit behind
// ge:skill shooterbots bots
// ge:test tests/shooterbots_blow_look_test.cpp
#include "bot/brain/blow_look.hpp"

#include <cmath>

#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/water.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

namespace {

constexpr double kFelt_s = 0.2;    // from the blow until he turns
constexpr double kLooked_s = 0.8;  // and how long he looks down it
constexpr float kFlatLeast = 4;    // a blow's way across shorter than this has no bearing
constexpr float kSteep =
    4;  // nor one this much steeper than it is long (a lob comes down at 2 or 3)
constexpr float kInView = 45;          // degrees off the view: there already
constexpr float kLookAway = 256;       // the spot looked at, units off
constexpr double kRoundStep_s = 0.45;  // a look round: three turns, each this long,
constexpr float kRoundTurn = 120;      // and this far, degrees: nowhere is left out
constexpr float kFallFast = 400;       // falling faster than this, units/s, the landing hurts
constexpr double kFell_s = 0.3;        // and its hurt is told within this
constexpr float kRunPitch = 0.002f;    // Quake II tilts the view by the run's speed on, degrees,
constexpr float kRunRoll = 0.005f;     // and aside
constexpr float kKicked = 1;           // a kick past this is a blow's: a stride's sway is less
constexpr float kBlowOff = 320;        // a blow whose way alone is known came from so far, units
constexpr float kEye = 22;
constexpr float kFace = 80;  // over a boss's origin: where its throws leave it

}  // namespace

bool blow_bearing(sh::Vec3f self, float yaw, sh::Vec3f from, sh::Vec3f& at) {
  const sh::Vec3f d = from - self;
  const float flat = std::sqrt(d.x * d.x + d.y * d.y);
  if (flat < kFlatLeast || std::fabs(d.z) > flat * kSteep) return false;
  const auto way = static_cast<float>(ge::core::libm::atan2(d.y, d.x) * (180.0 / ge::core::kPi));
  float off = way - yaw;
  while (off > 180) off -= 360;
  while (off < -180) off += 360;
  if (std::fabs(off) < kInView) return false;
  at = {self.x + d.x / flat * kLookAway, self.y + d.y / flat * kLookAway, self.z + kEye};
  return true;
}

sh::Vec3f blow_spot(sh::Vec3f self, sh::Vec3f toward) {
  const float len = std::sqrt(sh::dot(toward, toward));
  return len > 0 ? self + toward * (kBlowOff / len) : self;
}

bool BlowKick::read(float vigour, sh::Vec3f self, sh::Vec3f velocity, float yaw, sh::Vec3f kick,
                    sh::Vec3f& from) {
  const bool hurt = vigour < had;
  had = vigour;
  if (!hurt) return false;
  const sh::ViewAxes view = sh::angle_vectors({0, yaw, 0});
  const float down = kick.x - sh::dot(velocity, view.forward) * kRunPitch;
  const float right = kick.z - sh::dot(velocity, view.right) * kRunRoll;
  if (down * down + right * right < kKicked * kKicked) return false;
  from = blow_spot(self, view.right * right - view.forward * down);
  return true;
}

void blow_note(Fighter& f, const BotView& s, int me, double t) {
  if (!f.features[Feature::blowlook]) return;
  if (s.world.entities[static_cast<size_t>(me)].velocity.z < -kFallFast) f.blow_fell_t = t;
  if (f.hurt_from.empty()) return;
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  // Out of air, or in what burns him: the water's own harm, which comes from nowhere.
  if (s.world.entities[static_cast<size_t>(me)].waterlevel >= 3 ||
      in_harm(s, self, s.world.entities[static_cast<size_t>(me)].waterlevel))
    return;
  if (t < f.blow_until) return;
  // What struck him is gone with the blow (a nail, a zombie's throw): told as from the world's
  // middle, so he looks all round, as a landing's hurt is no reason to.
  const sh::Vec3f from = f.hurt_from.back();
  if (from.x == 0 && from.y == 0 && from.z == 0) {
    if (t < f.blow_fell_t + kFell_s) return;
    f.blow_round = true;
    f.blow_yaw = f.bot.yaw;
    f.blow_from_t = t + kFelt_s;
    f.blow_until = f.blow_from_t + 3 * kRoundStep_s;
    return;
  }
  sh::Vec3f at;
  if (!blow_bearing(self, f.bot.yaw, from, at)) return;
  f.blow_round = false;
  f.blow_at = at;
  f.blow_from_t = t + kFelt_s;
  f.blow_until = f.blow_from_t + kLooked_s;
}

void blow_look(Fighter& f, const BotView& s, int me, double t) {
  if (f.bot.aiming) return;
  if (t < f.blow_from_t || t >= f.blow_until) {
    if (f.eyes_on < 0 || f.eyes_on >= s.sv.num_edicts) return;
    const sh::WorldEntity& boss = s.world.entities[static_cast<size_t>(f.eyes_on)];
    const sh::Vec3f o = s.world.entities[static_cast<size_t>(me)].origin;
    const sh::Vec3f face{boss.origin.x, boss.origin.y, boss.origin.z + kFace};
    if (boss.free || boss.modelindex <= 0 ||
        !fighter_parts::clear_line(s, {o.x, o.y, o.z + kEye}, face))
      return;
    f.bot.look = true;
    f.bot.look_at = face;
    f.bot.look_by = "boss";
    return;
  }
  f.bot.look = true;
  if (f.blow_round) {
    const int step = 1 + static_cast<int>((t - f.blow_from_t) / kRoundStep_s);
    const double way = (f.blow_yaw + static_cast<float>(step) * kRoundTurn) * (ge::core::kPi / 180);
    const sh::Vec3f o = s.world.entities[static_cast<size_t>(me)].origin;
    f.blow_at = {o.x + kLookAway * static_cast<float>(ge::core::libm::cos(way)),
                 o.y + kLookAway * static_cast<float>(ge::core::libm::sin(way)), o.z + kEye};
  }
  f.bot.look_at = f.blow_at;
  f.bot.look_by = "blow";
}

}  // namespace ge::shooterbots
