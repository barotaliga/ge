// ge:summary The bot: senses, the pilot's command, the view on a contact, the axes under the view
// ge:keywords bot bot_init bot_source bot_next aim hold release look watch pre-aim
// ge:skill shooterbots bots
// ge:test tests/shooterbots_senses_test.cpp
#include "bot/brain/bot.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "bot/brain/intercept.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "prof/zones.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

namespace {

float unwrap(float deg, float near) {
  float d = deg - near;
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return near + d;
}

float wrap(float deg) { return unwrap(deg, 0); }

// A new contact this near the view (degrees) was pre-aimed at.
constexpr float kPreAim = 5;
// The one in hand out of sight this long is a new sighting when he shows again, s.
constexpr double kResight_s = 0.3;
// An enemy lost from sight is followed along his course this long (`corner`): a person's eye
// carries on a reaction's worth before it sees him gone, then waits where he went.
constexpr double kLostCarry_s = 0.2;
// The one in hand, in sight, is kept over another in sight unless that one is this much nearer
// (his distance over the other's): a player stays on whom he is shooting, and a wide view brings
// others into it all the time.
constexpr float kSwitchNearer = 2;

constexpr double kCalmBand = 25;    // degrees the view may lie off the way it walks, still
constexpr double kCalmTurn = 180;   // degrees a second it turns past the band
constexpr double kCalmAbout = 360;  // and for an about-face
// Nothing in sight any more, the view goes back to the way (or over to a spot watched) this many
// degrees a second: a hand's pace, not the aim's flick. Measured on e1m2 (se-people on the bots'
// recordings): the view turns 103 degrees a second on average, 7 % of it past 360 (people 107 and
// 6 %; the aim's flick back gave 162 and 14 %); at 180 the bots fought less (frags -0.9 a minute).
constexpr double kBackTurn = 360;
constexpr double kLedgeTurn = 480;  // the view turned onto a ledge's way at this, degrees/s
// `paceback`: the hand's stroke back to the way this much slower than its aim's (Fitts time).
constexpr double kBackPace = 2.0;
// `retreatrun`: a player coming on faster than this is chasing, units/s.
constexpr double kChasing = 100;
// `noback`: roaming, a player more than this far off the way walked is not aimed at, degrees.
constexpr float kFrontOnly = 100;

bool walking_mode(PilotMode pm) {
  return pm == PilotMode::walk || pm == PilotMode::idle || pm == PilotMode::wait ||
         pm == PilotMode::ride || pm == PilotMode::arrived;
}
// ON HIS WAY past a player off behind it (`noback`, `retreatrun`, `letgo`): one who stands, his way
// done or waited on, turns to whoever is there, and a monster is always turned to (it does not pass
// by: e4m3's zombies threw at the back of one who stood at his goal until he died).
bool way_first(PilotMode pm, const Contact& c, int players) {
  return (pm == PilotMode::walk || pm == PilotMode::ride) && c.ent <= players;
}
constexpr double kCalmDrift = 3;      // degrees a second of the hand's drift, at most
constexpr float kCalmAhead = 320;     // units on along the route the calm view looks at
constexpr float kCalmVelSpeed = 150;  // (`calmvel`) past this, units/s, the calm view on the run
constexpr double kCalmVelBand = 8;    // and held within this of it, degrees
constexpr float kLookTurnMax = 60;    // (`lookturn`) the calm look this near the walk at most
// (`viewbook`) people's view at a spot read off this many frames at least, this consistent
// (hundredths of the mean resultant length), moving past this, units/s.
constexpr int32_t kBookFrames = 30, kBookConsistency = 50;
constexpr float kBookSpeed = 150;
// The glance (bot.hpp `glance`): how often, how far round, what counts as open, how long held.
constexpr double kGlanceMin_s = 1.2, kGlanceSpread_s = 1.3;
constexpr float kGlanceSide = 75, kGlanceBack = 120;
constexpr float kGlanceReach = 2048, kGlanceOpen = 400;
constexpr double kGlanceHold_s = 0.4;
constexpr double kGlanceBand = 5;  // degrees: the glance looks right at its side
// The item's glance (bot.hpp `item_glance`): held this long once on the spot (people's look at a
// key spot passed: p50 0.08 s within 20 degrees of it, p90 0.5; the spot on the screen is what
// tells), and offered spots already this near the view's yaw are left to the run.
constexpr double kItemGlanceHold_s = 0.25;
constexpr double kItemGlanceAhead = 50;
constexpr double kItemGlanceShort = 35;  // the swipe stops this short of the spot, degrees
// The sound's swipe (bot.hpp `listen`): a sound this fresh is swiped at, unless its maker was seen
// this recently this near it, or the view is already within `kSoundAhead` degrees of it.
constexpr double kSoundFresh_s = 0.25, kSoundKnown_s = 3;
constexpr float kSoundSame = 300;
constexpr double kSoundAhead = 30;

// The calm view's strokes take this many times a turn meant's (THE MOUSE HAND, bot.hpp): people
// look round at ease while they walk and jump, and turn fast onto an enemy or about.
constexpr double kCalmPace = 1.15;
constexpr double kCalmPitchTol = 6;  // the calm view's pitch is put right past this, degrees
constexpr double kSwimBand = 20;     // a swimmer's view may lie this far off the swim, degrees
// Off the aim (the calm view, a hop's sweeps, a swim), a stroke the other way waits until the one
// under way is this far done: slowed to a quarter of its mean, the view never snaps round (a hop's
// side switch reversed it at speed; people's view reverses 0.09 times a second).
constexpr double kTurnBackAtEase = 0.9;
// `keyswap`: a hop's sweep turns back with its key, the stroke under way cut short this far into it
// (a reversal meant, not a correction at ease).
constexpr double kSwapTurnBack = 0.3;
constexpr double kGameTol = 3;  // a view the game set is near enough this close, degrees
// A rocket jump's shot (pilot.hpp `shot_pitch`): the hand's stroke down onto its pitch starts
// its Fitts time onto a target this wide (degrees) and a little more (s) before the shot, so it
// lands as the jump goes; the shot itself fires at the jump's pitch exactly.
constexpr double kShotWidth = 4, kShotSpare_s = 0.04;
// And the shot waits until the view is this near the jump's, degrees (yaw, pitch).
constexpr double kShotReadyYaw = 12, kShotReadyPitch = 6;

// `handarc`: a sweep climbs or drops between these many degrees a degree across (people's
// recordings hold one sweep in thirty dead level); a turn faster than `kArcSweep` degrees/s is a
// sweep. A sweep onto an aim has none: the eye is on the target (with it, -5 frags a match head to
// head on dm2). The arc reaches the view a mouse count at a time (`kArcCount` degrees).
constexpr double kArcLeast = 0.002, kArcSteep = 0.1, kArcSweep = 30, kArcCount = 0.3, kArcOff = 1.5,
                 kArcSum = 8;

}  // namespace

float hand_arc(Bot& b, float dyaw, double dt) {
  if (!b.handarc || b.aiming || dt <= 0) return 0;
  const double rate = dyaw / dt;
  const int side = rate > kArcSweep ? 1 : rate < -kArcSweep ? -1 : 0;
  if (side != 0 && side != b.arc_side) {
    b.arc_side = side;
    // Off level, the next sweep's arc comes back to it, as an arm's does.
    double way = core::range(b.arc_rng, -1, 1) < 0 ? -1 : 1;
    if (std::fabs(b.pitch) > kArcOff) way = (b.pitch > 0) == (side > 0) ? -1 : 1;
    b.arc_slope = static_cast<float>(way * core::range(b.arc_rng, kArcLeast, kArcSteep));
  }
  if (side == 0) return 0;
  b.arc_rest += b.arc_slope * dyaw;
  const auto moved = static_cast<float>(std::trunc(b.arc_rest / kArcCount) * kArcCount);
  b.arc_rest -= moved;
  // Summed over a match the arcs must not carry the view past where the hand can put it back: its
  // own pitch stops at 88 degrees, and a bot whose arcs had come to 45 looked 43 down at most, not
  // at its feet (hangar2: eight minutes ready for a rocket jump). Past `kArcSum` they bend back.
  if (std::fabs(b.arc_pitch + moved) > kArcSum && b.arc_pitch * moved > 0) {
    b.arc_slope = -b.arc_slope;
    b.arc_rest = -b.arc_rest;
    return -moved;
  }
  return moved;
}

