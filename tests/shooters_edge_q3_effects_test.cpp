// Quake III Arena's effects (games/shooters_edge/games/q3/client/q3_effects.hpp): each event's
// effect, a burst's mark stamped once, its light whole then fading, an effect's age and end, a
// clock run back, a paced burst's light ending with its fireball, a glided one's at the drawn
// moment.
//
// ge:summary Tests Quake III Arena's effects from events
// ge:keywords test q3 effects burst mark rail-trail blood plum
// ge:skill shooter testing
#include <array>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace gc = ge::classic;
using namespace shooters_edge::client;

TEST(a_rocket_on_a_wall_bursts_marks_once_and_lights_then_fades) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.event = gc::kQ3EvMissileMiss, ask.weapon = gc::kQ3RocketLauncher;
  const float up[3] = {0.0f, 0.0f, 1.0f};
  ask.parm = gc::protocol::direction_index(up);
  ask.at = {10, 20, 30};
  q3_effects_start(ask, 1000, live);
  CHECK(live.size() == 1);
  Q3Scene a;
  q3_effects_show(live, 1000, a);
  CHECK(a.effects.size() == 1 && a.lights.size() == 1);
  const Q3SceneEffect& e = a.effects[0];
  CHECK(e.kind == Q3EffectKind::burst && e.fresh && e.ball && e.age == 0.0f);
  CHECK(e.mark == Q3Mark::burn && e.mark_radius == 64.0f && e.facing.z == 1.0f);
  CHECK(a.lights[0].reach == 300.0f && a.lights[0].colour[1] == 0.75f);
  Q3Scene b;
  q3_effects_show(live, 1750, b);  // three quarters through its second
  CHECK(b.effects.size() == 1 && !b.effects[0].fresh && b.effects[0].age == 0.75f);
  CHECK(b.lights.size() == 1 && b.lights[0].reach == 150.0f);
  Q3Scene c;
  q3_effects_show(live, 2000, c);
  CHECK(c.effects.empty() && c.lights.empty() && live.empty());
}

TEST(each_event_leaves_its_own) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.at = {1, 2, 3}, ask.far = {4, 5, 6};
  // A rail: its line from the muzzle to its end and the burst there; none on a surface that
  // takes no mark.
  // It wears its shooter's two colours (4 blue, 3 yellow), and so does its burst.
  ask.event = gc::kQ3EvRailTrail, ask.client = 5, ask.parm = 0;
  ask.colour = 4, ask.colour2 = 3;
  q3_effects_start(ask, 250, live);
  CHECK(live.size() == 2 && live[0].shown.kind == Q3EffectKind::rail);
  const std::array<float, 3> blue = {0, 0, 1}, yellow = {1, 1, 0};
  CHECK(live[0].shown.colour == blue && live[0].shown.colour2 == yellow);
  CHECK(live[1].shown.colour == blue && live[1].shown.colour2 == yellow);
  CHECK(live[1].shown.owner == 5 && live[0].shown.born_ms == 250);
  CHECK(live[0].shown.at.x == 4 && live[0].shown.to.x == 1 && live[0].shown.owner == 5);
  CHECK(live[0].life_ms == 400 && live[1].shown.mark == Q3Mark::energy);
  live.clear();
  ask.parm = 255;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1);
  live.clear();
  // The player's cg_railTrailTime keeps the line longer.
  ask.rail_ms = 1500;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].life_ms == 1500);
  live.clear();
  ask.rail_ms = 400;
  // A missile in a body: blood, and the burst for a rocket but not for plasma.
  // The blood is of the one struck: a missile names them as its other entity, a bullet in
  // its parameter; anything that is no player is nobody's.
  ask.event = gc::kQ3EvMissileHit, ask.parm = 0, ask.weapon = gc::kQ3PlasmaGun, ask.other = 9;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.kind == Q3EffectKind::blood);
  CHECK(live[0].shown.owner == 9);
  ask.event = gc::kQ3EvBulletHitFlesh, ask.parm = 11;
  q3_effects_start(ask, 0, live);
  CHECK(live.back().shown.kind == Q3EffectKind::blood && live.back().shown.owner == 11);
  ask.parm = 500;
  q3_effects_start(ask, 0, live);
  CHECK(live.back().shown.owner == -1);
  live.erase(live.begin() + 1, live.end());
  ask.event = gc::kQ3EvMissileHit, ask.parm = 0;
  ask.weapon = gc::kQ3RocketLauncher;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 3 && live[2].shown.kind == Q3EffectKind::burst);
  live.clear();
  // A bullet on a wall is the machinegun's whatever the entity says; the gauntlet leaves none.
  ask.event = gc::kQ3EvBulletHitWall, ask.weapon = 0;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.mark == Q3Mark::bullet && live[0].life_ms == 600);
  ask.event = gc::kQ3EvMissileMiss, ask.weapon = gc::kQ3Gauntlet;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1);
  live.clear();
  // A score rises for the one who scored only.
  ask.event = gc::kQ3EvScorePlum, ask.other = 3, ask.count = 2, ask.viewer = 4;
  q3_effects_start(ask, 0, live);
  CHECK(live.empty());
  ask.viewer = 3;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.number == 2 && live[0].life_ms == 4000);
  // A sound's event leaves nothing to see.
  ask.event = gc::kQ3EvJump;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1);
}

