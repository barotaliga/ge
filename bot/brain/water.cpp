// The fighter in the water (water.hpp): the air clock, the dive kept or given up, the swim's way.
//
// ge:summary The fighter in the water: the air clock, the dive's give-up, the way to swim at
// ge:keywords water_way dive give-up air swim_steps swim_next dive_now
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "bot/brain/water.hpp"

#include "shooter/hull.hpp"
#include "shooter/server.hpp"

#include <cmath>

#include "bot/brain/launcher_fire.hpp"
#include "bot/brain/swim.hpp"
#include "shooter/trace.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

}  // namespace

bool water_way(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, int msec,
               ge::ai::Why* why, sh::Vec3f& way) {
  const ge::shooter::WorldEntity& body = s.world.entities[static_cast<size_t>(me)];
  // Its air: the head under this long, it takes whichever way out of the water is shorter, the
  // dive's on or the way back, so it never drowns on a swim.
  if (body.waterlevel >= 3) {
    if (f.under_since < 0) f.under_since = t;
  } else {
    f.under_since = -1;
  }
  // Up for air: under open water, rise straight to its top, a breath there, then on.
  if (!f.surfacing && f.features[sb::Feature::surface] && body.waterlevel >= 3 &&
      f.under_since >= 0 && t - f.under_since > kAir_s && t >= f.surface_retry) {
    const sh::Vec3f head{body.origin.x, body.origin.y, body.origin.z + 22};
    sh::Vec3f p;
    if (air_near([&](sh::Vec3f q) { return sh::world_contents(s.sv, q); }, head, p)) {
      f.surfacing = true;
      f.surface_at = p;
      f.breathe_until = -1;
      f.surface_by = t + dist(p, head) / kRise + kRiseSlack_s;  // out by then, or given up
      f.stats.surfaced++;
    }
  }
  if (f.surfacing) {
    if (body.waterlevel < 3 && f.breathe_until < 0) f.breathe_until = t + kBreathe_s;  // out
    if (f.breathe_until < 0 && t > f.surface_by) {
      f.surfacing = false;  // never broke the surface (a ledge, a grate): the shorter way out
      f.surface_retry = t + kSurfaceRetry_s;
      f.stats.surface_failed++;
    } else if (f.breathe_until >= 0 && t >= f.breathe_until) {
      f.surfacing = false;  // breathed: on as it was going
    } else {
      way = f.surface_at;
      // Across first, at his own height, while a ceiling is over him: aimed at the top from beside
      // the column he pressed up under its lip (the edge of jail4's round shaft).
      constexpr float kClear = 32;
      const sh::Vec3f up{body.origin.x, body.origin.y, body.origin.z + kClear};
      if (f.breathe_until < 0 && sh::trace_move(s.sv, body.origin, sh::kPlayerMins, sh::kPlayerMaxs,
                                                up, sh::kTraceNoMonsters, me)
                                         .fraction < 1)
        way.z = body.origin.z;
      if (why) {
        why->decide("air");
        why->choose(f.breathe_until < 0 ? "rise" : "breathe",
                    "short of air under open water: up for a breath, then on");
      }
      return true;
    }
  }
  const bool breathless = short_of_air(f, t);  // (up for a breath already returned)
  const ItemSpot* dive_for = f.diving >= 0 ? &f.items[static_cast<size_t>(f.diving)] : nullptr;
  bool on_dive = dive_for && dive_for->dive;
  // The dive kept, or given up late or short of air (water.hpp).
  if (on_dive && body.waterlevel >= 1) {
    if (f.dive_wet_since < 0) f.dive_wet_since = t;
    f.stats.dive_wet_s += msec / 1000.0;
    const int32_t on = sb::swim_steps(*dive_for->dive, body.origin);
    const int32_t back = f.swim ? sb::swim_steps(*f.swim, body.origin) : -1;
    const bool late = t - f.dive_wet_since > dive_for->dive_s + kDiveLate_s;
    const bool turn = breathless && back >= 0 && (on < 0 || back < on);
    if (why) {
      why->decide("dive");
      why->fact("wet_s", t - f.dive_wet_since);
      why->fact("planned_s", dive_for->dive_s);
      why->fact("steps_on", on);
      why->fact("steps_back", back);
      why->choose(late || turn ? "give_up" : "swim_on",
                  late   ? "in the water longer than its swim's time and the margin"
                  : turn ? "short of air, and the way back is shorter than the way on"
                         : "within its swim's time");
    }
    if (late || turn) {
      f.stats.dives_given_up++;
      f.dive_off = f.diving;
      f.dive_off_until = t + kDiveRetry_s;
      f.diving = f.last_dive = -1;
      f.dive_wet_since = -1;
      f.swimming = f.swim && back >= 0;
      dive_for = nullptr;
      on_dive = false;
    }
  } else {
    f.dive_wet_since = -1;
  }
  // On a campaign's way, whose next air he still gets to: no turning back.
  const auto air_in_time = [&] {
    if (f.objective < 0 || f.goal_node != f.objective || f.under_since < 0) return false;
    const sb::Pilot& p = f.bot.pilot.pilot;
    const float on = air_ahead_s([&](sh::Vec3f q) { return sh::world_contents(s.sv, q); }, *p.g,
                                 p.route, p.k + 1, body.origin, f.swim);
    const double out = t - f.under_since + static_cast<double>(on);
    return on >= 0 && out < kBreath_s + gasp_s(static_cast<float>(body.health));
  };
  // A walk along a pool's floor turns up and out by the field at kAir_s.
  if (breathless && !air_in_time() && f.swim && !on_dive &&
      sb::swim_steps(*f.swim, body.origin) >= 0)
    f.swimming = true;
  // Diving: in the water, or at the dive's node (arrived, or within a step of it).
  const bool dive_now =
      dive_for && dive_for->dive &&
      (body.waterlevel >= 1 ||
       (f.goal_node == dive_for->dive_node &&
        (f.bot.pilot.pilot.mode == sb::PilotMode::arrived ||
         dist(body.origin,
              f.bot.pilot.pilot.g->nodes[static_cast<size_t>(dive_for->dive_node)].origin) <
             48))) &&
      (body.waterlevel >= 1
           ? sb::swim_next(*dive_for->dive, *f.bot.pilot.pilot.g, body.origin, way)
           : dive_for->dive_entry >= 0 &&
                 (way =
                      f.bot.pilot.pilot.g->nodes[static_cast<size_t>(dive_for->dive_entry)].origin,
                  true));
  return dive_now ||
         (f.swimming && f.swim && sb::swim_next(*f.swim, *f.bot.pilot.pilot.g, body.origin, way));
}

