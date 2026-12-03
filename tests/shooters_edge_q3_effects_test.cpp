// Quake III Arena's effects (games/shooters_edge/q3/client/q3_effects.hpp) and its direction
// byte (q3/defs/q3_dirs.hpp): the byte read both ways, each event's effect, a burst's mark
// stamped once, its light whole then fading, an effect's age and end, a clock run back.
//
// ge:summary Tests Quake III Arena's effects from events and the direction byte's table
// ge:keywords test q3 effects burst mark rail-trail blood plum direction-byte
// ge:skill shooter testing
#include <array>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/client/q3_effects.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_dirs.hpp"

namespace gc = ge::classic;
using namespace shooters_edge::client;

TEST(a_direction_byte_reads_both_ways) {
  for (int32_t b = 0; b < gc::kQ3Dirs; b++) {
    const std::array<float, 3> d = gc::q3_dir_of(b);
    CHECK(std::fabs(d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - 1.0f) < 1e-4f);
    CHECK(gc::q3_dir_byte(d) == b);
  }
  CHECK(gc::q3_dir_of(-1) == (std::array<float, 3>{}));
  CHECK(gc::q3_dir_of(gc::kQ3Dirs) == (std::array<float, 3>{}));
  const std::array<float, 3> up = gc::q3_dir_of(gc::q3_dir_byte({0.0f, 0.0f, 1.0f}));
  CHECK(up[2] == 1.0f);
}

TEST(a_rocket_on_a_wall_bursts_marks_once_and_lights_then_fades) {
  std::vector<Q3LiveEffect> live;
  Q3EffectAsk ask;
  ask.event = gc::kQ3EvMissileMiss, ask.weapon = gc::kQ3RocketLauncher;
  ask.parm = gc::q3_dir_byte({0.0f, 0.0f, 1.0f});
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
  ask.event = gc::kQ3EvRailTrail, ask.client = 5, ask.parm = 0;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 2 && live[0].shown.kind == Q3EffectKind::rail);
  CHECK(live[0].shown.at.x == 4 && live[0].shown.to.x == 1 && live[0].shown.owner == 5);
  CHECK(live[0].life_ms == 400 && live[1].shown.mark == Q3Mark::energy);
  live.clear();
  ask.parm = 255;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1);
  live.clear();
  // A missile in a body: blood, and the burst for a rocket but not for plasma.
  ask.event = gc::kQ3EvMissileHit, ask.parm = 0, ask.weapon = gc::kQ3PlasmaGun;
  q3_effects_start(ask, 0, live);
  CHECK(live.size() == 1 && live[0].shown.kind == Q3EffectKind::blood);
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
