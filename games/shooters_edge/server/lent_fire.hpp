// A LENT FLAMETHROWER'S FIRE in rules that keep no flames as entities (Quake II's and Quake III
// Arena's under classic remix's `cr_items`, classic/lent_things.hpp's `LentShot::flame`): the
// shooter module's stream, whom it touches, and how a body it holds catches fire and burns on.
//
// - **The nozzle**: a shot opens it (`lent_fire_shot`) for as long as the weapon waits between two
//   shots, and it burns from wherever its holder then aims, so the fire is as thick at any step.
// - **A body** the fire holds loses a touch's points ten times a second at most, warms, and burns
//   by itself after half a second in the fire: a little each half second, until three seconds
//   after the last touch. Water puts it out, and there is no fire under water.
//
// The rules hand in their own sweep, their bodies and what a blow does.
//
// ge:summary A lent flamethrower's fire for rules without flame entities: stream, touch, burning
// ge:keywords lent-fire flamethrower thrown-fire burning alight cr_items lent-arm heat
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q2_lent_arms_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "shooter/flame_reach.hpp"
#include "shooter/flame_stream.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/lent_things.hpp"

namespace shooters_edge::server {

struct LentFire {
  struct Held {
    int32_t holder = 0;
    double until = 0;
  };
  struct Scorched {
    int32_t body = 0, by = 0;
    double next_touch = 0;
    ge::shooter::BodyHeat heat;
    double alight_until = 0, next_harm = 0;
  };
  ge::shooter::FlameStream stream;
  std::vector<Held> held;
  std::vector<Scorched> scorched;
};

// A body the fire may hold: its number (the rules' own), its middle, and whether water covers it.
struct FireBody {
  int32_t number = 0;
  ge::shooter::Vec3f middle;
  bool wet = false;
};

inline constexpr float kLentFireBurns = 3;         // s alight after the last touch
inline constexpr float kLentFireBurnEvery = 0.5f;  // s between two harms of being alight
inline constexpr ge::shooter::HeatRule kLentFireHeat{.warms = 5, .cools = 2.5f, .lights = 20};
// The nozzle from the eye, units along the aim, to its right and below it.
inline constexpr float kLentNozzleAhead = 16, kLentNozzleBeside = 6, kLentNozzleBelow = 8;

inline ge::shooter::FlameLaw lent_flame_law(const ge::classic::LentArm& arm) {
  return ge::shooter::flame_law(arm.reach, arm.life_s, arm.spread * arm.reach);
}

// `holder` pulled the trigger at `now`: his nozzle burns until the next shot is due.
inline void lent_fire_shot(LentFire& fire, const ge::classic::LentArm& arm, int32_t holder,
                           double now) {
  const double until = now + static_cast<double>(arm.refire_s);
  for (LentFire::Held& h : fire.held)
    if (h.holder == holder) {
      h.until = until;
      return;
    }
  fire.held.push_back({holder, until});
}

// The fire brought up to `now`. `nozzle(holder, at, way)`: where his nozzle is, false when he can
// hold none (dead, under water). `sweep(holder, from, to, box)`: a `FlameHit`. `bodies`: everyone
// alive the fire may hold. `clear(from, body)`: nothing stands between. `harm(body, by, points)`:
// a blow. `burning(body)`: a body alight this step.
template <class Nozzle, class Sweep, class Clear, class Harm, class Burning>
void lent_fire_step(LentFire& fire, const ge::classic::LentArm& arm, double now, Nozzle&& nozzle,
                    Sweep&& sweep, const std::vector<FireBody>& bodies, Clear&& clear, Harm&& harm,
                    Burning&& burning) {
  namespace sh = ge::shooter;
  constexpr double kSlack = 0.001;       // a clock a hair short of the moment
  if (now < fire.stream.now) fire = {};  // the clock went back: another map, a save loaded
  const sh::FlameLaw law = lent_flame_law(arm);
  std::erase_if(fire.held, [&](const LentFire::Held& h) { return now > h.until + kSlack; });
  for (const LentFire::Held& h : fire.held) {
    sh::FlameNozzle n;
    n.holder = h.holder;
    n.law = law;
    if (!nozzle(h.holder, n.at, n.way)) continue;
    n.look = n.way;
    sh::feed_flames(fire.stream, n, now);
  }
  sh::step_flames(fire.stream, now, sweep);
  const sh::FlameTouch rule;
  for (const FireBody& b : bodies) {
    if (b.wet) continue;
    auto on = std::find_if(fire.scorched.begin(), fire.scorched.end(),
                           [&](const LentFire::Scorched& s) { return s.body == b.number; });
    if (on != fire.scorched.end() && !sh::touch_due(on->next_touch, now + kSlack)) continue;
    const sh::FlameJet* jet =
        sh::flames_on(fire.stream, rule, b.number, b.middle,
                      [&](sh::Vec3f from, sh::Vec3f, int32_t) { return clear(from, b); });
    if (jet == nullptr) continue;
    if (on == fire.scorched.end()) {
      fire.scorched.emplace_back().body = b.number;
      on = fire.scorched.end() - 1;
    }
    on->next_touch = sh::touched_until(on->next_touch, now, rule.every);
    on->by = jet->holder;
    if (sh::warm_body(kLentFireHeat, on->heat, now)) {
      if (on->alight_until <= now) on->next_harm = now + static_cast<double>(kLentFireBurnEvery);
      on->alight_until = now + static_cast<double>(kLentFireBurns);
    }
    harm(b.number, on->by, static_cast<int>(arm.damage));
  }
  // The bodies alight, each a little each half second; one gone, wet or cold is let go.
  std::erase_if(fire.scorched, [&](LentFire::Scorched& s) {
    const auto b = std::find_if(bodies.begin(), bodies.end(),
                                [&](const FireBody& f) { return f.number == s.body; });
    if (b == bodies.end() || b->wet) return true;
    if (now >= s.alight_until) return sh::heat_left(kLentFireHeat, s.heat, now) <= 0;
    burning(*b);
    if (now + kSlack >= s.next_harm) {
      s.next_harm = now + static_cast<double>(kLentFireBurnEvery);
      harm(s.body, s.by, static_cast<int>(arm.splash));
    }
    return false;
  });
}

}  // namespace shooters_edge::server
