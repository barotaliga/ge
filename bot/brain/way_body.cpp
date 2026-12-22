// A monster stood in his way that he does not fight, hit until it is out of it (way_body.hpp).
//
// ge:summary A monster in his way that he does not fight: turned to and hit until the way is clear
// ge:keywords way_body way_body_ahead doorway zombie blocked knocked-down crowd
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_body_test.cpp
#include "bot/brain/way_body.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kWayBodyNear = 96;     // its middle this near him flat, units: a stride and a blade
constexpr double kWayBodyMet_s = 0.4;  // in the way this long before he deals with it, s
constexpr double kWayBodyGap_s = 0.6;  // and out of it this long before he forgets it
constexpr float kWayBodyTurn = 5;      // the view's turn a command, degrees (360 a second)
constexpr float kWayBodyFacing = 12;   // he strikes with it this near his aim, degrees

float turned(float from, float to, float most) {
  const float d = std::remainder(to - from, 360.0f);
  return from + std::clamp(d, -most, most);
}

bool alive_in_way(const BotView& s, int e) {
  if (e <= s.sv.set.maxclients || e >= s.sv.num_edicts) return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
  return !d.free && d.health > 0 && d.solid == sh::kSolidSlidebox;
}

}  // namespace

int way_body_ahead(const BotView& s, int me, const sh::Vec3f* stops, int n) {
  sh::Vec3f from = s.sv.edicts[static_cast<size_t>(me)].origin;
  const sh::Vec3f self = from;
  for (int i = 0; i < n; i++) {
    const sh::HullTrace tr = sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, stops[i],
                                            sh::kTraceNormal, me);
    if (tr.fraction < 1 || tr.startsolid) {
      if (!alive_in_way(s, tr.ent)) return -1;
      const sh::Vec3f d = s.sv.edicts[static_cast<size_t>(tr.ent)].origin - self;
      return d.x * d.x + d.y * d.y < kWayBodyNear * kWayBodyNear ? tr.ent : -1;
    }
    from = stops[i];
  }
  return -1;
}

bool way_body(WayBody& b, Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  const sb::Pilot& p = f.bot.pilot.pilot;
  if (e.health <= 0 || e.waterlevel > 1 || p.g == nullptr || p.climbing ||
      p.mode != sb::PilotMode::walk || (f.bot.target >= 0 && f.bot.target != b.ent)) {
    b.ent = -1;
    return false;
  }
  // His route's next stops: from the one he heads for, as far as the reach.
  sh::Vec3f stops[3];
  int n = 0;
  for (size_t k = p.k; k < p.route.size() && n < 3; k++)
    stops[n++] = p.g->nodes[static_cast<size_t>(p.route[k])].origin;
  const int met = way_body_ahead(s, me, stops, n);
  if (met >= 0) {
    if (b.ent < 0 || t - b.seen_t > kWayBodyGap_s) b.since = t;
    if (b.ent != met && !alive_in_way(s, b.ent)) b.ent = met;
    b.seen_t = t;
  }
  if (b.ent < 0 || t - b.seen_t > kWayBodyGap_s || t - b.since < kWayBodyMet_s) return false;
  if (!alive_in_way(s, b.ent)) return false;  // down: he walks on over it
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(b.ent)];
  const double dx = d.origin.x - e.origin.x, dy = d.origin.y - e.origin.y;
  const double dz = (d.origin.z + (d.mins.z + d.maxs.z) * 0.5) - (e.origin.z + 22);
  const double flat = std::sqrt(dx * dx + dy * dy);
  constexpr double kDeg = 180.0 / ge::core::kPi;
  const float yaw = static_cast<float>(ge::core::libm::atan2(dy, dx) * kDeg);
  const float pitch = static_cast<float>(-ge::core::libm::atan2(dz, flat) * kDeg);
  f.bot.yaw = turned(f.bot.yaw, yaw, kWayBodyTurn);
  f.bot.pitch = turned(f.bot.pitch, pitch, kWayBodyTurn);
  cmd.angles = {f.bot.pitch, f.bot.yaw, 0};
  cmd.forward = 400;
  cmd.side = 0;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  if (std::fabs(std::remainder(yaw - f.bot.yaw, 360.0f)) < kWayBodyFacing)
    cmd.buttons |= sh::kButtonAttack;
  b.commands++;
  return true;
}

}  // namespace ge::shooterbots