TEST(a_bullet_by_chance_draws_a_tracer_along_its_way_for_one_listing) {
  Q3EffectAsk ask;
  ask.event = gc::kQ3EvBulletHitWall;
  ask.at = {1000, 0, 0};
  ask.has_muzzle = true;
  ask.muzzle = {0, 0, 0};
  ask.tracer_chance = 1;
  std::vector<Q3LiveEffect> live;
  for (int32_t t = 0; t < 20; ++t) {
    ask.at.y = float(t);
    q3_effects_start(ask, 1000 + t, live);
  }
  int tracers = 0;
  for (const Q3LiveEffect& e : live) {
    if (e.shown.kind != Q3EffectKind::tracer) continue;
    ++tracers;
    // 50 units out at least, 100 long unless the bullet's end comes first.
    CHECK(e.shown.at.x >= 50 && e.shown.at.x <= 1000 - 10 + 0.01f);
    CHECK(e.shown.to.x <= 1000.01f && e.shown.to.x - e.shown.at.x <= 100.01f);
    CHECK(e.shown.width == 1.0f);
  }
  CHECK(tracers == 20);
  // Each bullet's burst keeps the muzzle it left, for its bubbles under water.
  for (const Q3LiveEffect& e : live)
    if (e.shown.kind == Q3EffectKind::burst) CHECK(e.shown.from_muzzle && e.shown.to.x == 0);
  Q3Scene a, b;
  q3_effects_show(live, 1020, a);
  q3_effects_show(live, 1021, b);
  size_t streaks = 0;
  for (const Q3SceneEffect& e : b.effects) streaks += e.kind == Q3EffectKind::tracer ? 1 : 0;
  CHECK(a.effects.size() > b.effects.size() && streaks == 0);

  // None at no chance, none without a muzzle, none from nearer than 100 units; about four in ten
  // at the game's chance.
  std::vector<Q3LiveEffect> none;
  ask.tracer_chance = 0;
  q3_effects_start(ask, 2000, none);
  ask.tracer_chance = 1, ask.has_muzzle = false;
  q3_effects_start(ask, 2001, none);
  ask.has_muzzle = true, ask.at = {90, 0, 0};
  q3_effects_start(ask, 2002, none);
  for (const Q3LiveEffect& e : none) CHECK(e.shown.kind != Q3EffectKind::tracer);
  // No muzzle kept at no chance or with none; a near one still keeps it.
  for (const Q3LiveEffect& e : none) CHECK(e.shown.from_muzzle == (e.shown.at.x == 90));
  std::vector<Q3LiveEffect> some;
  ask.tracer_chance = 0.4f, ask.at = {1000, 0, 0};
  for (int32_t t = 0; t < 500; ++t) q3_effects_start(ask, 3000 + t, some);
  int drawn = 0;
  for (const Q3LiveEffect& e : some) drawn += e.shown.kind == Q3EffectKind::tracer ? 1 : 0;
  CHECK(drawn > 150 && drawn < 250);
}

