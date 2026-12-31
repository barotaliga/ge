// The map things the shared rules spawn, the trains, plats, buttons and triggers (variant.hpp):
// a train along its corners, a plat's ride and its field, a button pressed and returned, the
// triggers (once, multiple, shootable, teleport, push, hurt, the gates) and the teleporting train.
//
// ge:summary The shared rules' map things: trains, plats, buttons and the triggers
// ge:keywords rules-common func_train func_plat func_button trigger_multiple trigger_teleport
// ge:keywords trigger_push trigger_hurt
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#include "shooters_edge/games/q1/server/rules_common_map_internal.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {

using namespace detail::common_map;

// The train's (below): its own clock, its next think at a time, and a crush that hurts what
// blocks it at most twice a second.
namespace {

float train_ltime(A& q) { return q.f(q.self(), q.L.f.ltime); }

void train_then_at(A& q, Fn fn, float at) {
  q.set_i(q.self(), q.L.f.think, q.fn(fn));
  q.set_f(q.self(), q.L.f.nextthink, at);
}

void train_crush(A& q, St how) {
  const int32_t me = q.self();
  if (q.time() < q.f(me, f_attack_finished)) return;
  q.set_f(me, f_attack_finished, q.time() + 0.5f);
  q.set_i(q.other(), f_deathtype, q.s(how));
  damage(q, q.other(), me, me, q.f(me, f_dmg));
}

}  // namespace

// THE TRAIN (func_train), a moving platform: a brush that rides its path of corners (dm2's three
// shuttle along their ledges; the campaign's carry and crush). It waits at each corner for that
// corner's .wait (none when unset; -1 stops it until used again), crushes what blocks it for .dmg
// (2) and rides at .speed (100). Its lowest corner is the one that rides the path. Sounds 1 gives
// it a voice.
void train_blocked(A& q) { train_crush(q, s_crushed); }

void train_arrived(A& q) {
  const int32_t me = q.self();
  if (!q.is(q.i(me, q.L.f.noise1), ""))
    q.sound(me, kChanVoice, q.i(me, q.L.f.noise1), 1, kAttnNorm);
  if (q.f(me, f_wait) < 0) {  // stops here until used
    q.set_i(me, q.L.f.use, q.fn(fn_train_next));
    return;
  }
  if (q.f(me, f_wait) > 0) {
    train_then_at(q, fn_train_next, train_ltime(q) + q.f(me, f_wait));
    return;
  }
  train_next(q);
}

void train_next(A& q) {
  const int32_t me = q.self();
  const int32_t corner = q.find(q.world(), q.L.f.targetname, q.i(me, q.L.f.target));
  if (corner == 0) {
    q.objerror({q.s(s_a_train_s_path), q.i(me, q.L.f.target)});
    return;
  }
  q.set_i(me, q.L.f.use, q.fn(fn_noop));
  q.set_i(me, q.L.f.target, q.i(corner, q.L.f.target));
  q.set_f(me, f_wait, q.f(corner, f_wait));
  if (!q.is(q.i(me, q.L.f.noise), "")) q.sound(me, kChanVoice, q.i(me, q.L.f.noise), 1, kAttnNorm);
  calc_move(q, q.v(corner, q.L.f.origin) - q.v(me, q.L.f.mins), q.f(me, f_speed),
            q.fn(fn_train_arrived));
}

// Once every corner has spawned: stood on its first, and away unless something names it.
void train_place(A& q) {
  const int32_t me = q.self();
  const int32_t corner = q.find(q.world(), q.L.f.targetname, q.i(me, q.L.f.target));
  if (corner == 0) {
    q.objerror({q.s(s_a_train_cannot_find), q.i(me, q.L.f.target)});
    return;
  }
  q.set_i(me, q.L.f.target, q.i(corner, q.L.f.target));
  q.setorigin(me, q.v(corner, q.L.f.origin) - q.v(me, q.L.f.mins));
  if (q.is(q.i(me, q.L.f.targetname), ""))
    train_then_at(q, fn_train_next, train_ltime(q) + 0.1f);
  else
    q.set_i(me, q.L.f.use, q.fn(fn_train_next));
}