bool in_harm(const BotView& s, sh::Vec3f origin, int waterlevel) {
  if (waterlevel < 1) return false;
  const int liquid =
      sh::world_contents(s.sv, {origin.x, origin.y, origin.z + sh::kPlayerMins.z + 1});
  return liquid == sh::kContentsLava || liquid == sh::kContentsSlime;
}

bool afloat(const Fighter& f, const BotView& s, int me, sh::MoveCmd& cmd) {
  if (s.world.entities[static_cast<size_t>(me)].waterlevel < 2 ||
      f.bot.pilot.pilot.mode != PilotMode::idle)
    return false;
  cmd.buttons |= sh::kButtonJump;
  return true;
}

bool under_lid(const Fighter& f, const ge::shooterbots::BotView& s, int me, double t) {
  constexpr float kLidNear = 48;  // over him within this, units
  const ge::shooter::WorldEntity& body = s.world.entities[static_cast<size_t>(me)];
  if (!short_of_air(f, t) || body.waterlevel < 3) return false;
  const sh::HullTrace tr =
      sh::trace_move(s.sv, body.origin, sh::kPlayerMins, sh::kPlayerMaxs,
                     body.origin + sh::Vec3f{0, 0, kLidNear}, sh::kTraceNormal, me);
  if (tr.fraction >= 1 || tr.ent <= 0) return false;
  for (const ButtonSpot& b : f.button_spots)
    if (b.ent == tr.ent && b.shoot) return true;
  return false;
}

void lid_look(Fighter& f, const ge::shooterbots::BotView& s, int me, double t) {
  if (!under_lid(f, s, me, t)) return;
  const sh::Vec3f o = s.world.entities[static_cast<size_t>(me)].origin;
  // Nearly straight up, a little the way he faces, so the hand turns the pitch alone.
  const sh::Vec3f ahead = sh::angle_vectors({0, f.bot.yaw, 0}).forward;
  f.bot.look = true;
  f.bot.look_at = o + ahead * 16.f + sh::Vec3f{0, 0, f.bot.senses.set.view_height + 96.f};
  f.bot.look_by = "lid";
}

bool gun_for_close(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                   sh::MoveCmd& cmd) {
  if (f.arsenal == nullptr) return true;
  const Stats st = read_stats(s, me, *f.arsenal);
  const int gun = blast_in_hand(f, st, t) ? close_gun(st) : -1;
  if (gun > 0) {  // never a rocket at arm's length while he holds another gun
    if (t - f.impulse_at < kCloseAsk_s) return false;
    cmd.impulse = static_cast<uint8_t>(gun);
    f.asked_weapon = gun;
    f.impulse_at = t;
    return false;
  }
  return true;
}

bool shoot_lid(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, sh::MoveCmd& cmd) {
  constexpr float kUp = -60;  // the view this far up is on it, degrees
  if (!under_lid(f, s, me, t)) return false;
  // The view is the look's (`lid_look`), whatever the swim asked for: two hands on it, the one up
  // and the other along the way, never got it there.
  cmd.angles.x = f.bot.pitch;
  cmd.angles.y = f.bot.yaw;
  if (cmd.angles.x > kUp) return false;
  if (!gun_for_close(f, s, me, t, cmd)) return false;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
  return true;
}

}  // namespace ge::shooterbots