TEST(a_spread_is_listed_once_and_a_clock_run_back_drops_the_later_born) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.event = gc::kQ3EvShotgun, ask.parm = 77, ask.other = 2;
  q3_effects_start(ask, 500, live);
  Q3Scene late;
  q3_effects_show(live, 900, late);  // the frame came long after: still seen once
  CHECK(late.effects.size() == 1 && late.effects[0].kind == Q3EffectKind::spread);
  CHECK(late.effects[0].number == 77 && late.effects[0].fresh);
  Q3Scene next;
  q3_effects_show(live, 916, next);
  CHECK(next.effects.empty());
  ask.event = gc::kQ3EvPlayerTeleportIn;
  q3_effects_start(ask, 2000, live);
  Q3Scene back;
  q3_effects_show(live, 1500, back);
  CHECK(back.effects.empty() && live.empty());
}

// A rocket's light at the pace its fireball is drawn at (1.6 in the modern look): whole for the
// first half of the ball's 625 ms, gone when it ends; pace 1 keeps the burst's own second.
TEST(a_paced_burst_s_light_ends_with_its_fireball) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.event = gc::kQ3EvMissileMiss, ask.weapon = gc::kQ3RocketLauncher;
  q3_effects_start(ask, 1000, live);
  const auto at = [&](int32_t now) {
    Q3Scene s;
    q3_effects_show(live, now, s);
    CHECK(s.effects.size() == 1 && s.lights.size() == 1 && s.lights[0].effect == 0);
    CHECK(s.effects[0].light_reach == 300.0f);
    CHECK(q3_effect_light_reach(s.effects[0]) == s.lights[0].reach);
    return s.effects[0];
  };
  const float pace = 1.6f;
  CHECK(q3_effect_light_reach(at(1250), pace) == 300.0f);                    // 0.4 of the ball
  CHECK(std::fabs(q3_effect_light_reach(at(1500), pace) - 120.0f) < 0.01f);  // 0.8 of it
  CHECK(q3_effect_light_reach(at(1625), pace) == 0.0f);  // the ball's last frame
  CHECK(q3_effect_light_reach(at(1900), pace) == 0.0f);
  CHECK(q3_effect_light_reach(at(1750)) == 150.0f);  // pace 1: the burst's own second
}

// Drawn between two scenes, a burst's light is as bright as its effect at the drawn moment.
TEST(a_glided_burst_s_light_follows_the_drawn_moment) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.event = gc::kQ3EvMissileMiss, ask.weapon = gc::kQ3RocketLauncher;
  q3_effects_start(ask, 1000, live);
  Q3Scene from, scene;
  from.time_ms = 1500, scene.time_ms = 1750;
  q3_effects_show(live, 1500, from);
  q3_effects_show(live, 1750, scene);
  CHECK(scene.lights.size() == 1 && scene.lights[0].reach == 150.0f);
  q3_scene_glide(from, 0.5f, scene);  // drawn at 1625: 0.625 of its life
  CHECK(std::fabs(scene.effects[0].age - 0.625f) < 1e-5f);
  CHECK(std::fabs(scene.lights[0].reach - 225.0f) < 0.01f);
  CHECK(q3_effect_light_reach(scene.effects[0], 1.6f) < 0.01f);  // its paced ball is over
}

TEST(team_arenas_nail_marks_a_hole_and_its_mine_bursts_as_a_grenade_on_walls_and_bodies) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.at = {1, 2, 3};
  ask.event = gc::kQ3EvMissileMiss, ask.weapon = gc::kQ3Nailgun;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.mark == Q3Mark::hole && !live[0].shown.ball);
  CHECK(live[0].shown.mark_radius == 12);
  live.clear();
  ask.weapon = gc::kQ3ProxLauncher;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.mark == Q3Mark::burn && live[0].shown.ball);
  CHECK(live[0].shown.mark_radius == 64 && live[0].light_reach == 300);
  live.clear();
  // In a body each leaves its blood and its burst.
  ask.event = gc::kQ3EvMissileHit, ask.other = 2;
  for (const int32_t weapon : {gc::kQ3Nailgun, gc::kQ3ProxLauncher}) {
    ask.weapon = weapon;
    q3_effects_start(ask, 0, live);
    CHECK(live.size() == 2 && live[0].shown.kind == Q3EffectKind::blood);
    CHECK(live[1].shown.kind == Q3EffectKind::burst && live[1].shown.weapon == weapon);
    live.clear();
  }
}