void func_train(A& q) {
  const int32_t me = q.self();
  if (q.f(me, f_speed) == 0) q.set_f(me, f_speed, 100);
  if (q.f(me, f_dmg) == 0) q.set_f(me, f_dmg, 2);
  if (q.is(q.i(me, q.L.f.target), "")) q.objerror({q.s(s_a_train_needs_a_path)});
  if (q.f(me, q.L.f.sounds) == 1) {
    q.set_i(me, q.L.f.noise, q.s(s_plats_train2_wav));
    q.set_i(me, q.L.f.noise1, q.s(s_plats_train1_wav));
    q.precache_sound(q.i(me, q.L.f.noise));
    q.precache_sound(q.i(me, q.L.f.noise1));
  }
  q.set_v(me, q.L.f.angles, {0, 0, 0});
  brush_start(q);
  q.set_i(q.self(), q.L.f.blocked, q.fn(fn_train_blocked));
  q.set_i(q.self(), q.L.f.use, q.fn(fn_noop));
  train_then_at(q, fn_train_place, train_ltime(q) + 0.1f);
}

void plat_hit_top(A& q) {
  const int32_t me = q.self();
  q.sound(me, kChanVoice, q.i(me, q.L.f.noise2), 1, kAttnNorm);
  q.set_f(me, f_state, kStateTop);
  q.set_i(me, q.L.f.think, q.fn(fn_plat_go_down));
  q.set_f(me, q.L.f.nextthink, q.f(me, q.L.f.ltime) + 3);
}

void plat_hit_bottom(A& q) {
  q.sound(q.self(), kChanVoice, q.i(q.self(), q.L.f.noise2), 1, kAttnNorm);
  q.set_f(q.self(), f_state, kStateBottom);
}

void plat_go_down(A& q) {
  q.sound(q.self(), kChanVoice, q.i(q.self(), q.L.f.noise1), 1, kAttnNorm);
  q.set_f(q.self(), f_state, kStateDown);
  calc_move(q, q.v(q.self(), f_pos2), q.f(q.self(), f_speed), q.fn(fn_plat_hit_bottom));
}

void plat_blocked(A& q) {
  q.set_i(q.other(), f_deathtype, q.s(s_squished));
  damage(q, q.other(), q.self(), q.self(), 1);
  const float state = q.f(q.self(), f_state);
  if (state == kStateUp) {
    plat_go_down(q);
  } else if (state == kStateDown) {
    plat_go_up(q);
  }
}

// The field on top of a lowered plat: a player standing on it rides it up.
void plat_field_touch(A& q) {
  const int32_t o = q.other();
  if (!q.is(q.i(o, q.L.f.classname), "player") | (q.f(o, q.L.f.health) <= 0)) return;
  const int32_t field = q.self();
  q.set_self(q.i(field, q.L.f.owner));
  const float state = q.f(q.self(), f_state);
  if (state == kStateBottom) {
    if (!plat_waits(q)) plat_go_up(q);
  } else if (state == kStateTop) {
    q.set_f(q.self(), q.L.f.nextthink, q.f(q.self(), q.L.f.ltime) + 1);
  }
  q.set_self(field);
}

// A named plat waits at its top until it is used; then it is an ordinary plat.
void plat_use(A& q) {
  if (q.f(q.self(), f_state) != kStateWaiting) return;
  plat_go_down(q);
}