namespace {

// The view a step on through the mouse hand toward `want` (yaw, pitch; yaw unwrapped near the
// view): close enough within `tol_x`, `tol_y` degrees, the target `width` degrees across, a shot
// due in `due` s, strokes at `pace` of a turn meant, leading the target when `lead`.
void hand_step(Bot& b, const double want[2], double dt, double tol_x, double tol_y, double width,
               double due, double pace, bool lead, double out[2]) {
  // The hand follows a view something else turned (a jump's air control, the swim's view).
  if (std::fabs(b.hand.x() + b.yaw) > 0.01 ||
      std::fabs(b.hand.y() + (b.pitch - b.arc_pitch)) > 0.01) {
    b.hand.reset(-b.yaw, -b.pitch);
    b.arc_pitch = 0;
  }
  ai::MouseWant w;
  w.x = -want[0];
  w.y = -(want[1] - b.arc_pitch);
  w.tol_x = tol_x;
  w.tol_y = tol_y;
  w.width = width;
  w.due_s = due;
  w.pace = pace;
  w.lead = lead;
  if (!b.aiming) w.turn_back = b.turn_back_now >= 0 ? b.turn_back_now : kTurnBackAtEase;
  double x = 0, y = 0;
  b.hand.step(dt, w, x, y);
  b.arc_pitch += hand_arc(b, static_cast<float>(-x - b.yaw), dt);
  out[0] = -x;
  out[1] = std::fmax(-70.0, std::fmin(80.0, -y + b.arc_pitch));
}

// A HOP'S KEYS IN THE AIR under a view the pilot did not press (the aim's `aimhop`, the hand's or
// a spot watched `airkeys`): of the key sets allowed (0 forward, clockwise by 45 degrees; -1 none),
// the one whose air move (pmove's air accelerate: the wish's share along the velocity capped at
// 30) leaves the velocity best: the most speed, less `kAirTurnCost` a degree it lies past
// `kAirBand` off the hop's way, plus `kAirCurve` a degree it bends toward `curve` (the side the
// pilot holds: a flight kept curving, not let go into a plain arc, which an enemy's aim reads
// exactly; dm2 head to head: -5.6 a match without the curve, +4.6 with it). The set held last is
// kept unless another beats it by `kAirKeep`.
constexpr double kAirBand = 15, kAirTurnCost = 0.5, kAirKeep = 0.3, kAirCurve = 0.3;
// `airview`: the hop's view in the air this far toward the turn off the velocity, degrees, once
// the flight is past this speed, units/s.
constexpr float kAirViewLead = 2, kAirViewSpeed = 100;
// The hop's air view this soon after a copied start named "lift" (bot.hpp since_recipe_s), s.
constexpr float kLiftName_s = 0.2f;
// `hopturn`: the lead, degrees: the hand strokes on and the air turns at people's rate.
constexpr float kHopTurnLead = 6;
// `hoppitch`: the hop's air view pitched this share of the velocity's own pitch, at most this far
// (up on the jump, down on the fall, a little), degrees; put right past this, degrees.
constexpr float kHopPitchShare = 0.3f, kHopPitchMost = 8, kHopPitchTol = 1;
// `hopland`: the hop's air view put right past this off the pilot's want, degrees.
constexpr double kHopLandTol = 0.5;
// `airturn`: with the hop's aim past `kAirTurnFrom` degrees off the velocity on the side held, the
// view led `kAirTurnGain` of a degree more a degree past it, up to `kAirTurnMost`: the want moves
// ahead of the velocity, so the hand strokes and the air turns (the want on the velocity alone
// turns only as the view does: a stall the hand's tolerance holds at a crawl).
constexpr float kAirTurnFrom = 20, kAirTurnGain = 0.5f, kAirTurnMost = 15;
// and the keys chosen for the view this many commands on, when a key pressed now goes down.
constexpr float kKeyLand = 1.5f;
// `circleview`: a circle jump's view this far ahead of the velocity into the turn, degrees.
constexpr float kCircleViewLead = 12;
// `airwall`: each set's velocity looked along this far ahead, s, and a look all walled charged
// this.
constexpr double kWallLook_s = 0.4, kWallCost = 60;
// `airwalk`: a walk in the air pressed by the air's sets past this speed, units/s.
constexpr float kAirWalkSpeed = 100;

// `airwall`: where the flight is (its server, its origin, its slot), to charge a set whose velocity
// runs into a wall or a player within `kWallLook_s`; null: no look.
struct AirWall {
  const Server* sv = nullptr;
  Vec3f at;
  int me = 0;
  // `airarc`: each set FLOWN held through the look (the air move a command, the way traced each
  // `kArcTrace` commands, the velocity clipped along a wall it meets) and scored by the speed it
  // keeps, not its velocity of one command run straight on: a set that turns the flight clear of a
  // corner beats none, which meets the wall square.
  bool arc = false;
};
// `airarc`: the look's way traced every this many commands, and the look, s (a set is judged as
// held through it, which undervalues none now and a turn later: the shorter the look, the less;
// 0.15-0.4 s all halved the wall hits on dm2, 0.15 kept the most speed).
constexpr int kArcTrace = 4;
constexpr double kArcLook_s = 0.15;

// On the GROUND (`ground`: `circlekeys`, a circle jump's curve), friction first (`friction` a
// second of the speed, at least `stopspeed`'s) and the wish's share along the velocity capped at
// maxspeed.
int aim_air_set(Vec3f v, float view_yaw, float way_yaw, float maxspeed, float accel, double dt,
                int held, uint8_t allowed = 0xff, int curve = 0, const AirWall* wall = nullptr,
                const MoveSettings* ground = nullptr) {
  if (ground != nullptr) {
    const double sp = std::sqrt(static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y);
    if (sp > 1) {
      const double drop = std::fmax(sp, static_cast<double>(ground->stopspeed)) *
                          static_cast<double>(ground->friction) * dt;
      const double k = std::fmax(0.0, sp - drop) / sp;
      v = {static_cast<float>(v.x * k), static_cast<float>(v.y * k), v.z};
    }
  }
  const double cap = ground != nullptr ? static_cast<double>(maxspeed) : 30.0;
  const double h0 =
      core::libm::atan2(static_cast<double>(v.y), static_cast<double>(v.x)) * (180 / core::kPi);
  const auto off_way = [&](double vx, double vy) {
    const double h = core::libm::atan2(vy, vx) * (180 / core::kPi);
    double e = h - way_yaw;
    while (e > 180) e -= 360;
    while (e < -180) e += 360;
    e = std::fabs(e) - kAirBand;
    return e > 0 ? e : 0.0;
  };
  const auto score = [&](double vx, double vy) {
    double sc = std::sqrt(vx * vx + vy * vy) - kAirTurnCost * off_way(vx, vy);
    if (curve != 0) {
      // The curve the side held turns (the right side clockwise), worth `kAirCurve` a degree: a
      // flight kept bending, not let go into a plain arc.
      double d = core::libm::atan2(vy, vx) * (180 / core::kPi) - h0;
      while (d > 180) d -= 360;
      while (d < -180) d += 360;
      sc += kAirCurve * (-d * curve);
    }
    if (wall != nullptr) {
      // The velocity flown on `kWallLook_s` (level: the arc's drop left out) with the player's box:
      // the share of it short of a wall or a body, charged `kWallCost` a whole look.
      const Vec3f to{wall->at.x + static_cast<float>(vx * kWallLook_s),
                     wall->at.y + static_cast<float>(vy * kWallLook_s), wall->at.z};
      const HullTrace tr =
          trace_move(*wall->sv, wall->at, kPlayerMins, kPlayerMaxs, to, 0, wall->me);
      sc -= kWallCost * (1.0 - static_cast<double>(tr.fraction));
    }
    return sc;
  };
  const double reach = static_cast<double>(accel) * maxspeed * dt;
  if (wall != nullptr && wall->arc && ground == nullptr) {
    // (`airarc`) The set held for the look: its wish fixed in the world (the view held), the
    // velocity turning under it; a wall met takes the velocity's part into it.
    // NOLINTNEXTLINE(bugprone-incorrect-roundings): positive, the bits held by the bot's digests
    const int steps = static_cast<int>(kArcLook_s / dt + 0.5);
    const auto flown = [&](int k) {
      double wx = 0, wy = 0;
      if (k >= 0) {
        const double a = (view_yaw - 45.0 * k) * (core::kPi / 180);
        wx = core::libm::cos(a);
        wy = core::libm::sin(a);
      }
      double vx = v.x, vy = v.y;
      Vec3f from = wall->at;
      double px = from.x, py = from.y;
      double first_vx = 0, first_vy = 0;
      for (int i = 1; i <= steps; i++) {
        if (k >= 0) {
          const double add = cap - (vx * wx + vy * wy);
          if (add > 0) {
            const double sp = add < reach ? add : reach;
            vx += sp * wx;
            vy += sp * wy;
          }
        }
        if (i == 1) {
          first_vx = vx;
          first_vy = vy;
        }
        px += vx * dt;
        py += vy * dt;
        if (i % kArcTrace != 0 && i != steps) continue;
        const Vec3f to{static_cast<float>(px), static_cast<float>(py), from.z};
        const HullTrace tr = trace_move(*wall->sv, from, kPlayerMins, kPlayerMaxs, to, 0, wall->me);
        if (tr.fraction < 1 && !tr.startsolid) {
          const double nx = tr.plane.normal.x, ny = tr.plane.normal.y;
          const double into = vx * nx + vy * ny;
          if (into < 0) {
            vx -= into * nx;
            vy -= into * ny;
          }
          px = tr.endpos.x;
          py = tr.endpos.y;
        }
        from = {static_cast<float>(px), static_cast<float>(py), from.z};
      }
      // The speed kept, less the turn off the way at the look's end, and the curve of the
      // command itself.
      double sc = std::sqrt(vx * vx + vy * vy) - kAirTurnCost * off_way(vx, vy);
      if (curve != 0) {
        double d = core::libm::atan2(first_vy, first_vx) * (180 / core::kPi) - h0;
        while (d > 180) d -= 360;
        while (d < -180) d += 360;
        sc += kAirCurve * (-d * curve);
      }
      return sc;
    };
    int best = -1;
    double best_score = flown(-1);
    double held_score = held < 0 ? best_score : -1e30;
    for (int k = 0; k < 8; k++) {
      if (((allowed >> k) & 1u) == 0) continue;
      const double sc = flown(k);
      if (k == held) held_score = sc;
      if (sc > best_score) {
        best_score = sc;
        best = k;
      }
    }
    return held_score + kAirKeep >= best_score ? held : best;
  }
  int best = -1;
  double best_score = score(v.x, v.y);
  double held_score = held < 0 ? best_score : -1e30;
  for (int k = 0; k < 8; k++) {
    if (((allowed >> k) & 1u) == 0) continue;
    const double a = (view_yaw - 45.0 * k) * (core::kPi / 180);
    const double wx = core::libm::cos(a), wy = core::libm::sin(a);
    const double add = cap - (v.x * wx + v.y * wy);
    double vx = v.x, vy = v.y;
    if (add > 0) {
      const double sp = add < reach ? add : reach;
      vx += sp * wx;
      vy += sp * wy;
    }
    const double sc = score(vx, vy);
    if (k == held) held_score = sc;
    if (sc > best_score) {
      best_score = sc;
      best = k;
    }
  }
  return held_score + kAirKeep >= best_score ? held : best;
}

// `hopside`: the strafe key alone in a hop's air, the side the view turns toward (the mouse moving
// right: the right key, set 2; left: set 6), past `kTurnSeen` degrees a command; a still view keeps
// the side held (`held`), else the pilot's.
constexpr float kTurnSeen = 0.05f;
uint8_t side_by_turn(float turn, int held, int pilot_side) {
  if (turn < -kTurnSeen) return 1u << 2;
  if (turn > kTurnSeen) return 1u << 6;
  if (held == 2 || held == 6) return static_cast<uint8_t>(1u << held);
  return pilot_side > 0 ? 1u << 2 : pilot_side < 0 ? 1u << 6 : (1u << 2) | (1u << 6);
}

// `aimstrafe`: a hop's air under the aim strafes the way the aim turns (the maintainer: "strafe in
// the aiming direction, never turn against the strafe"): the side key of the view's turn, swapped
// once the aim swings back past `kAimSwapTurn` degrees a command (a still aim keeps the side held,
// the pilot's at first). Let go (no key: the flight coasts until the aim allows it again) while
// the key's wish lies more than `kAimStrafeBrake` degrees past square to the velocity (the view
// that far ahead of it on its side: the key brakes hard, the velocity only slowly catching the
// view), or while its flight, the key held, meets a wall `kAimStrafeWall` s sooner than with none.
constexpr float kAimSwapTurn = 0.2f;
constexpr double kAimStrafeBrake = 30, kAimStrafeWall = 0.1;
int aim_strafe_set(Bot& b, float turn, int pilot_side, Vec3f v, float view_yaw, float maxspeed,
                   float accel, double dt, const AirWall* wall) {
  const int turn_side = turn < -kAimSwapTurn ? 1 : turn > kAimSwapTurn ? -1 : 0;
  if (turn_side != 0)
    b.aim_side = turn_side;
  else if (b.aim_side == 0)
    b.aim_side = turn < 0 ? 1 : turn > 0 ? -1 : pilot_side >= 0 ? 1 : -1;
  const int k = b.aim_side > 0 ? 2 : 6;
  const double sp = std::sqrt(static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y);
  if (sp < kAirViewSpeed) return k;
  const double wish = view_yaw - 45.0 * k;
  const double wx = core::libm::cos(wish * (core::kPi / 180));
  const double wy = core::libm::sin(wish * (core::kPi / 180));
  // The wish past square to the velocity: cos(90 + past) = -along.
  const double along = (v.x * wx + v.y * wy) / sp;
  if (along < -core::libm::sin(kAimStrafeBrake * (core::kPi / 180))) return -1;
  if (wall == nullptr) return k;
  // The flight with the key held (the view held, the velocity curving under it) and with none,
  // each flown `kWallLook_s` and traced every `kArcTrace` commands: when it meets a wall.
  const double reach = static_cast<double>(accel) * maxspeed * dt;
  // NOLINTNEXTLINE(bugprone-incorrect-roundings): positive, the bits held by the bot's digests
  const int steps = static_cast<int>(kWallLook_s / dt + 0.5);
  const auto meets = [&](bool held) {
    double vx = v.x, vy = v.y, px = wall->at.x, py = wall->at.y;
    Vec3f from = wall->at;
    for (int i = 1; i <= steps; i++) {
      if (held) {
        const double add = 30.0 - (vx * wx + vy * wy);
        if (add > 0) {
          const double a = add < reach ? add : reach;
          vx += a * wx;
          vy += a * wy;
        }
      }
      px += vx * dt;
      py += vy * dt;
      if (i % kArcTrace != 0 && i != steps) continue;
      const Vec3f to{static_cast<float>(px), static_cast<float>(py), from.z};
      const HullTrace tr = trace_move(*wall->sv, from, kPlayerMins, kPlayerMaxs, to, 0, wall->me);
      if (tr.fraction < 1 && !tr.startsolid) return i * dt;
      from = to;
    }
    return kWallLook_s * 2;
  };
  return meets(true) + kAimStrafeWall < meets(false) ? -1 : k;
}

// `leadwall`: a target's way across slid along the walls (intercept.hpp `SlideAcross`): the
// player's box traced a step up (stairs are climbed), and what is left past a wall projected along
// it, twice, as the move bumps.
struct LeadWall {
  const Server* sv = nullptr;
  int ent = 0;  // the target, passed through
};
Vec3f lead_slide(const void* ctx, Vec3f from, Vec3f to) {
  const LeadWall& w = *static_cast<const LeadWall*>(ctx);
  constexpr float kUp = 18;  // the move's step
  Vec3f a{from.x, from.y, from.z + kUp};
  Vec3f b{to.x, to.y, from.z + kUp};
  for (int bump = 0; bump < 2; bump++) {
    const HullTrace tr = trace_move(*w.sv, a, kPlayerMins, kPlayerMaxs, b, kTraceNoMonsters, w.ent);
    if (tr.startsolid) return to;  // no room a step up: on as before
    if (tr.fraction >= 1) return {b.x, b.y, to.z};
    const Vec3f n = tr.plane.normal;
    Vec3f left{b.x - tr.endpos.x, b.y - tr.endpos.y, 0};
    const float into = left.x * n.x + left.y * n.y;
    left = {left.x - n.x * into, left.y - n.y * into, 0};
    a = tr.endpos;
    b = {a.x + left.x, a.y + left.y, a.z};
  }
  const HullTrace tr = trace_move(*w.sv, a, kPlayerMins, kPlayerMaxs, b, kTraceNoMonsters, w.ent);
  return {tr.endpos.x, tr.endpos.y, to.z};
}

// `circlekeys`: a circle jump's curve on the ground pressed under the view the keys land under
// (`land_yaw`): the set the ground move carries furthest on round the hop's way, bending to the
// curve's side, charged for a wall as the air's (`airwall`); held as the air's set is.
void circle_keys(Bot& b, const Server& sv, const Edict& self, int me, float land_yaw, int msec,
                 MoveCmd& cmd) {
  const Pilot& hp = b.pilot.pilot;
  const float ms = self.maxspeed > 0 ? self.maxspeed : sv.set.move.maxspeed;
  const AirWall wall{&sv, self.origin, me, b.airarc};
  b.air_set = aim_air_set(self.velocity, land_yaw, hp.hop_aim_yaw, ms, sv.set.move.accelerate,
                          msec / 1000.0, b.air_set, 0xff, hp.circle_side,
                          b.airwall ? &wall : nullptr, &sv.set.move);
  const int k = b.air_set;
  cmd.forward = k == 7 || k == 0 || k == 1 ? 400 : k >= 3 && k <= 5 ? -400 : 0;
  cmd.side = k >= 1 && k <= 3 ? 400 : k >= 5 && k <= 7 ? -400 : 0;
  b.stats.circle_keys++;
}

MoveCmd bot_next(void* ctx, const Server& sv, int slot, int msec) {
  GE_ZONE("bots");
  Bot& b = *static_cast<Bot*>(ctx);
  const int me = slot + 1;
  const Edict& self = sv.edicts[static_cast<size_t>(me)];
  ai::Why* why = b.pilot.why ? b.pilot.why->follow(slot, b.pilot.command) : nullptr;

  client_view(sv, me, b.view);
  sense(b.senses, sv, b.view, me, {b.pitch, b.yaw, 0}, sv.time, why);

  // The pilot's command, with its own trace (pilot_next advances the command count). Under the
  // mouse hand a rocket jump's shot waits for the hand's view (pilot.hpp `shot_hand`).
  b.pilot.pilot.shot_hand = b.mouse && b.aim.mouse;
  b.pilot.pilot.no_circle = b.circleaim && b.aiming;
  MoveCmd cmd = pilot_source(b.pilot).next(&b.pilot, sv, slot, msec);
  const float pilot_yaw = b.pilot.pilot.yaw;
  // Swimming (`pools`), the pilot's wish is pressed again under another view in three dimensions:
  // its pitch dives and rises; not while it backs out of a pit (escape.hpp: its keys are the
  // proof's, under the view it shoots with).
  const Vec3f pilot_view = cmd.angles;
  const bool swim3d = b.pools && self.waterlevel >= 2 && !b.pilot.pilot.escaping;
  b.stats.commands++;

  const Vec3f eye{self.origin.x, self.origin.y, self.origin.z + b.senses.set.view_height};
  const Contact* c = freshest(b.senses, eye);
  if (b.keep && b.aiming && c && c->ent != b.target && c->visible) {
    for (const Contact& k : b.senses.contacts) {
      if (k.ent != b.target || !k.visible) continue;
      const auto from_eye = [&](const ai::Memory& m) {
        return Vec3f{static_cast<float>(m.x) - eye.x, static_cast<float>(m.y) - eye.y,
                     static_cast<float>(m.z) - eye.z};
      };
      const Vec3f to_k = from_eye(k.seen), to_c = from_eye(c->seen);
      if (dot(to_k, to_k) <= kSwitchNearer * kSwitchNearer * dot(to_c, to_c)) {
        c = &k;
        b.stats.kept++;
      }
    }
  }
  bool fresh = c && ai::known(c->seen) && (c->visible || ai::age(c->seen, sv.time) <= b.aim.hold_s);
  // (`noback`, M18r.md 0w) Roaming on its way, a player off behind it is not turned to: the view
  // stays on the way walked (the back key is a chased fight's, not a walk's).
  if (fresh && b.aim_front_only && !b.aiming &&
      way_first(b.pilot.pilot.mode, *c, sv.set.maxclients)) {
    const double dx = c->seen.x - eye.x, dy = c->seen.y - eye.y;
    const double to = core::libm::atan2(dy, dx) * (180 / core::kPi);
    if (std::fabs(wrap(static_cast<float>(to) - pilot_yaw)) > kFrontOnly) fresh = false;
  }
  // (`retreatrun`, M18r.md 0w) Backing off, one off behind the way walked who is not coming on is
  // not fired at: the bot runs for what it went for, facing its way (the back key is for a
  // chaser).
  if (fresh && b.run_front_only && way_first(b.pilot.pilot.mode, *c, sv.set.maxclients)) {
    const double dx = c->seen.x - eye.x, dy = c->seen.y - eye.y;
    const double to = core::libm::atan2(dy, dx) * (180 / core::kPi);
    const double d = std::sqrt(dx * dx + dy * dy);
    const double coming = d > 1 ? -(c->course.x * dx + c->course.y * dy) / d : 0;
    if (coming < kChasing && std::fabs(wrap(static_cast<float>(to) - pilot_yaw)) > kFrontOnly)
      fresh = false;
  }
  // (`letgo`, M18r.md 0w) The hold on one lost from sight goes once he lies off behind
  // the way walked: a person turns back to his way, not walks it backwards watching a corner.
  if (fresh && b.hold_front_only && b.aiming && !c->visible &&
      way_first(b.pilot.pilot.mode, *c, sv.set.maxclients)) {
    const double dx = c->seen.x - eye.x, dy = c->seen.y - eye.y;
    const double to = core::libm::atan2(dy, dx) * (180 / core::kPi);
    if (std::fabs(wrap(static_cast<float>(to) - pilot_yaw)) > kFrontOnly) fresh = false;
  }
  // On a ladder the view is the climb's: turned off its face (to aim, or to a spot watched) he
  // stops climbing and slides along its foot (base2's trench held him there for good).
  if (b.pilot.pilot.climbing || b.foes_wait) fresh = false;
  // Nor at a jump over lava or slime, lined up and run at: a person looks where he jumps. Run at
  // with the view on a foe, the keys under it went by eighths of a turn and never held the line
  // (boss1's pillar in the boss's room: up and down it, and in). A monster only: another player is
  // kept in view over the lava as well (dm4 lost a tenth of its fights' damage otherwise).
  if (fresh && b.pilot.pilot.harm_jump && leaping_mode(b.pilot.pilot.mode) &&
      c->ent > sv.set.maxclients)
    fresh = false;
  // A jump lined up, run at and flown is the pilot's view: a spot watched waits (`leaping_mode`).
  // And so is the walk along a ledge with a deep fall beside it.
  if (leaping_mode(b.pilot.pilot.mode) || b.pilot.pilot.ledge) b.look = false;
  double want[2];
  bool back_stroke = false;  // (`paceback`) the view back to the way by the hand's own stroke
  if (fresh) {
    // The lead for the hands' lag (`aim.lead_s`): the mouse hand leads its own strokes by the
    // target's motion over each stroke's time (ai/mouse.hpp), so none is added for it.
    const float hand_lead = b.mouse && b.aim.mouse ? 0.f : b.aim.lead_s;
    // Lost from sight, his course is followed a moment only (`corner`): no wall is seen through.
    const double age = ai::age(c->seen, sv.time);
    const double head = (b.corner && !c->visible ? std::fmin(age, kLostCarry_s) : age) + hand_lead;
    {
      const Vec3f to = Vec3f{static_cast<float>(c->seen.x), static_cast<float>(c->seen.y),
                             static_cast<float>(c->seen.z)} -
                       eye;
      b.aim_dist = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
    }
    // The network's part, in the air only: a player's arc does not change in a round trip, but
    // on the ground a strafer's steps do, and a lead of the round trip on them (measured on top
    // of the hands' own) swings the aim wider than it gains (se-team at 200 ms: none on the
    // ground keeps a strong aim at its LAN rate).
    const double net = b.shot_speed > 0 || !b.rewound ? b.lag_s : 0;
    MovingTarget m;
    m.at = {static_cast<float>(c->seen.x), static_cast<float>(c->seen.y),
            static_cast<float>(c->seen.z) + b.aim_up};
    m.velocity = c->course;
    if (b.leadarc && b.shot_speed > 0) m.turn = c->turn;  // (`leadarc`: a hopper's curve)
    const LeadWall lead_wall{&sv, c->ent};
    if (b.leadwall && c->ent >= 1 && c->ent <= sv.set.maxclients) {
      m.slide = lead_slide;
      m.slide_ctx = &lead_wall;
    }
    if (b.target_arc && c->ent >= 1 &&
        c->ent <= sv.set.maxclients) {  // a player falls; a monster flies
      const Vec3f down{m.at.x, m.at.y, m.at.z - 4096};
      const HullTrace tr = trace_move(sv, m.at, {}, {}, down, kTraceNoMonsters, c->ent);
      m.floor_z = tr.endpos.z + 24;
      m.airborne = m.at.z - m.floor_z > 4;
    }
    const double lead = head + (m.airborne ? net : 0);
    // From where its own eye will be when the hands have caught up (`selfaim`).
    const Vec3f look_from = b.selfaim ? eye + self.velocity * hand_lead : eye;
    float yaw = 0, pitch = 0;
    Vec3f at = mover_at(m, lead);
    if (b.shot_speed > 0) {
      Shot shot;
      shot.speed = b.shot_speed;
      shot.lob = b.lob;
      const Vec3f muzzle = b.lob ? self.origin : eye;
      Intercept ic = intercept(muzzle, m, lead, shot, b.intercepts);
      if (b.leadmean && b.shot_speed > 0) {
        // THE DODGER'S MIDDLE (`leadmean`): led on his course for a short flight, on his drift
        // (the course averaged over `kDrift_s`) for one that long or more: a person dodging turns
        // back every 0.3-0.5 s, so the course of now misses after his next turn.
        const double w = std::fmin(1.0, (lead + ic.flight_s) / static_cast<double>(kDrift_s));
        m.velocity = c->course + (c->drift - c->course) * static_cast<float>(w);
        ic = intercept(muzzle, m, lead, shot, b.intercepts);
      }
      at = ic.at;
      at.z += b.aim_dz;
      aim_angles(look_from, at, yaw, pitch);
      if (ic.lobbed) {
        double flight = 0;
        lob_pitch(muzzle, at, shot, pitch, flight);  // the arc's pitch onto the aimed point
      }
    } else {
      at.z += b.aim_dz;
      aim_angles(look_from, at, yaw, pitch);
    }
    if (!b.aiming) {
      // Acquired: the hands start from where the view is, so the turn waits their reaction.
      const std::array<double, 2> from{b.yaw, b.pitch};
      b.aim_hands.reset(from);
      b.strafe = b.pilot.pilot.set.strafe;
      b.hop = b.pilot.pilot.set.hop;
      b.pilot.pilot.set.strafe = false;
      if (!b.aimhop) b.pilot.pilot.set.hop = false;  // (`aimhop`: the hop goes on under the aim)
    }
    const bool resight = c->ent == b.target && sv.time - b.target_seen_at > kResight_s;
    if (c->visible && (!b.aiming || c->ent != b.target || resight) && b.aim.react_med > 0) {
      // A new sighting (another enemy, or this one back after a while out of sight): the
      // reaction drawn for it, of which the hands' lag is the last part. One the view was already
      // on (pre-aimed at a doorway, say) is taken in half the time.
      double r = draw_reaction(b.aim, core::next(b.react_rng));
      const float dy = wrap(yaw - b.yaw), dp = pitch - b.pitch;
      const bool pre = dy * dy + dp * dp <= kPreAim * kPreAim;
      if (pre) {
        r *= 0.5;
        b.stats.pre_aimed++;
      }
      b.stats.reactions++;
      b.stats.react_s += r;
      b.react_until = sv.time + r;
      // The hands' own lag makes up the reaction's last part; the mouse hand has none (its
      // stroke's time is on top, as a person's is).
      b.freeze_until = sv.time + r - (b.mouse && b.aim.mouse ? 0 : b.aim.hands[0].delay_s);
      b.freeze_view[0] = b.yaw;
      b.freeze_view[1] = b.pitch;
      if (why) {
        why->decide("react");
        why->fact("reaction_s", r);
        why->choose(pre ? "pre-aimed" : "react",
                    pre ? "the view already on him" : "a new sighting");
      }
    }
    b.aiming = true;
    b.target = c->ent;
    if (c->visible) b.target_seen_at = sv.time;
    want[0] = unwrap(yaw, b.yaw);
    want[1] = pitch + b.climb;
    if (sv.time < b.freeze_until) {
      want[0] = b.freeze_view[0];
      want[1] = b.freeze_view[1];
    }
    if (c->visible)
      b.stats.aiming++;
    else
      b.stats.holding++;
    if (why) {
      why->decide("aim");
      why->fact("ent", c->ent);
      why->fact("age", ai::age(c->seen, sv.time));
      why->choose(c->visible ? "track" : "hold",
                  c->visible ? "a contact in sight" : "where it was, carried along");
    }
  } else {
    want[0] = unwrap(pilot_yaw, b.yaw);
    want[1] = 0;
    if (b.look) {
      float yaw = 0, pitch = 0;
      aim_angles(eye, b.look_at, yaw, pitch);
      want[0] = unwrap(yaw, b.yaw);
      want[1] = pitch;
    }
    // A calm view goes back onto the way, or over to a spot watched, at a hand's pace
    // (`kBackTurn`), not the aim's flick: nothing is in sight to snap onto.
    // (`paceback`) Under the mouse hand the hand's own stroke is the pace: a want paced from the
    // view a few degrees a command gave the hand one small stroke a look (about 15 degrees a
    // second back to the way, the bot walking it backwards meanwhile).
    back_stroke = b.calm && b.paced && b.paceback && b.mouse && b.aim.mouse;
    if (b.calm && b.paced && !back_stroke) {
      const double dt = msec / 1000.0;
      const double dy = want[0] - b.yaw, dp = want[1] - b.pitch;
      want[0] = b.yaw + std::fmax(-kBackTurn * dt, std::fmin(kBackTurn * dt, dy));
      want[1] = b.pitch + std::fmax(-kBackTurn * 0.5 * dt, std::fmin(kBackTurn * 0.5 * dt, dp));
    }
    const float off = wrap(b.yaw - pilot_yaw);
    // A calm walker hands back once within the calm band, which holds the view still from there.
    const bool calm_walk = b.calm && walking_mode(b.pilot.pilot.mode);
    const float rel = calm_walk ? static_cast<float>(kCalmBand) : kRelease;
    const bool on_way = off < rel && off > -rel && b.pitch < rel && b.pitch > -rel;
    if (b.aiming && (on_way || b.look)) {
      // Let go: back onto the pilot's way, or straight on to the spot watched (the hands kept).
      b.aiming = false;
      b.target = -1;
      b.pilot.pilot.set.strafe = b.strafe;
      b.pilot.pilot.set.hop = b.hop;
      b.looking = b.look;
      if (why) {
        why->decide("aim");
        why->choose("release", b.look ? "no contact: the view on the spot watched"
                                      : "no contact: the view back on the pilot's way");
      }
    } else if (!b.aiming && b.look && !b.looking) {
      // Took up watching: the hands start from where the view is.
      const std::array<double, 2> from{b.yaw, b.pitch};
      b.aim_hands.reset(from);
      b.looking = true;
    } else if (b.looking && !b.look && on_way) {
      b.looking = false;  // back on the pilot's way
    }
  }

  // A rocket jump's shot this command: its view is the jump's, whatever the aim was on. And one
  // coming: under the hand, the stroke onto the jump's view starts its Fitts time before the
  // shot, so it lands as the jump goes (the aim and a look give way to it).
  Pilot& jp = b.pilot.pilot;
  const float view_was =
      b.yaw;  // (`airwalk`: the view's turn this command, carried on as keys land)
  const bool blast_shot = jp.shot_now;
  const double shot_dx = wrap(jp.shot_yaw - b.yaw), shot_dy = jp.shot_pitch - b.pitch;
  const bool shot_due =
      b.mouse && b.aim.mouse && !swim3d && jp.shot_pitch != 0 && !blast_shot &&
      jp.shot_in_s <=
          b.hand.fitts(std::sqrt(shot_dx * shot_dx + shot_dy * shot_dy), kShotWidth) + kShotSpare_s;
  // People's hop start under way (pilot.hpp `recipes`): its view is the recording's, a person's
  // own mouse already, so it is played as it is, with no watch over it (an aim still comes first).
  const bool recipe_on = jp.recipe >= 0 && jp.mode == PilotMode::hop;
  b.since_recipe_s = recipe_on ? 0.f : b.since_recipe_s + static_cast<float>(msec) / 1000.f;
  const bool climbing = b.pilot.pilot.climbing;
  if (!climbing && (b.aiming || (b.looking && !recipe_on)) && !blast_shot && !shot_due) {
    static constexpr const char* kNames[2] = {"aim_yaw", "aim_pitch"};
    ai::record_intent(why, kNames, want);
    const float aim_yaw_was = b.yaw;
    double out[2];
    if (b.mouse && b.aim.mouse) {
      // The hand: onto the enemy within his width (his middle's half width, 16 units, at his
      // range), a shot weapon's stroke timed to its readiness, a beam traced; a lost one or a
      // spot watched loosely.
      const bool sighted = b.aiming && c && c->visible;
      const double half = core::libm::atan2(16.0, std::fmax(1.0, static_cast<double>(b.aim_dist))) *
                          (180 / core::kPi);
      double tol = sighted ? std::fmax(0.4, half * 0.7) : 3;
      // (`levelview`) A view paced back from a look (`kBackTurn`) moves under 3 degrees a command
      // in pitch: inside a 3-degree tolerance the hand never strokes, and a look down at the feet
      // stayed there (79 degrees, 35 s on the run). The tolerance under the pace's step.
      if (b.levelview && !b.aiming && b.calm && b.paced) tol = 0.5;
      const double due = sighted && !b.beam ? b.shot_due_s : 0;
      const double pace = back_stroke ? kBackPace : b.aiming ? 1 : 1.3;
      hand_step(b, want, msec / 1000.0, tol, tol, std::fmax(1.0, half * 2), due, pace, sighted,
                out);
    } else {
      b.aim_hands.step(want, out);
    }
    if (!b.aiming) b.stats.looking++;
    b.view_by = b.aiming ? "aim" : "look";
    b.wanted[0] = want[0];
    b.wanted[1] = want[1];
    b.pressed[0] = out[0];
    b.pressed[1] = out[1];
    b.yaw = static_cast<float>(out[0]);
    b.pitch = static_cast<float>(out[1]);
    if (swim3d)
      turn_axes_swim(cmd.forward, cmd.side, cmd.up, pilot_view, {b.pitch, b.yaw, 0});
    else
      turn_axes(cmd.forward, cmd.side, pilot_yaw, b.yaw);
    cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
    const Pilot& hp = b.pilot.pilot;
    // (`airkeys`: a spot watched in a hop's air is pressed for the same way.)
    if (((b.aimhop && b.aiming) || (b.airkeys && !b.aiming)) && !swim3d &&
        hp.mode == PilotMode::hop && (self.flags & kFlagOnGround) == 0 && !hp.gap_flight &&
        hp.lip_pressed_s < 0 && hp.recipe < 0) {
      // The hop while aiming, in the air: the set that carries the velocity on round the way.
      const float ms = self.maxspeed > 0 ? self.maxspeed : sv.set.move.maxspeed;
      const float land_yaw = b.airview ? wrap(cmd.angles.y + wrap(b.yaw - aim_yaw_was) * kKeyLand)
                                       : wrap(cmd.angles.y);
      const AirWall wall{&sv, self.origin, me, b.airarc};
      const uint8_t allowed =
          b.hopside ? side_by_turn(wrap(b.yaw - aim_yaw_was), b.air_set, hp.strafe_side) : 0xff;
      b.air_set = aim_air_set(self.velocity, land_yaw, hp.hop_aim_yaw, ms, sv.set.move.accelerate,
                              msec / 1000.0, b.air_set, allowed, 0, b.airwall ? &wall : nullptr);
      if (b.aimstrafe && b.aiming) {
        b.air_set =
            aim_strafe_set(b, wrap(b.yaw - aim_yaw_was), hp.strafe_side, self.velocity, land_yaw,
                           ms, sv.set.move.accelerate, msec / 1000.0, b.airwall ? &wall : nullptr);
      } else {
        b.aim_side = 0;
      }
      const int k = b.air_set;
      cmd.forward = k == 7 || k == 0 || k == 1 ? 400 : k >= 3 && k <= 5 ? -400 : 0;
      cmd.side = k >= 1 && k <= 3 ? 400 : k >= 5 && k <= 7 ? -400 : 0;
      if (b.aiming)
        b.stats.aim_hop_air++;
      else
        b.stats.air_keys++;
      if (why) {
        why->decide("aimhop");
        why->fact("way_yaw", hp.hop_aim_yaw);
        why->fact("set", k);
        why->choose(k < 0 ? "none" : "keys", "the hop in the air under the aim's view");
      }
    } else if (b.circlekeys && !swim3d && hp.circling_now && (self.flags & kFlagOnGround) != 0) {
      circle_keys(b, sv, self, me,
                  b.airview ? wrap(cmd.angles.y + wrap(b.yaw - aim_yaw_was) * kKeyLand)
                            : wrap(cmd.angles.y),
                  msec, cmd);
    } else {
      b.air_set = -1;
      b.aim_side = 0;
    }
  } else {
    if (climbing) {
      // Up a ladder: the pilot's view exactly (its face, pitched up), no drift and no look.
      b.view_by = "climb";
      b.yaw = pilot_yaw;
      b.pitch = pilot_view.x;
      cmd.angles = pilot_view;
    } else if (recipe_on) {
      b.view_by = "recipe";
      b.pitch += hand_arc(b, wrap(pilot_yaw - b.yaw), msec / 1000.0);
      b.yaw = pilot_yaw;
      cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
    } else if (b.pilot.pilot.ledge && walking_mode(b.pilot.pilot.mode)) {
      // Along a ledge over a deep fall the eyes are on the way, turned at a hand's pace: the keys
      // go by eighths of a turn, and under a view held still they swung him off its side (city1).
      b.view_by = "ledge";
      const auto most = static_cast<float>(kLedgeTurn * msec / 1000.0);
      const float turn = std::clamp(wrap(pilot_yaw - b.yaw), -most, most);
      b.pitch += hand_arc(b, turn, msec / 1000.0);
      b.yaw += turn;
      cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
    } else if (b.calm && walking_mode(b.pilot.pilot.mode)) {
      // The calm view (bot.hpp): still in the band, turned at a hand's pace past it, drifting.
      const double dt = msec / 1000.0;
      b.calm_t += dt;
      // Where it looks: the route's point about `kCalmAhead` units on, so the view turns before a
      // corner to see round it and holds still on a straight; else the way it walks.
      float look_yaw = pilot_yaw;
      if (b.lookway) {
        // The way in sight (bot.hpp `lookway`): the furthest point on that the eye still sees.
        const Edict& me_ent = sv.edicts[static_cast<size_t>(me)];
        std::vector<uint8_t> breaks;
        const std::vector<Vec3f> path = pilot_path(b.pilot.pilot, me_ent.origin, &breaks);
        const float vh = b.senses.set.view_height;
        const Vec3f eye_at{me_ent.origin.x, me_ent.origin.y, me_ent.origin.z + vh};
        float run = 0;
        size_t best = 0;
        for (size_t k = 1; k < path.size() && k < breaks.size() && !breaks[k]; k++) {
          const Vec3f d = path[k] - path[k - 1];
          run += std::sqrt(d.x * d.x + d.y * d.y);
          const Vec3f to_eye{path[k].x, path[k].y, path[k].z + vh};
          if (trace_move(sv, eye_at, {}, {}, to_eye, kTraceNoMonsters, me).fraction < 1) break;
          best = k;
          if (run >= kCalmAhead) break;
        }
        const Vec3f to = path[best] - me_ent.origin;
        if (best > 0 && to.x * to.x + to.y * to.y > 64 * 64) {
          float py = 0, pp = 0;
          aim_angles(me_ent.origin, path[best], py, pp);
          // A point behind the walk (a node just passed): the walk's heading instead.
          if (std::fabs(wrap(py - pilot_yaw)) <= 90) look_yaw = py;
        }
      } else {
        const Edict& me_ent = sv.edicts[static_cast<size_t>(me)];
        const std::vector<Vec3f> path = pilot_path(b.pilot.pilot, me_ent.origin, nullptr);
        float run = 0;
        for (size_t k = 1; k < path.size(); k++) {
          const Vec3f d = path[k] - path[k - 1];
          run += std::sqrt(d.x * d.x + d.y * d.y);
          if (run >= kCalmAhead || k + 1 == path.size()) {
            const Vec3f to = path[k] - me_ent.origin;
            if (to.x * to.x + to.y * to.y > 64 * 64) {
              float py = 0, pp = 0;
              aim_angles(me_ent.origin, path[k], py, pp);
              look_yaw = py;
            }
            break;
          }
        }
      }
      if (b.look_turn && std::fabs(wrap(look_yaw - pilot_yaw)) > kLookTurnMax) look_yaw = pilot_yaw;
      bool booked = false;
      if (b.view_booked && b.view_book != nullptr) {
        const Edict& me_ent = sv.edicts[static_cast<size_t>(me)];
        const float vx = me_ent.velocity.x, vy = me_ent.velocity.y;
        float book_yaw = 0;
        if (vx * vx + vy * vy > kBookSpeed * kBookSpeed &&
            view_book_yaw(*b.view_book, me_ent.origin,
                          static_cast<float>(core::libm::atan2(vy, vx) * (180 / core::kPi)),
                          kBookFrames, kBookConsistency, book_yaw)) {
          look_yaw = book_yaw;
          booked = true;
        }
      }
      // (`calmvel`) Moving at a run, the calm view looks the way it moves: an enemy appearing ahead
      // of the run was on the screen 25 % of the time with the view on the route's point 320 on
      // (through a corner's wall), 83 % with it on the way it moved (e1m2).
      double band = kCalmBand;
      if (b.calm_vel) {
        const Edict& me_ent = sv.edicts[static_cast<size_t>(me)];
        const float vx = me_ent.velocity.x, vy = me_ent.velocity.y;
        if (vx * vx + vy * vy > kCalmVelSpeed * kCalmVelSpeed) {
          look_yaw = pilot_yaw;
          band = kCalmVelBand;  // the mouse steers the run: the keys stay on W
        }
      }
      if (b.listen) {
        // THE SOUND'S SWIPE (bot.hpp): an enemy heard where none was known, looked at.
        const Vec3f o_at = sv.edicts[static_cast<size_t>(me)].origin;
        const Vec3f eye_at{o_at.x, o_at.y, o_at.z + b.senses.set.view_height};
        if (sv.time >= b.sound_back_until) {
          for (const Contact& k : b.senses.contacts) {
            if (!ai::known(k.heard) || k.heard.at <= b.sound_heard_at ||
                ai::age(k.heard, sv.time) > kSoundFresh_s)
              continue;
            b.sound_heard_at = k.heard.at;
            const Vec3f heard{static_cast<float>(k.heard.x), static_cast<float>(k.heard.y),
                              static_cast<float>(k.heard.z)};
            if (ai::known(k.seen) && ai::age(k.seen, sv.time) < kSoundKnown_s) {
              const Vec3f seen{static_cast<float>(k.seen.x), static_cast<float>(k.seen.y),
                               static_cast<float>(k.seen.z)};
              const Vec3f d = heard - seen;
              if (dot(d, d) < kSoundSame * kSoundSame) continue;  // known there
            }
            float sy = 0, sp = 0;
            aim_angles(eye_at, heard, sy, sp);
            if (std::fabs(wrap(sy - b.yaw)) <= kSoundAhead) continue;  // in view already
            b.sound_yaw = sy;
            b.sound_landed = false;
            b.sound_until = sv.time + 1.0;
            b.sound_back_until = b.sound_until + 0.6;
            b.stats.sound_swipes++;
            if (why) {
              why->decide("view");
              why->fact("sound_yaw", sy);
              why->choose("swipe", "an enemy heard where none was known");
            }
            break;
          }
        }
        if (sv.time < b.sound_until) {
          look_yaw = b.sound_yaw;
          band = kGlanceBand;
          if (!b.sound_landed && std::fabs(wrap(look_yaw - b.yaw)) <= 2 * kGlanceBand) {
            b.sound_landed = true;
            b.sound_until = sv.time + 2.0 * b.aim.react_med;
          }
          b.sound_back_until = b.sound_until + 0.6;
          b.glance_until = -1;  // no glance over it
        }
      }
      if (sv.time >= b.sound_until && (b.item_glance || sv.time < b.item_back_until)) {
        // THE ITEM'S GLANCE (bot.hpp): to a key item's spot the game offers, once a pass.
        const Vec3f o_at = sv.edicts[static_cast<size_t>(me)].origin;
        const Vec3f eye_at{o_at.x, o_at.y, o_at.z + b.senses.set.view_height};
        if (b.item_glance) b.stats.item_offers++;
        if (b.item_glance && sv.time >= b.item_back_until) {
          float iy = 0, ip = 0;
          aim_angles(eye_at, b.item_glance_at, iy, ip);
          if (std::fabs(wrap(iy - b.yaw)) > kItemGlanceAhead) {
            // Stopped short of the spot by kItemGlanceShort, toward where the view came from: the
            // spot on the screen, not under the crosshair (dm2: the view within 20 degrees of the
            // spot in 39 % of the passes when centred, 34 % stopped short, people 26 %).
            const double from = wrap(iy - b.yaw);
            b.item_yaw = static_cast<float>(iy - (from > 0 ? 1 : -1) * kItemGlanceShort);
            b.item_landed = false;
            b.item_until = sv.time + 1.0;
            b.item_back_until = b.item_until + 0.6;
            b.stats.item_glances++;
            if (why) {
              why->decide("view");
              why->fact("item_yaw", iy);
              why->choose("item_glance", "a key item's spot passed off the screen");
            }
          }
        }
        if (sv.time < b.item_until) {
          look_yaw = b.item_yaw;
          band = kGlanceBand;
          if (!b.item_landed && std::fabs(wrap(look_yaw - b.yaw)) <= 2 * kGlanceBand) {
            b.item_landed = true;
            b.item_until = sv.time + kItemGlanceHold_s;
          }
          b.item_back_until = b.item_until + 0.6;
          b.glance_until = -1;  // no glance over it, and the next one after it
          b.glance_next = std::fmax(b.glance_next, b.item_back_until);
        }
      }
      if (b.glance && sv.time >= b.sound_until && sv.time >= b.item_until) {
        // THE GLANCE (bot.hpp): to the side with the longest open line of sight, now and then.
        if (sv.time >= b.glance_next && b.glance_until < sv.time) {
          const Vec3f o_at = sv.edicts[static_cast<size_t>(me)].origin;
          const Vec3f eye_at{o_at.x, o_at.y, o_at.z + b.senses.set.view_height};
          float best = kGlanceOpen, pick = 0;
          for (float o : {-kGlanceBack, -kGlanceSide, kGlanceSide, kGlanceBack}) {
            const double a = (look_yaw + o) * (core::kPi / 180.0);
            const Vec3f to{eye_at.x + static_cast<float>(core::libm::cos(a)) * kGlanceReach,
                           eye_at.y + static_cast<float>(core::libm::sin(a)) * kGlanceReach,
                           eye_at.z};
            const HullTrace tr = trace_move(sv, eye_at, {}, {}, to, kTraceNoMonsters, me);
            if (tr.fraction * kGlanceReach > best) {
              best = tr.fraction * kGlanceReach;
              pick = o;
            }
          }
          if (pick != 0) {
            // A swipe there at a turn meant's pace, held `kGlanceHold_s` from when it lands (the
            // turn's time at most a second), and a swipe back.
            b.glance_off = pick;
            b.glance_landed = false;
            b.glance_until = sv.time + 1.0;
          }
          b.glance_next = sv.time + kGlanceMin_s + kGlanceSpread_s * core::next(b.glance_rng);
        }
        if (sv.time < b.glance_until) {
          look_yaw += b.glance_off;
          band = kGlanceBand;
          if (!b.glance_landed && std::fabs(wrap(look_yaw - b.yaw)) <= 2 * kGlanceBand) {
            b.glance_landed = true;
            b.glance_until = sv.time + kGlanceHold_s;
          }
          b.glance_back_until = b.glance_until + 0.6;
        }
      }
      b.walk_yaw = pilot_yaw;
      b.look_yaw = look_yaw;
      const double off = wrap(look_yaw - b.yaw);
      // A swipe there and back at a turn meant's pace (the glance, the sound's).
      const bool item_swipe = sv.time < b.item_back_until;
      const bool swipe = (b.glance && sv.time < b.glance_back_until) ||
                         (b.listen && sv.time < b.sound_back_until) || item_swipe;
      b.view_by = !swipe                                       ? (booked ? "book" : "calm")
                  : (b.listen && sv.time < b.sound_back_until) ? "sound"
                  : item_swipe                                 ? "itemglance"
                                                               : "glance";
      if (b.mouse && b.aim.mouse) {
        // The hand's strokes onto the look, at ease (an about-face at a turn meant's pace); the
        // pitch let lie within kCalmPitchTol of level.
        const double want_view[2] = {b.yaw + off, 0};
        double out[2];
        const double pace = (off > 120 || off < -120 || swipe) ? 1.0 : kCalmPace;
        hand_step(b, want_view, dt, band, kCalmPitchTol, band, 0, pace, false, out);
        b.yaw = static_cast<float>(out[0]);
        b.pitch = static_cast<float>(out[1]);
      } else {
        const double rate = (off > 120 || off < -120) ? kCalmAbout : kCalmTurn;
        double step = 0;
        if (off > band || off < -band) {
          const double want_step = off > 0 ? off - band * 0.5 : off + band * 0.5;
          step = std::fmax(-rate * dt, std::fmin(rate * dt, want_step));
        }
        const double drift = kCalmDrift * core::libm::sin(b.calm_t * 0.7) * dt;
        b.yaw = static_cast<float>(b.yaw + step + drift);
        b.pitch = static_cast<float>(b.pitch * (1 - dt) + 2 * core::libm::sin(b.calm_t * 0.4) * dt);
      }
      if (swim3d)
        turn_axes_swim(cmd.forward, cmd.side, cmd.up, pilot_view, {b.pitch, b.yaw, 0});
      else
        turn_axes(cmd.forward, cmd.side, pilot_yaw, b.yaw);
      cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
    } else if (b.mouse && b.aim.mouse && b.pilot.pilot.mode != PilotMode::grenade &&
               (swim3d || (pilot_view.x < 1 && pilot_view.x > -1))) {
      // A jump, a hop, a strafe or a swim: the pilot's heading followed by the hand (its wish
      // turned under the view, in three dimensions under water, so the air control and the swim
      // are the same); a blast jump's pitched view stays the pilot's. Under water it looks along
      // the swim within kSwimBand, at ease.
      double want_view[2] = {b.yaw + wrap(pilot_yaw - b.yaw), 0};
      double pitch_tol = kCalmPitchTol;
      double yaw_tol = 2;
      const Pilot& vp = b.pilot.pilot;
      const float flat_v =
          std::sqrt(self.velocity.x * self.velocity.x + self.velocity.y * self.velocity.y);
      const bool circle_view = b.circleview && !swim3d && vp.circling_now &&
                               (self.flags & kFlagOnGround) != 0 && flat_v > kAirViewSpeed;
      if (circle_view) {
        // A CIRCLE JUMP'S VIEW (`circleview`): on the velocity's heading, as people's.
        const float vh =
            static_cast<float>(core::libm::atan2(static_cast<double>(self.velocity.y),
                                                 static_cast<double>(self.velocity.x)) *
                               (180 / core::kPi));
        // (Led into the turn, the right side turning clockwise: the hand runs behind it.)
        want_view[0] =
            b.yaw + wrap(vh - static_cast<float>(vp.circle_side) * kCircleViewLead - b.yaw);
      }
      if (b.airview && !swim3d && vp.mode == PilotMode::hop && (self.flags & kFlagOnGround) == 0 &&
          !vp.gap_flight && vp.lip_pressed_s < 0 && vp.recipe < 0 && vp.strafe_side != 0 &&
          flat_v > kAirViewSpeed) {
        // THE HOP'S VIEW IN THE AIR (`airview`): on the velocity, `kAirViewLead` toward the turn
        // (the right side turns clockwise), as people's sits 2-4 degrees off it; the pilot's view
        // is already a hand's lag late, and the mouse's strokes after it put it past the window
        // where the side key gains.
        const float vh =
            static_cast<float>(core::libm::atan2(static_cast<double>(self.velocity.y),
                                                 static_cast<double>(self.velocity.x)) *
                               (180 / core::kPi));
        float lead = b.hopturn ? kHopTurnLead : kAirViewLead;
        if (vp.hop_lead_on) {
          // (`hopland`) The pilot's lead, paced so the flight lands past the aim as planned: the
          // air's window is a degree or two wide at speed, so the hand puts it right closer.
          lead = vp.hop_lead;
          yaw_tol = kHopLandTol;
        } else if (b.airturn) {
          // (`airturn`) The aim on the side held (the right side turns clockwise) and well off.
          const float err = wrap(vp.hop_aim_yaw - vh) * -static_cast<float>(vp.strafe_side);
          if (err > kAirTurnFrom)
            lead += std::fmin(kAirTurnMost, (err - kAirTurnFrom) * kAirTurnGain);
        }
        want_view[0] = b.yaw + wrap(vh - static_cast<float>(vp.strafe_side) * lead - b.yaw);
        if (b.keyswap && !vp.set.hop_simple) b.turn_back_now = kSwapTurnBack;
        if (b.hoppitch) {
          // (`hoppitch`) Looking along the velocity a little: up on the jump, down on the fall
          // (the pitch is positive down).
          const float vp_deg = static_cast<float>(
              core::libm::atan2(static_cast<double>(self.velocity.z), static_cast<double>(flat_v)) *
              (180 / core::kPi));
          const float tilt = -kHopPitchShare * vp_deg;
          want_view[1] = tilt < -kHopPitchMost  ? -kHopPitchMost
                         : tilt > kHopPitchMost ? kHopPitchMost
                                                : tilt;
          pitch_tol = kHopPitchTol;
        }
      }
      const float yaw_was = b.yaw;
      double out[2];
      b.view_by = swim3d ? "swim" : b.since_recipe_s < kLiftName_s ? "lift" : "air";
      if (shot_due) {  // the stroke onto the jump's view, timed to land with its shot
        want_view[0] = b.yaw + shot_dx;
        want_view[1] = jp.shot_pitch;
        b.view_by = "shot";
      }
      if (swim3d) {
        hand_step(b, want_view, msec / 1000.0, kSwimBand, kCalmPitchTol, kSwimBand, 0, kCalmPace,
                  false, out);
      } else {
        hand_step(b, want_view, msec / 1000.0, yaw_tol, shot_due ? 2 : pitch_tol, 4, 0, 1,
                  !shot_due, out);
      }
      b.turn_back_now = -1;
      b.yaw = static_cast<float>(out[0]);
      b.pitch = static_cast<float>(out[1]);
      if (swim3d)
        turn_axes_swim(cmd.forward, cmd.side, cmd.up, pilot_view, {b.pitch, b.yaw, 0});
      else
        turn_axes(cmd.forward, cmd.side, pilot_yaw, b.yaw);
      cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
      const Pilot& hp = b.pilot.pilot;
      if (b.airkeys && !swim3d && !shot_due && hp.mode == PilotMode::hop &&
          (self.flags & kFlagOnGround) == 0 && !hp.gap_flight && hp.lip_pressed_s < 0 &&
          hp.recipe < 0 && hp.strafe_side != 0) {
        // THE HOP'S AIR UNDER THE HAND (`airkeys`): the hand's view runs a little behind the
        // pilot's, and the side key turned under it brakes past 90 degrees off the velocity: the
        // pilot's side key, alone or with forward, pressed while it carries the velocity on, else
        // let go (as a person lets go of a key the mouse has not caught up with).
        const uint8_t sides = b.hopside
                                  ? side_by_turn(wrap(b.yaw - yaw_was), b.air_set, hp.strafe_side)
                              : hp.strafe_side > 0 ? (1u << 1) | (1u << 2)
                                                   : (1u << 6) | (1u << 7);
        const float ms = self.maxspeed > 0 ? self.maxspeed : sv.set.move.maxspeed;
        // (`airview`: the view the keys will land under, the hand's turn carried on that long.)
        const float land_yaw =
            b.airview ? wrap(cmd.angles.y + wrap(b.yaw - yaw_was) * kKeyLand) : wrap(cmd.angles.y);
        const AirWall wall{&sv, self.origin, me, b.airarc};
        b.air_set = aim_air_set(self.velocity, land_yaw, hp.hop_aim_yaw, ms, sv.set.move.accelerate,
                                msec / 1000.0, b.air_set, sides, hp.strafe_side,
                                b.airwall ? &wall : nullptr);
        // (`keyswap`: the pilot's side key alone, the whole flight: the key swaps with the side
        // the pilot holds and the hand turns the other way with it, as the maintainer hops; a key
        // pressed a little past 90 degrees off the velocity brakes a hair while it turns at once,
        // where no key turns nothing.)
        if (b.keyswap && !hp.set.hop_simple) b.air_set = hp.strafe_side > 0 ? 2 : 6;
        const int k = b.air_set;
        cmd.forward = k == 7 || k == 0 || k == 1 ? 400 : k >= 3 && k <= 5 ? -400 : 0;
        cmd.side = k >= 1 && k <= 3 ? 400 : k >= 5 && k <= 7 ? -400 : 0;
        b.stats.air_keys++;
      } else if ((circle_view && !shot_due) ||
                 (b.circlekeys && !swim3d && !shot_due && hp.circling_now &&
                  (self.flags & kFlagOnGround) != 0)) {
        // (`circleview`: the set the ground move carries furthest under the view the keys land
        // under: forward and the side key once the hand is on the velocity; while it swings
        // there, the set that does not brake. `circlekeys` presses the same.)
        circle_keys(
            b, sv, self, me,
            b.airview ? wrap(cmd.angles.y + wrap(b.yaw - yaw_was) * kKeyLand) : wrap(cmd.angles.y),
            msec, cmd);
      } else if (!b.aiming) {
        b.air_set = -1;
      }
    } else if (b.mouse && b.aim.mouse) {
      // The pilot's pitched view (a grenade jump's throw, a rocket jump's shot): the hand's
      // strokes there; the command that fires takes the view exactly (the stroke timed to land
      // with it, above, leaves only its error to put right).
      const double want_view[2] = {b.yaw + wrap(pilot_yaw - b.yaw), pilot_view.x};
      double out[2];
      hand_step(b, want_view, msec / 1000.0, 2, 2, 4, 0, 1, false, out);
      if (cmd.buttons & kButtonAttack) {
        out[0] = want_view[0];
        out[1] = want_view[1];
      }
      b.view_by = blast_shot ? "shot" : "pilot";
      b.yaw = static_cast<float>(out[0]);
      b.pitch = static_cast<float>(out[1]);
      turn_axes(cmd.forward, cmd.side, pilot_yaw, b.yaw);
      cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
    } else {
      b.view_by = "pilot";
      b.yaw = pilot_yaw;
      b.pitch = blast_shot ? pilot_view.x : 0;
    }
    b.wanted[0] = b.pressed[0] = b.yaw;
    b.wanted[1] = b.pressed[1] = b.pitch;
  }
  // A WALK IN THE AIR (`airwalk`): a hop's stretch ended mid-flight or a drop off an edge, the
  // walk's forward key turned under the view pressed brakes (37 units/s a chained hop's flight on
  // dm2): the air's key set under the view the keys land under that carries the velocity on round
  // toward the walk's target, as the hop's air (`aim_air_set`), charged for a wall (`airwall`).
  // Where the air's keys push as the ground's do, only weaker (`air_carries`), the walk's own keys
  // are the right ones: no set kept the speed there, and he flew down mine4's first ramp with none
  // pressed, over its side.
  const NavGraph* way = b.pilot.pilot.g;
  const bool carried = way != nullptr && air_carries(way->move);
  if (b.airwalk && !carried && !swim3d && jp.walk_air && (self.flags & kFlagOnGround) == 0 &&
      std::sqrt(self.velocity.x * self.velocity.x + self.velocity.y * self.velocity.y) >
          kAirWalkSpeed) {
    const float ms = self.maxspeed > 0 ? self.maxspeed : sv.set.move.maxspeed;
    const float land_yaw =
        b.airview ? wrap(cmd.angles.y + wrap(b.yaw - view_was) * kKeyLand) : wrap(cmd.angles.y);
    const AirWall wall{&sv, self.origin, me, b.airarc};
    b.walk_air_set =
        aim_air_set(self.velocity, land_yaw, jp.walk_air_yaw, ms, sv.set.move.accelerate,
                    msec / 1000.0, b.walk_air_set, 0xff, 0, b.airwall ? &wall : nullptr);
    const int k = b.walk_air_set;
    cmd.forward = k == 7 || k == 0 || k == 1 ? 400 : k >= 3 && k <= 5 ? -400 : 0;
    cmd.side = k >= 1 && k <= 3 ? 400 : k >= 5 && k <= 7 ? -400 : 0;
    if (why) {
      why->decide("airwalk");
      why->fact("way_yaw", jp.walk_air_yaw);
      why->fact("set", k);
      why->choose(k < 0 ? "none" : "keys", "a walk in the air: the set that keeps the speed");
    }
  } else {
    b.walk_air_set = -1;
  }
  // The view near enough the coming shot's for it to go (read by the pilot's next command).
  {
    const double dx = wrap(jp.shot_yaw - b.yaw), dy = jp.shot_pitch - b.pitch;
    jp.shot_ready =
        jp.shot_pitch == 0 || (std::fabs(dx) < kShotReadyYaw && std::fabs(dy) < kShotReadyPitch);
  }
  // A trained net at its hands (net_pilot.hpp): the route's goals, the net's keys and view.
  if (b.net.net && b.pilot.world != nullptr) {
    const bool turn = !b.aiming && !swim3d && net_pilot_mode(b.pilot.pilot.mode);
    std::vector<Vec3f> path;
    if (turn) path = pilot_path(b.pilot.pilot, self.origin);
    if (net_pilot_step(b.net, *b.pilot.world, self.origin, self.velocity, path, b.yaw, b.pitch,
                       turn, msec, cmd)) {
      b.yaw += wrap(cmd.angles.y - b.yaw);
      b.pitch = cmd.angles.x;
      b.view_by = "net";
    }
  }
  return cmd;
}

}  // namespace

