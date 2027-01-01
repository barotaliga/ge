// Quake II's levels kept and its games saved (q2_save.hpp states the rules, the chunks and
// the contract; the facts are the clean-room note's, porting/shooters-edge/q2-campaign.md).
//
// Every part is walked by ONE template, run by the save's Writer to write and by its Reader to
// read, so a field saved is a field loaded. A kept level is the same walk's bytes held in memory.
// An index read is checked against what it indexes before the rules can use it. The calls the
// game makes are in q2_save_game.cpp.
//
// ge:summary Quake II's state walked once for a kept level, a save's writer and its reader
// ge:keywords q2_save describe chunk save-walk
// ge:skill shooter save
// ge:test tests/shooters_edge_q2_save_test.cpp
#include "shooters_edge/games/q2/server/q2_save.hpp"

#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_save_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_save;

namespace detail::q2_save {

// A count or index the reader takes only within least..most.
template <class Io>
bool within(Io& io, int64_t v, int64_t least, int64_t most, const char* what) {
  if (v >= least && v <= most) return true;
  io.fail("the save's " + std::string(what) + " is " + std::to_string(v) + ", outside " +
          std::to_string(least) + ".." + std::to_string(most) + ": the file is damaged");
  return false;
}

// A table that grows as packs add rows (the items held, the ammo): its length first from version
// 12 (`old` before), the rows past it left empty on reading.
template <class Io, class T, size_t N>
void grown(Io& io, T (&rows)[N], uint32_t old) {
  uint32_t n = N;
  if (io.version() >= 12)
    io(n);
  else
    n = old;
  if constexpr (Io::kReading) {
    if (!within(io, n, 0, int64_t(N), "table length")) return;
    for (T& r : rows) r = T{};
  }
  for (uint32_t i = 0; i < n; i++) io(rows[i]);
}

// A vector's length, the vector sized to it on reading.
template <class Io, class T>
void sized(Io& io, std::vector<T>& v) {
  uint32_t n = static_cast<uint32_t>(v.size());
  io.length(n, 1);
  if constexpr (Io::kReading) v.resize(n);
}

template <class Io>
void v3(Io& io, sh::Vec3f& v) {
  io(v.x);
  io(v.y);
  io(v.z);
}

template <class Io>
void entity(Io& io, Q2Entity& e) {
  io(e.respawn_at);
  io(e.think_at);
  io(e.touched_at);
  io(e.until);
  io(e.tick_at);
  const auto counted = [&io](auto& f, auto v) {  // a field that counts its changes, set whole
    io(v);
    f = v;
  };
  counted(e.classname, std::string(e.classname));
  for (std::string* t : {&e.targetname, &e.target}) io(*t);
  counted(e.model, std::string(e.model));
  for (std::string* t : {&e.message, &e.killtarget, &e.team, &e.pathtarget, &e.noise, &e.map})
    io(*t);
  for (int* n : {&e.modelindex, &e.spawnflags}) io(*n);
  counted(e.item, int(e.item));
  for (int* n : {&e.block, &e.owner}) io(*n);
  for (float* f : {&e.speed, &e.accel, &e.decel, &e.wait, &e.lip, &e.delay, &e.random}) io(*f);
  for (int* n : {&e.dmg, &e.health, &e.max_health, &e.sounds, &e.state}) io(*n);
  counted(e.team_master, int(e.team_master));
  for (int* n : {&e.think, &e.activator, &e.frames}) io(*n);
  for (float* f : {&e.rest, &e.now_speed, &e.next_speed, &e.top, &e.decel_span}) io(*f);
  for (int* n : {&e.arrive, &e.count, &e.frame, &e.needs, &e.aim}) io(*n);
  for (sh::Vec3f* v :
       {&e.origin, &e.angles, &e.mins, &e.maxs, &e.dir, &e.closed, &e.open, &e.velocity, &e.dest,
        &e.avelocity, &e.adest, &e.closed_angles, &e.open_angles, &e.axis})
    v3(io, *v);
  io(e.hidden);
  counted(e.gone, bool(e.gone));
  counted(e.solid, bool(e.solid));
  for (bool* b : {&e.trigger, &e.moved, &e.last, &e.accelerated, &e.turns}) io(*b);
  counted(e.box, bool(e.box));
  io(e.on);
  io.since(3, e.coop_taken, false);
  io.since(5, e.corpse, false);
}

// A boss's own (Ground Zero's, q2_gz_bosses.cpp).
template <class Io>
void boss_mind(Io& io, Q2Boss& b) {
  for (int* n : {&b.move, &b.frame}) io(*n);
  for (double* d : {&b.timer, &b.rail_at, &b.rockets_at, &b.blaster_end, &b.tongue_at, &b.coop_at})
    io(*d);
  for (bool* f : {&b.blind, &b.bias, &b.angered, &b.manual}) io(*f);
  v3(io, b.saved);
  v3(io, b.beam_last);
  for (int* n : {&b.step, &b.brood[0], &b.brood[1], &b.multiplier}) io(*n);
  for (double* d : {&b.invulnerable_until, &b.quad_until, &b.double_until}) io(*d);
  for (int* n : {&b.dying, &b.legs}) io(*n);
  io(b.legs_at);
}

// The rest of a monster's mind (chunk version 15): what a loaded game left at its defaults
// before, so a monster of a mission pack, a Ground Zero boss or one weighing its footsteps went
// its own way after a load.
template <class Io>
void more_mind(Io& io, Q2Monster& m) {
  for (bool* f : {&m.start_solid, &m.spat, &m.swimming, &m.chant, &m.beam_heal, &m.call_back,
                  &m.blind, &m.revived})
    io(*f);
  for (double* d : {&m.screen_flash, &m.shield_flash, &m.beam_until, &m.job_since, &m.job_until,
                    &m.repair_rest, &m.grow_until, &m.stage_until, &m.dodge_until, &m.next_duck,
                    &m.blind_delay, &m.jump_at, &m.patient_since, &m.hint_check, &m.hint_wait})
    io(*d);
  for (int* n : {&m.shield, &m.beam, &m.job, &m.job_target, &m.still, &m.called, &m.call,
                 &m.commander, &m.stage, &m.turret_frame, &m.strafe, &m.bad_medic[0],
                 &m.bad_medic[1], &m.hint_node, &m.hint_goal})
    io(*n);
  for (sh::Vec3f* v : {&m.beam_from[0], &m.beam_from[1], &m.beam_to[0], &m.beam_to[1], &m.job_goal,
                       &m.still_at, &m.mount, &m.blind_at})
    v3(io, *v);
  boss_mind(io, m.boss);
  gc::SqMonsterPose& p = m.pose;
  io(p.shown);
  io(p.shown_run.first);
  io(p.shown_run.last);
  io(p.cue_fidget);
  io(p.heard);
}

template <class Io>
void monster(Io& io, Q2Monster& m) {
  for (int* n : {&m.entity, &m.kind, &m.enemy}) io(*n);
  io(m.ideal_yaw);
  v3(io, m.velocity);
  io(m.on_ground);
  v3(io, m.last_sight);
  for (double* d : {&m.seen_at, &m.attack_finished, &m.busy_until, &m.fire_at, &m.burst_until})
    io(*d);
  io(m.attack);
  io(m.burst_frame);
  io(m.pain_at);
  io(m.pain_hold);
  io(m.gravity);
  io(m.corner);
  io(m.combat);
  for (bool* b : {&m.hold, &m.ambush, &m.waiting, &m.dead}) io(*b);
  io(m.item);
  io(m.loops);
  io(m.aimed);
  v3(io, m.aim_at);
  io(m.leaping);
  io(m.struck);
  io(m.screen);
  io(m.died_at);
  io(m.end_at);
  io(m.boom_step);
  io(m.patient);
  io(m.old_enemy);
  io(m.revive_at);
  io(m.claimed);
  io(m.spare);
  io(m.used_at);
  io.since(2, m.duck_frame, -1);
  io.since(2, m.duck_fresh, false);
  io.since(2, m.duck_shoot, false);
  io.since(2, m.ducked, false);
  io.since(2, m.duck_hold, 0.0);
  io.since(2, m.duck_pose, -1);
  gc::SqMonsterPose& p = m.pose;
  io(p.act);
  io(p.span.first);
  io(p.span.last);
  io(p.frame);
  io(p.slot);
  io(p.cue_attack);
  io(p.cue_pain);
  v3(io, p.last);
  io.since(6, m.water_level, 0);
  io.since(6, m.water_type, 0);
  io.since(6, m.in_water, false);
  io.since(6, m.air_until, 12.0);
  io.since(6, m.liquid_hurt_at, 0.0);
  io.since(7, m.corner_wait, 0.0);
  if (io.version() >= 7) {  // a noise it goes to, and its hunt out of sight
    io(m.sound_target);
    v3(io, m.sound_at);
    io(m.sound_time);
    io(m.lost);
    io(m.on_trail);
    v3(io, m.goal);
    io(m.trail_time);
    io(m.search_time);
    io(m.idle_at);
    io(m.side_step);
    v3(io, m.real_goal);
  }
  io.since(8, m.run_shoot, -1);
  io.since(8, m.head_shot, false);
  io.since(8, m.death_run, -1);
  io.since(8, m.stomp, -1);
  io.since(8, m.flies_at, 0.0);
  io.since(8, m.slide, false);
  io.since(8, m.slide_left, false);
  io.since(8, m.pose.pain_run.first, int16_t{-1});
  io.since(8, m.pose.pain_run.last, int16_t{-1});
  io.since(11, m.lost_combat, std::string());
  io.since(14, m.anger, -1);
  if (io.version() >= 15) more_mind(io, m);
  io.since(17, m.falling, false);
  if (io.version() >= 19) {  // a lent monster's think, where it hides, whether it is down
    gc::LentNumbers n = gc::lent_numbers(m.lent);
    for (float& v : n) io(v);
    m.lent = gc::lent_life(n);
    v3(io, m.lent_spot);
    io(m.lent_down);
  }
  io.since(20, m.down_step, 0);
  io.since(20, m.stagger_until, 0.0);
  io.since(21, m.match_harm, 1.0f);
  io.since(21, m.match_left, 0.0f);
  io.since(22, m.mends_left, -1);
}

template <class Io>
void missile(Io& io, Q2Missile& m) {
  io(m.live);
  io(m.kind);
  io(m.owner);
  io(m.weapon);
  v3(io, m.origin);
  v3(io, m.velocity);
  io(m.dies_at);
  io(m.damage);
  io(m.radius_damage);
  io(m.radius);
  io(m.resting);
  io(m.from);
  io(m.burst);
  io(m.reach);
  io(m.fired_z);
  io.since(12, m.effects, -1);
  io.since(12, m.frame, 0);
  io.since(12, m.think_at, 0.0);
  io.since(12, m.prey, -1);
  io.since(12, m.feed, 0);
  io.since(12, m.prey_mass, 0);
  io.since(12, m.prey_gekk, false);
  io.since(13, m.stage, 0);
  io.since(13, m.multiplier, 1);
  io.since(13, m.stage_at, 0.0);
  if (io.version() >= 13) v3(io, m.stuck);
  io.since(19, m.lent, -1);
}

template <class Io>
void drop(Io& io, Q2Drop& d) {
  io(d.live);
  io(d.item);
  io(d.count);
  io(d.owner);
  v3(io, d.origin);
  v3(io, d.velocity);
  io(d.takeable_at);
  io(d.dies_at);
  io(d.power_left);
  io(d.resting);
  io.since(4, d.shots, 0);
  io.since(10, d.bare, false);
  io.since(18, d.set_down_at, 0.0);
}

template <class Io>
void corpse(Io& io, Q2Body& b) {
  io(b.live);
  v3(io, b.origin);
  io(b.yaw);
  io(b.health);
  io(b.frame);
}

template <class Io>
void body(Io& io, SqBody& b) {
  io(b.health);
  io(b.max_health);
  grown(io, b.counts, 43);  // the base game's items before 12
  grown(io, b.ammo, 7);     // its ammo kinds (none included)
  grown(io, b.max_ammo, 7);
  io(b.armour);
  io(b.armour_count);
  io(b.blaster);
  io(b.mega_until_drain);
  io(b.selected);
  io.since(9, b.cubes, 0);
  io.since(16, b.held, -1);
}

template <class Io>
void move_state(Io& io, ge::classic::Q2State& m) {
  io(m.type);
  io(m.origin);
  io(m.velocity);
  io(m.flags);
  io(m.time);
  io(m.gravity);
  io(m.delta_angles);
}

template <class Io>
void view_state(Io& io, ge::classic::Q2ViewState& v) {
  for (float* f : {&v.bob_time, &v.bob_step, &v.kick_pitch, &v.kick_roll, &v.kick_left,
                   &v.fall_value, &v.fall_left})
    io(*f);
  io(v.blow_count);
  io(v.blow_push);
  v3(io, v.blow_way);
  v3(io, v.weapon_angles);
  v3(io, v.weapon_origin);
  io.since(11, v.last_view.x, 0.0f);
  io.since(11, v.last_view.y, 0.0f);
  io.since(11, v.last_view.z, 0.0f);
  io.since(11, v.have_last, false);
}

// SQLV: the level, without its players.
template <class Io>
void level(Io& io, Q2Server& s) {
  io(s.frame_number);
  io(s.level_time);
  io(s.host_time);
  io(s.pain_turn);
  io(s.death_turn);
  sized(io, s.entities);
  for (Q2Entity& e : s.entities) entity(io, e);
  const int64_t n = static_cast<int64_t>(s.entities.size());
  if constexpr (Io::kReading)
    for (const Q2Entity& e : s.entities)
      if (!within(io, e.owner, -1, n - 1, "an entity's owner") ||
          !within(io, e.team_master, -1, n - 1, "an entity's team") ||
          !within(io, e.aim, -1, n - 1, "a laser's aim") ||
          !within(io, e.item, -1, kSqItemCount - 1, "an entity's item") ||
          !within(io, e.needs, -1, kSqItemCount - 1, "a lock's item") ||
          !within(io, e.activator, -1, sh::kMaxClients - 1, "an entity's activator"))
        return;
  sized(io, s.monsters);
  for (Q2Monster& m : s.monsters) {
    monster(io, m);
    if constexpr (Io::kReading) {
      if (!within(io, m.entity, 0, n - 1, "a monster's entity") ||
          !within(io, m.enemy, -1 - n, sh::kMaxClients - 1, "a monster's enemy") ||
          !within(io, m.old_enemy, -1 - n, sh::kMaxClients - 1, "a monster's enemy") ||
          !within(io, m.corner, -1, n - 1, "a monster's path") ||
          !within(io, m.combat, -1, n - 1, "a monster's combat point") ||
          !within(io, m.beam, -1, n - 1, "a monster's beam") ||
          !within(io, m.job_target, -1, n - 1, "a repair bot's target") ||
          !within(io, m.hint_node, -1, n - 1, "a monster's hint node") ||
          !within(io, m.hint_goal, -1, n - 1, "a monster's hint goal"))
        return;
      lent_restored(s, m);
    }
  }
  if constexpr (Io::kReading)
    for (const Q2Monster& m : s.monsters)
      if (!within(io, m.patient, -1, int64_t(s.monsters.size()) - 1, "a medic's patient") ||
          !within(io, m.commander, -1, int64_t(s.monsters.size()) - 1, "a monster's commander") ||
          !within(io, m.boss.brood[0], -1, int64_t(s.monsters.size()) - 1, "a boss's brood") ||
          !within(io, m.boss.brood[1], -1, int64_t(s.monsters.size()) - 1, "a boss's brood"))
        return;
  for (Q2Missile& m : s.missiles) missile(io, m);
  for (Q2Drop& d : s.drops) drop(io, d);
  for (Q2Body& b : s.bodies) corpse(io, b);
  io(s.next_body);
  if (!within(io, s.next_body, 0, kQ2Bodies - 1, "the next body")) return;
  io(s.intermission_at);
  io(s.next_map);
  io(s.exit_now);
  sized(io, s.delayed);
  for (Q2Server::Delayed& d : s.delayed) {
    io(d.entity);
    io(d.at);
    io(d.activator);
    io.since(5, d.burst, false);
    if (!within(io, d.entity, 0, n - 1, "a delayed use's entity")) return;
  }
  for (int* c : {&s.secrets, &s.secrets_found, &s.goals, &s.goals_found}) io(*c);
  uint32_t portals = static_cast<uint32_t>(s.portals.size());
  io(portals);
  if (portals != s.portals.size()) {
    io.fail("the save's level has " + std::to_string(portals) + " area portals, the map " +
            std::to_string(s.portals.size()) + ": it was saved on another version of the map");
    return;
  }
  io.raw(s.portals.data(), s.portals.size());
  io(s.monsters_total);
  io(s.monsters_killed);
  io(s.sight_entity);
  io(s.sight_frame);
  io(s.sight_client);
  for (std::string& style : s.world.lightstyles) io(style);
  if (io.version() >= 7) {  // the players' trail
    for (int i = 0; i < 8; i++) {
      v3(io, s.trail_at[i]);
      io(s.trail_time[i]);
      io(s.trail_yaw[i]);
    }
    io(s.trail_head);
  }
  if (io.version() >= 15) {  // the frames into this tenth (`sv_fps` past 10)
    io(s.sub);
    io(s.tenth);
    io(s.fast_number);
  }
  if (io.version() >= 15) {  // the pieces flying and lying (gibs and debris)
    for (Q2Gib& g : s.gibs) {
      for (bool* f : {&g.live, &g.metal, &g.resting, &g.debris}) io(*f);
      io(g.model);
      io(g.skin);
      for (sh::Vec3f* v : {&g.origin, &g.velocity, &g.angles, &g.spin}) v3(io, *v);
      io(g.dies_at);
      if (!within(io, g.model, 0, int64_t(s.models.size()) - 1, "a piece's model")) return;
    }
    io(s.next_gib);
    if (!within(io, s.next_gib, 0, kQ2Gibs - 1, "the next piece")) return;
  }
  if (io.version() >= 15) {  // Ground Zero's bad areas monsters keep out of
    sized(io, s.bad_areas);
    for (Q2BadArea& a : s.bad_areas) {
      v3(io, a.lo);
      v3(io, a.hi);
      v3(io, a.at);
      io(a.until);
      io(a.plat);
      if (!within(io, a.plat, -1, n - 1, "a bad area's plat")) return;
    }
  }
}

// A client's record (rules_runner.hpp).
template <class Io>
void client(Io& io, ClientInfo& c) {
  io(c.active);
  io(c.spectator);
  io(c.bot);
  io(c.userid);
  io(c.userinfo);
  io(c.spawn_parms);
  io(c.stuff);
  io(c.drop);
  io(c.address);
  io(c.ping_ms);
  io(c.entered_at);
  io(c.blow.hit);
  io(c.blow.armor);
  io(c.blow.blood);
  v3(io, c.blow.from);
}

template <class Io>
void player(Io& io, Q2Player& p) {
  move_state(io, p.move);
  io(p.last_sequence);
  io(p.alive);
  io(p.health);
  io(p.frags);
  io(p.spawned_at);
  io(p.died_at);
  io(p.buttons);
  io(p.cmd_angles);
  io(p.changed);
  io(p.forced);
  io(p.forced_angles);
  v3(io, p.view_angles);
  body(io, p.body);
  io(p.mega);
  io(p.drained_at);
  io(p.taken);
  v3(io, p.mins);
  v3(io, p.maxs);
  io(p.view_height);
  io(p.water_level);
  io(p.water_type);
  io(p.on_ground);
  SqHand& h = p.hand;
  io(h.weapon);
  io(h.pending);
  io(h.state);
  io(h.frame);
  io(h.click_at);
  io(h.held_shots);
  io(h.fuse_at);
  io(p.stepped);
  io(p.killer);
  for (double* d : {&p.quad_until, &p.invulnerable_until, &p.breather_until, &p.suit_until}) io(*d);
  io.since(12, p.dual_fire_until, 0.0);
  io.since(13, p.double_until, 0.0);
  io.since(13, p.ir_until, 0.0);
  io.since(13, h.swing, 0);
  io(p.silencer_shots);
  io(p.power_on);
  io(p.air_until);
  io(p.drown_at);
  io(p.drown_damage);
  io(p.old_fall);
  io(p.landed);
  io(p.frame_damage);
  io(p.pain_sound_at);
  io(p.old_water_level);
  io(p.breath_second);
  io(p.gibbed);
  io(p.ground);
  io(p.windfly_at);
  io(p.noise_frame);
  v3(io, p.noise_at);
  io(p.help_seen);
  io(p.help_unread);
  io(p.screen);
  io(p.layout);
  io(p.inven_open);
  io(p.inventory);
  io(p.carried);
  io(p.has_entered);
  io(p.midair.hits);
  io(p.midair.highest);
  io(p.midair.rise_sum);
  body(io, p.carry);
  body(io, p.entered);
  gc::SqPose& q = p.pose;
  io(q.frame);
  io(q.end);
  io(q.priority);
  io(q.ducked);
  io(q.running);
  io(q.shot);
  io(q.threw);
  io(q.gesture);
  io(q.health);
  io(q.armour);
  io(q.weapon);
  io(p.picked);
  io(p.picked_at);
  io(p.hit_frame);
  io(p.hit_bits);
  view_state(io, p.view);
  v3(io, p.seen.offset);
  v3(io, p.seen.kick);
  for (float* f : {&p.seen.gun_offset.x, &p.seen.gun_offset.y, &p.seen.gun_offset.z,
                   &p.seen.gun_angles.x, &p.seen.gun_angles.y, &p.seen.gun_angles.z})
    io.since(11, *f, 0.0f);
  v3(io, p.dead_angles);
  io(p.god);
  io(p.notarget);
  io.since(14, p.disguised, false);
  io.since(14, p.violator_until, 0.0);
  io(p.noclip);
  io(p.last_weapon);
  io(p.held_weapon);
  io(p.said_at);
  io(p.said_next);
  io(p.quiet_until);
  io(p.load_asked_at);
  if (io.version() >= 15) {  // what monsters read of him, his move's time budget, his hand's throw
    io(p.time_budget_ms);
    io(p.hostile_until);
    v3(io, p.trail_last);
    io(p.impact_frame);
    v3(io, p.impact_at);
    io(h.throw_speed);
    uint64_t seen = p.taken_seen;
    io(seen);
    p.taken_seen = static_cast<size_t>(seen);
  }
}

// SQPL: every slot's client and body.
template <class Io>
void players(Io& io, Q2Server& s) {
  for (int i = 0; i < sh::kMaxClients; i++) {
    client(io, s.clients[i]);
    player(io, s.players[i]);
    if constexpr (Io::kReading)
      if (!within(io, s.players[i].ground, -1, int64_t(s.world.entities.size()) - 1,
                  "a player's ground") ||
          !within(io, s.players[i].mega, -1, int64_t(s.entities.size()) - 1, "a mega health"))
        return;
  }
}

template <class Io>
void game(Io& io, GameRecord& g) {
  io(g.map);
  io(g.autosave);
  io(g.settings);
  io(g.help[0]);
  io(g.help[1]);
  io(g.help_changed);
  io(g.spawn_name);
  io(g.cross_bits);
  io(g.kept);
  io(g.rng);
  io(g.next_userid);
  for (SlotRecord& r : g.slots) {
    io(r.active);
    io(r.spectator);
    io(r.bot);
    io(r.userid);
    io(r.userinfo);
    io(r.carried);
    body(io, r.carry);
    io(r.help_seen);
    io(r.help_unread);
  }
}

// The walks the game's calls use (q2_save_game.cpp), for the writer and the reader.
template void level(save::Writer& io, Q2Server& s);
template void level(save::Reader& io, Q2Server& s);
template void players(save::Writer& io, Q2Server& s);
template void players(save::Reader& io, Q2Server& s);
template void game(save::Writer& io, GameRecord& g);
template void game(save::Reader& io, GameRecord& g);

}  // namespace detail::q2_save

}  // namespace shooters_edge::server