void func_plat(A& q) {
  brush_start(q);
  plat_sounds(q);
  const int32_t me = q.self();
  q.set_i(me, q.L.f.blocked, q.fn(fn_plat_blocked));
  if (q.f(me, f_speed) == 0) q.set_f(me, f_speed, 150);
  q.set_v(me, f_pos1, q.v(me, q.L.f.origin));  // the top: where the map put it
  if (on(q.f(me, f_height))) {
    q.set_v(me, f_pos2, q.v(me, f_pos1) - Vec3{0, 0, 1} * q.f(me, f_height));
  } else {
    q.set_v(me, f_pos2, q.v(me, f_pos1) - Vec3{0, 0, 1} * (q.v(me, q.L.f.size).z - 8));
  }
  if (!q.is(q.i(me, q.L.f.targetname), "")) {
    q.set_f(me, f_state, kStateWaiting);
    q.set_i(me, q.L.f.use, q.fn(fn_plat_use));
  } else {
    q.setorigin(me, q.v(me, f_pos2));
    q.set_f(q.self(), f_state, kStateBottom);
  }
  plat_spawn_field(q);
}

void button_return(A& q) {
  q.set_f(q.self(), f_state, kStateDown);
  calc_move(q, q.v(q.self(), f_pos1), q.f(q.self(), f_speed), q.fn(fn_noop));
  q.set_f(q.self(), q.L.f.frame, 0);
  if (on(q.f(q.self(), q.L.f.max_health)))
    q.set_f(q.self(), q.L.f.takedamage, kDamageYes);  // a shot one can be shot again
}

void button_pressed(A& q) {
  const int32_t me = q.self();
  q.set_f(me, f_state, kStateTop);
  q.set_f(me, q.L.f.frame, 1);
  q.set_i(me, q.L.f.think, q.fn(fn_button_return));
  q.set_f(me, q.L.f.nextthink, q.f(me, q.L.f.ltime) + q.f(me, f_wait));
  use_targets(q);
}

void button_touch(A& q) {
  if (!q.is(q.i(q.other(), q.L.f.classname), "player")) return;
  q.set_ge(g_activator, q.other());
  button_fire(q);
}

void button_use(A& q) {
  q.set_ge(g_activator, q.other());
  button_fire(q);
}

// A button the map gives health is pressed by a blow that takes it.
void button_killed(A& q) {
  q.set_ge(g_activator, q.ge(g_damage_attacker));
  q.set_f(q.self(), q.L.f.health, q.f(q.self(), q.L.f.max_health));
  q.set_f(q.self(), q.L.f.takedamage, kDamageNo);
  button_fire(q);
}

void func_button(A& q) {
  set_movedir(q);
  brush_start(q);
  button_sounds(q);
  const int32_t me = q.self();
  q.set_i(me, q.L.f.touch, q.fn(fn_button_touch));
  q.set_i(me, q.L.f.use, q.fn(fn_button_use));
  if (q.f(me, f_speed) == 0) q.set_f(me, f_speed, 40);
  if (q.f(me, f_wait) == 0) q.set_f(me, f_wait, 1);
  if (q.f(me, f_lip) == 0) q.set_f(me, f_lip, 4);
  q.set_v(me, f_pos1, q.v(me, q.L.f.origin));
  q.set_v(me, f_pos2, far_end(q, me));
  q.set_f(me, f_state, kStateBottom);
  if (on(q.f(me, q.L.f.health))) {
    q.set_f(me, q.L.f.max_health, q.f(me, q.L.f.health));
    q.set_f(me, q.L.f.takedamage, kDamageYes);
    q.set_i(me, f_th_die, q.fn(fn_button_killed));
    q.set_i(me, q.L.f.touch, q.fn(fn_noop));  // only a blow presses it
  }
}

// Ready again after its wait; a shootable one (Quake's rules) takes blows again at full health.
void trigger_ready(A& q) {
  const int32_t me = q.self();
  if (quake_rules(q) && (q.f(me, q.L.f.max_health) > 0)) {
    q.set_f(me, q.L.f.health, q.f(me, q.L.f.max_health));
    q.set_f(me, q.L.f.takedamage, kDamageYes);
    q.set_f(me, q.L.f.solid, kSolidBbox);
    return;
  }
  q.set_f(me, q.L.f.solid, kSolidTrigger);
}