void bot_init(Bot& b, const NavGraph& g, const PilotSettings& set, PilotHands hands, AimSkill skill,
              double hz, uint32_t seed) {
  bot_init(b, g, set, hands, aim_profile(skill), hz, seed);
}

void bot_init(Bot& b, const NavGraph& g, const PilotSettings& set, PilotHands hands,
              const AimProfile& aim, double hz, uint32_t seed) {
  const std::vector<ai::AxisHands> h = pilot_hands(hands);
  PilotSettings ps = set;
  ps.lead_s = pilot_lead_s(hands);
  pilot_init(b.pilot.pilot, g, ps, h, hz, seed);
  b.aim = aim;
  b.aim_hands = ai::Hands(b.aim.hands, hz, seed ^ 0x5bd1e995u);
  {
    // One player in ten is left-handed: his drag right runs up.
    ai::MouseHand hand = aim.hand;
    core::Rng hr = core::make_rng(seed ^ 0x3c6ef372u);
    if (core::next(hr) < 0.1) hand.tilt = -hand.tilt;
    b.hand = ai::Mouse(hand, seed ^ 0x9b05688cu);
    b.finger = ai::Finger(aim.finger, seed ^ 0x1f83d9abu);
  }
  b.react_rng = core::make_rng(seed ^ 0x2c1b3c6du);
  b.glance_rng = core::make_rng(seed ^ 0x6a09e667u);
  b.arc_rng = core::make_rng(seed ^ 0x3956c25bu);
  b.strafe = ps.strafe;
  b.hop = ps.hop;
}

