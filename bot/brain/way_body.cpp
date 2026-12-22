// A monster stood in his way that he does not fight, hit until it is out of it (way_body.hpp).
//
// ge:summary A monster in his way that he does not fight: turned to and hit until the way is clear
// ge:keywords way_body way_body_ahead doorway zombie blocked knocked-down crowd
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_body_test.cpp
#include "bot/brain/way_body.hpp"

#include <algorithm>
#include <cmath>

#include "bot/brain/launcher_fire.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kWayBodyNear = 96;     // its middle this near him flat, units: a stride and a blade
constexpr float kWayBodyReach = 80;    // a blade reaches one whose middle is this near, units
constexpr double kWayBodyMost_s = 15;  // struck this long and still up: round it, or back later
constexpr double kWayBodyLeft_s = 45;  // its ground kept out of his routes this long after that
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

float flat_to(const BotView& s, int me, int e) {
  const sh::Vec3f d =
      s.sv.edicts[static_cast<size_t>(e)].origin - s.sv.edicts[static_cast<size_t>(me)].origin;
  return std::sqrt(d.x * d.x + d.y * d.y);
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
  // The one he stands on is in his way too, and out of his sight (e2m2: fallen into the slot the
  // fiend was in, he stood on its head looking about for it until it had him).
  const int under =
      (e.flags & sh::kFlagOnGround) != 0 && alive_in_way(s, e.groundentity) ? e.groundentity : -1;
  if (e.health <= 0 || e.waterlevel > 1 || p.g == nullptr || p.climbing ||
      (p.mode != sb::PilotMode::walk && under < 0) ||
      (f.bot.target >= 0 && f.bot.target != b.ent)) {
    b.ent = -1;
    return false;
  }
  if (t < b.left_until) return false;  // given up on: his new way is walked
  // His route's next stops: from the one he heads for, as far as the reach.
  sh::Vec3f stops[3];
  int n = 0;
  for (size_t k = p.k; k < p.route.size() && n < 3; k++)
    stops[n++] = p.g->nodes[static_cast<size_t>(p.route[k])].origin;
  const int met = under >= 0 ? under : way_body_ahead(s, me, stops, n);
  if (met >= 0) {
    if (b.ent < 0 || t - b.seen_t > kWayBodyGap_s) b.since = t;
    // The one struck stays the one struck while it is up and in reach; walked off, it is let go
    // for the one that is in the way now (e3m2's zombies: he struck at one across the hall while
    // three others held him, for good).
    if (b.ent != met && (!alive_in_way(s, b.ent) || flat_to(s, me, b.ent) > kWayBodyReach))
      b.ent = met, b.struck_since = t;
    b.seen_t = t;
  }
  if (b.ent < 0 || t - b.seen_t > kWayBodyGap_s || t - b.since < kWayBodyMet_s) return false;
  if (!alive_in_way(s, b.ent)) {  // down: he walks on over it
    b.struck_since = t;
    return false;
  }
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(b.ent)];
  if (t - b.struck_since > kWayBodyMost_s) {
    b.left_until = t + kWayBodyLeft_s;
    b.left_at = d.origin;
    b.ent = -1;
    return false;
  }
  const double dx = d.origin.x - e.origin.x, dy = d.origin.y - e.origin.y;
  const double dz = (d.origin.z + (d.mins.z + d.maxs.z) * 0.5) - (e.origin.z + 22);
  const double flat = std::sqrt(dx * dx + dy * dy);
  constexpr double kDeg = 180.0 / ge::core::kPi;
  const float yaw = static_cast<float>(ge::core::libm::atan2(dy, dx) * kDeg);
  const float pitch = static_cast<float>(-ge::core::libm::atan2(dz, flat) * kDeg);
  f.bot.yaw = turned(f.bot.yaw, yaw, kWayBodyTurn);
  f.bot.pitch = turned(f.bot.pitch, pitch, kWayBodyTurn);
  cmd.angles = {f.bot.pitch, f.bot.yaw, 0};
  cmd.forward = under >= 0 ? 0 : 400;  // on it he stays where his shots reach it
  cmd.side = 0;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  if (std::fabs(std::remainder(yaw - f.bot.yaw, 360.0f)) < kWayBodyFacing)
    cmd.buttons |= sh::kButtonAttack;
  close_blow(f, s, me, t, cmd);
  b.commands++;
  return true;
}

void way_shut_body(const WayBody& b, const NavGraph& g, double t, std::vector<NavExtraLink>& shut) {
  if (t >= b.left_until) return;
  constexpr float kWide = 40, kTall = 64;  // its box and his own beside it
  for (size_t a = 0; a < g.nodes.size(); a++)
    for (int32_t j = 0; j < g.nodes[a].links; j++) {
      const NavLink& l =
          g.links[static_cast<size_t>(g.nodes[a].first_link) + static_cast<size_t>(j)];
      const sh::Vec3f d = g.nodes[static_cast<size_t>(l.to)].origin - b.left_at;
      if (std::fabs(d.x) < kWide && std::fabs(d.y) < kWide && std::fabs(d.z) < kTall)
        shut.push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
    }
}

}  // namespace ge::shooterbots