void trigger_touch(A& q) {
  const int32_t o = q.other();
  if (!q.is(q.i(o, q.L.f.classname), "player") | (q.f(o, q.L.f.health) <= 0)) return;
  // Quake's rules: a trigger with an angle fires only for a player facing within 90 degrees of it.
  const Vec3 dir = q.v(q.self(), q.L.f.movedir);
  if (quake_rules(q) && !same_vec(dir, {0, 0, 0})) {
    q.makevectors(q.v(o, q.L.f.angles));
    if (dot(q.v_forward(), dir) < 0) return;
  }
  q.set_ge(g_activator, q.other());
  trigger_fire(q);
}

// A shootable trigger (Quake's rules) fires on the blow that takes its health; the one who struck
// it is the activator.
void trigger_killed(A& q) {
  q.set_ge(g_activator, q.ge(g_damage_attacker));
  q.set_f(q.self(), q.L.f.takedamage, kDamageNo);
  trigger_fire(q);
}

namespace {

// Quake's rules: a trigger the map gives health is solid and fired only by blows.
void trigger_shootable(A& q) {
  const int32_t me = q.self();
  if (!quake_rules(q) || (q.f(me, q.L.f.health) <= 0)) return;
  q.set_f(me, q.L.f.max_health, q.f(me, q.L.f.health));
  q.set_i(me, f_th_die, q.fn(fn_trigger_killed));
  q.set_f(me, q.L.f.takedamage, kDamageYes);
  q.set_f(me, q.L.f.solid, kSolidBbox);
  q.set_i(me, q.L.f.touch, q.fn(fn_noop));  // only a blow fires it
  q.setorigin(me, q.v(me, q.L.f.origin));
}

}  // namespace

void trigger_use(A& q) {
  q.set_ge(g_activator, q.other());
  trigger_fire(q);
}

void trigger_multiple(A& q) {
  if (q.f(q.self(), f_wait) == 0) q.set_f(q.self(), f_wait, 0.2f);
  trigger_start(q);
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_trigger_touch));
  q.set_i(q.self(), q.L.f.use, q.fn(fn_trigger_use));
  trigger_shootable(q);
}

void trigger_once(A& q) {
  q.set_f(q.self(), f_wait, -1);
  trigger_start(q);
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_trigger_touch));
  q.set_i(q.self(), q.L.f.use, q.fn(fn_trigger_use));
  trigger_shootable(q);
}

// A teleporter with a name works for 0.2 s after each use, and takes even what stands still in it:
// how a map brings out the monsters waiting in a closed room.
void teleport_use(A& q) {
  q.set_f(q.self(), q.L.f.nextthink, q.time() + 0.2f);
  q.set_i(q.self(), q.L.f.think, q.fn(fn_teleport_shut));
  q.set_gf(q.L.g.force_retouch, 2);
}
void teleport_shut(A&) {}

// Sends what the variant lets it to the destination named by .target, even a moving one. A monster
// arrives as it left, turned the destination's way; a player is thrown out of it.
void teleport_touch(A& q) {
  const int32_t me = q.self();
  if (!q.is(q.i(me, q.L.f.targetname), "") & (q.f(me, q.L.f.nextthink) < q.time())) return;
  if (!teleport_takes(q, q.other())) return;
  use_targets(q);
  const int32_t dest = q.find(q.world(), q.L.f.targetname, q.i(q.self(), q.L.f.target));
  if (dest == 0) {
    q.objerror({q.s(s_teleporter_no_destination), q.i(q.self(), q.L.f.target)});
    return;
  }
  q.makevectors(q.v(dest, q.L.f.angles));
  const int32_t o = q.other();
  // Quake's rules: a flash where they leave and one 32 ahead of where they arrive.
  if (teleport_flashes(q)) {
    quake_flash(q, q.v(o, q.L.f.origin));
    quake_flash(q, q.v(dest, q.L.f.origin) + q.v_forward() * 32);
  }
  q.setorigin(o, q.v(dest, q.L.f.origin));
  q.set_v(o, q.L.f.angles, q.v(dest, q.L.f.angles));
  if (q.is(q.i(o, q.L.f.classname), "player")) {
    q.set_f(o, q.L.f.fixangle, 1);
    q.set_v(o, q.L.f.velocity, q.v_forward() * 300);
    q.set_f(o, q.L.f.teleport_time, q.time() + 0.7f);
    const float flags = q.f(o, q.L.f.flags);
    q.set_f(o, q.L.f.flags, flags - band(flags, kFlOnground));
  }
  if (!teleport_flashes(q)) q.sound(o, kChanVoice, q.s(s_r_tele1_wav), 1, kAttnNorm);
  teleport_arrived(q, q.other());
}