CmdSource bot_source(Bot& b) { return {&b, bot_next}; }

float bot_hand_override(Bot& b, MoveCmd& cmd, int msec, bool wet) {
  const char* by = b.set_by;
  b.set_by = nullptr;
  if (!(b.mouse && b.aim.mouse)) return 0;
  const float dy = wrap(cmd.angles.y - b.yaw), dp = cmd.angles.x - b.pitch;
  if (dy < 0.05f && dy > -0.05f && dp < 0.05f && dp > -0.05f) return 0;  // the hand's own
  const Vec3f set_view = cmd.angles;
  const double want[2] = {b.yaw + dy, set_view.x};
  double out[2];
  hand_step(b, want, msec / 1000.0, kGameTol, kGameTol, 4, 0, 1, false, out);
  b.yaw = static_cast<float>(out[0]);
  b.pitch = static_cast<float>(out[1]);
  b.view_by = by ? by : "game";
  if (wet)
    turn_axes_swim(cmd.forward, cmd.side, cmd.up, set_view, {b.pitch, b.yaw, 0});
  else
    turn_axes(cmd.forward, cmd.side, set_view.y, b.yaw);
  cmd.angles = {quantize_angle(b.pitch), quantize_angle(wrap(b.yaw)), 0};
  const float ry = wrap(set_view.y - b.yaw), rp = set_view.x - b.pitch;
  return std::sqrt(ry * ry + rp * rp);
}