TEST(a_kamikaze_s_waves_ball_and_light_come_and_go_on_its_clock) {
  Q3KamikazeLook l = q3_kamikaze_look(0);
  CHECK(l.wave == 0 && l.ball == 0 && l.wave2 == 0 && l.light == 0);
  l = q3_kamikaze_look(1000);  // the first wave half out, whole; the ball growing
  CHECK(std::fabs(l.wave - 7.5f) < 1e-4f && l.wave_fade == 1);
  CHECK(l.ball > 0 && l.ball < 10 && l.light > 0 && l.light < 1000 && l.wave2 == 0);
  l = q3_kamikaze_look(1750);  // the first wave fading halfway
  CHECK(std::fabs(l.wave_fade - 0.5f) < 1e-4f);
  l = q3_kamikaze_look(1999);  // the ball at its widest, its light with it
  CHECK(l.ball > 9.9f && l.light > 990 && std::fabs(l.ball_fade - (1 - 1999.0f / 3000)) < 1e-4f);
  l = q3_kamikaze_look(2125);  // falling back in; the second wave out
  CHECK(std::fabs(l.ball - 5) < 1e-3f && std::fabs(l.ball_share - 0.5f) < 1e-4f);
  CHECK(l.wave == 0 && l.wave2 > 0 && l.wave2_fade == 1);
  l = q3_kamikaze_look(2750);
  CHECK(l.ball == 0 && l.light == 0 && std::fabs(l.wave2 - 6) < 1e-4f);
  CHECK(std::fabs(l.wave2_fade - 0.5f) < 1e-4f);
  CHECK(q3_kamikaze_look(3000).wave2 == 0);
}

TEST(a_juiced_sphere_swells_and_squats_over_its_last_two_seconds) {
  CHECK(q3_juiced_look(3000).wide == 1 && q3_juiced_look(3000).tall == 1);
  const Q3JuicedLook l = q3_juiced_look(4000);
  CHECK(std::fabs(l.wide - 1.15f) < 1e-5f && std::fabs(l.tall - 0.85f) < 1e-5f);
  CHECK(std::fabs(q3_juiced_look(5000).wide - 1.3f) < 1e-5f);
}

TEST(team_arena_s_events_leave_a_blast_a_sphere_s_flare_and_a_burst_holder) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.at = {10, 20, 30};
  ask.event = gc::kQ3EvKamikaze;
  q3_effects_start(ask, 1000, live);
  CHECK(live.size() == 1 && live[0].shown.kind == Q3EffectKind::kamikaze);
  CHECK(live[0].life_ms == kQ3KamikazeMs);
  Q3Scene scene;
  q3_effects_show(live, 2000, scene);  // its ball's light, yellowing white to white
  CHECK(scene.lights.size() == 1 && scene.lights[0].reach > 0);
  CHECK(scene.lights[0].colour[0] == 1 && scene.lights[0].colour[2] > 0.4f);
  live.clear();

  ask.event = gc::kQ3EvObeliskExplode;  // a rocket's ball over its foot, no mark
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.weapon == gc::kQ3RocketLauncher && live[0].shown.ball);
  CHECK(live[0].shown.at.z == 94 && live[0].shown.mark == Q3Mark::none);
  CHECK(live[0].life_ms == 600 && live[0].light_reach == 300);
  live.clear();

  ask.event = gc::kQ3EvInvulnerabilityImpact, ask.angles = {90, 45, 0};
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.kind == Q3EffectKind::shield_hit);
  CHECK(live[0].shown.angles.x == 90 && live[0].shown.angles.y == 45 && live[0].life_ms == 1000);
  live.clear();

  ask.event = gc::kQ3EvJuiced;
  q3_effects_start(ask, 0, live);
  Q3Scene early, late, after;
  q3_effects_show(live, 4000, early);
  CHECK(early.effects.size() == 1 && early.effects[0].kind == Q3EffectKind::juiced);
  q3_effects_show(live, 5000, late);  // its holder bursts as it ends
  CHECK(late.effects.size() == 1 && late.effects[0].kind == Q3EffectKind::gibs);
  CHECK(late.effects[0].born_ms == 5000 && late.effects[0].fresh);
  q3_effects_show(live, 5100, after);
  CHECK(after.effects.size() == 1 && !after.effects[0].fresh);
}