void trigger_teleport(A& q) {
  trigger_start(q);
  // Quake's rules: a teleporter hums from its middle unless spawnflag 2 keeps it quiet.
  if (teleport_flashes(q) && (band(q.f(q.self(), q.L.f.spawnflags), 2) == 0)) {
    const Vec3 mid = (q.v(q.self(), q.L.f.mins) + q.v(q.self(), q.L.f.maxs)) * 0.5f;
    q.precache_sound(q.s(s_hum1_wav));
    q.ambientsound(mid, q.s(s_hum1_wav), 0.5f, kAttnStatic);
  }
  if (teleport_flashes(q))
    for (const St s : {s_r_tele1_wav, s_r_tele2_wav, s_r_tele3_wav, s_r_tele4_wav, s_r_tele5_wav})
      q.precache_sound(q.s(s));
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_teleport_touch));
  q.set_i(q.self(), q.L.f.use, q.fn(fn_teleport_use));
  if (q.is(q.i(q.self(), q.L.f.target), "")) q.objerror({q.s(s_teleporter_needs_target)});
}

// Pushes whatever is in it along its angle at .speed (1000 when not set).
void push_touch(A& q) {
  const int32_t o = q.other();
  if ((q.f(o, q.L.f.health) <= 0) | (q.f(o, q.L.f.movetype) == kMovetypeNone)) return;
  q.set_v(o, q.L.f.velocity, q.v(q.self(), q.L.f.movedir) * q.f(q.self(), f_speed) * 10);
  if (!quake_rules(q)) return;
  // Quake's rules: a player hears the wind at most every 1.5 s; spawnflag 1 pushes once.
  if (q.is(q.i(o, q.L.f.classname), "player") & (q.time() >= q.f(o, f_push_heard))) {
    q.sound(o, kChanAuto, q.s(s_windfly_wav), 1, kAttnNorm);
    q.set_f(o, f_push_heard, q.time() + 1.5f);
  }
  if (band(q.f(q.self(), q.L.f.spawnflags), 1) != 0) q.remove(q.self());
}

void trigger_push(A& q) {
  trigger_start(q);
  if (quake_rules(q)) q.precache_sound(q.s(s_windfly_wav));
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_push_touch));
  if (q.f(q.self(), f_speed) == 0) q.set_f(q.self(), f_speed, 1000);
}

// Hurts whatever is in it by .dmg (5 when not set) once a second.
void hurt_ready(A& q) { q.set_f(q.self(), q.L.f.solid, kSolidTrigger); }

void hurt_touch(A& q) {
  if (q.f(q.other(), q.L.f.takedamage) == 0) return;
  q.set_f(q.self(), q.L.f.solid, kSolidNot);
  q.set_i(q.other(), f_deathtype, q.s(s_hurt));
  damage(q, q.other(), q.self(), q.self(), q.f(q.self(), f_dmg));
  q.set_i(q.self(), q.L.f.think, q.fn(fn_hurt_ready));
  q.set_f(q.self(), q.L.f.nextthink, q.time() + 1);
}

void trigger_hurt(A& q) {
  trigger_start(q);
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_hurt_touch));
  if (q.f(q.self(), f_dmg) == 0) q.set_f(q.self(), f_dmg, 5);
}

// THE EPISODES: Quake's gates by the runes' bits in `serverflags`, kept from map to map, and the
// trigger only the full game's packs fire. The arena and the campaign share them.
// Stands (blocking the hall) once its episode is done.
void func_episodegate(A& q) {
  if (band(q.gf(q.L.g.serverflags), q.f(q.self(), q.L.f.spawnflags)) == 0) {
    q.remove(q.self());
    return;
  }
  func_wall(q);
}