void bot_goal(Bot& b, int32_t goal) {
  b.pilot.goals.assign(1, goal);
  b.pilot.next_goal = 0;
  b.pilot.then = -1;
  b.pilot.retarget = -1;
  const PilotMode m = b.pilot.pilot.mode;
  if (b.pilot.pilot.set.retarget &&
      (m == PilotMode::walk || m == PilotMode::hop || m == PilotMode::strafe)) {
    b.pilot.retarget = goal;  // run on to it from the route under way (`pilot_retarget`)
    return;
  }
  b.pilot.pilot.mode = PilotMode::idle;
}

void bot_goal(Bot& b, int32_t goal, int32_t then, Vec3f at) {
  bot_goal(b, goal);
  b.pilot.then = then;
  b.pilot.then_at = at;
}

bool bot_chain(Bot& b, int32_t then, Vec3f at) {
  if (!pilot_chain(b.pilot.pilot, then, at)) return false;
  b.pilot.goals.assign(1, then);
  b.pilot.next_goal = 0;
  return true;
}

void bot_aim(Bot& b, const AimProfile& aim) {
  b.aim = aim;
  for (size_t k = 0; k < aim.hands.size(); k++) b.aim_hands.retune(k, aim.hands[k]);
}

float bot_aim_off(const Bot& b) {
  if (!b.aiming) return 0;
  const float dy = wrap(static_cast<float>(b.wanted[0] - b.pressed[0]));
  const float dp = static_cast<float>(b.wanted[1] - b.pressed[1]);
  return std::sqrt(dy * dy + dp * dp);
}

bool bot_reacting(const Bot& b, double t) { return b.aiming && t < b.react_until; }

}  // namespace ge::shooterbots