// Gone once all four episodes are done.
void func_bossgate(A& q) {
  if (band(q.gf(q.L.g.serverflags), 15) == 15) {
    q.remove(q.self());
    return;
  }
  func_wall(q);
}

// Acts as a trigger_once on the full game's packs; on the shareware ones it only shows its message.
void onlyregistered_touch(A& q) {
  const int32_t me = q.self();
  const int32_t other = q.other();
  if (!q.is(q.i(other, q.L.f.classname), "player") | (q.f(other, q.L.f.health) <= 0)) return;
  if (q.f(me, f_attack_finished) > q.time()) return;
  q.set_f(me, f_attack_finished, q.time() + 2);
  if (on(q.cvar(q.s(s_registered)))) {
    q.set_i(me, q.L.f.message, q.s(s_empty));
    q.set_ge(g_activator, other);
    q.set_f(me, f_wait, -1);
    trigger_fire(q);
    return;
  }
  if (!q.is(q.i(me, q.L.f.message), "")) {
    q.centerprint(other, {q.i(me, q.L.f.message)});
    q.sound(other, kChanBody, q.s(s_misc_talk_wav), 1, kAttnNorm);
  }
}

void trigger_onlyregistered(A& q) {
  trigger_start(q);
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_onlyregistered_touch));
}

// A teleport destination that moves: once used it rides its path of corners round at .speed
// (100 when not set), a teleporter naming it sending a player to wherever it is.
void teleporttrain_next(A& q) {
  const int32_t me = q.self();
  const int32_t corner = q.find(q.world(), q.L.f.targetname, q.i(me, q.L.f.target));
  if (corner == 0) {
    q.set_v(me, q.L.f.velocity, {0, 0, 0});
    return;
  }
  q.set_i(me, q.L.f.target, q.i(corner, q.L.f.target));
  const Vec3 delta = q.v(corner, q.L.f.origin) - q.v(me, q.L.f.origin);
  if (q.vlen(delta) < 1) {
    q.set_i(me, q.L.f.think, q.fn(fn_teleporttrain_next));
    q.set_f(me, q.L.f.nextthink, q.time() + 0.1f);
    return;
  }
  q.set_v(me, q.L.f.velocity, q.normalize(delta) * q.f(me, f_speed));
  q.set_i(me, q.L.f.think, q.fn(fn_teleporttrain_next));
  q.set_f(me, q.L.f.nextthink, q.time() + q.vlen(delta) / q.f(me, f_speed));
}

void teleporttrain_use(A& q) {
  if (!same_vec(q.v(q.self(), q.L.f.velocity), {0, 0, 0})) return;  // already riding
  q.set_i(q.self(), q.L.f.use, q.fn(fn_noop));
  teleporttrain_next(q);
}

void misc_teleporttrain(A& q) {
  const int32_t me = q.self();
  if (q.f(me, f_speed) == 0) q.set_f(me, f_speed, 100);
  if (q.is(q.i(me, q.L.f.target), "")) q.objerror({q.s(s_a_teleport_train_needs)});
  q.precache_model(q.s(s_teleport_mdl));
  q.set_f(me, q.L.f.solid, kSolidNot);
  q.set_f(me, q.L.f.movetype, kMovetypeNoclip);
  q.set_v(me, q.L.f.avelocity, {100, 200, 300});
  q.setmodel(me, q.s(s_teleport_mdl));
  q.setsize(me, {0, 0, 0}, {0, 0, 0});
  q.setorigin(me, q.v(me, q.L.f.origin));
  q.set_i(me, q.L.f.use, q.fn(fn_teleporttrain_use));
  if (q.is(q.i(me, q.L.f.targetname), "")) {  // unnamed: it rides from the start
    q.set_i(me, q.L.f.think, q.fn(fn_teleporttrain_use));
    q.set_f(me, q.L.f.nextthink, q.time() + 0.1f);
  }
}

}  // namespace shooters_edge::server::rules::SE_RULES_NS
