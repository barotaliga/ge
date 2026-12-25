// Quake II runner's shots (q2_fight.hpp; the rules in q2_server.hpp and q2_combat.hpp):
// bullets and pellets, the rail, missiles launched, grenades thrown, the weapon's kick and
// the fire of every weapon.
//
// ge:summary Quake II runner's shots: hitscan, pellets, railgun, launches, grenades, weapon fire
// ge:keywords q2 fight shots hitscan pellets railgun missiles grenade-throw weapon-kick aim-help
// ge:skill shooter
// ge:test tests/shooters_edge_q2_fight_test.cpp
#include "shooters_edge/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/q2/server/q2_round_host.hpp"

namespace shooters_edge::server {

using namespace detail::q2_fight;

namespace detail::q2_fight {

// One round of a weapon of ours or another game's, on this game's own terms.
void bullet(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f start, const sh::ViewAxes& ax,
            float h, float v, int damage, int kick, int weapon) {
  const LagScope lag(s, slot);
  PlayerRounds rounds(s, slot, damage, kick, weapon, gc::kQ2HitBullet);
  gc::q2_round(rounds, Barrel{origin, start, axes_of(ax)}, h, v);
}

// Quake II's weapons by the names the aim help's lists use (shot_help.hpp).
constexpr const char* kSqAimNames[kSqWeaponCount] = {
    "blaster", "sg", "ssg", "mg",   "cg",  "gl",  "rl",   "hb", "rg",       "bfg",
    "hg",      "ir", "ph",  "trap", "cf",  "etf", "prox", "pb", "dis",      "tesla",
    "axe",     "sg", "ssg", "ng",   "sng", "gl",  "rl",   "lg", "gauntlet", "mg",
    "sg",      "gl", "rl",  "lg",   "rg",  "pg",  "bfg"};

// Whether the aim help acts for `slot`'s shot of weapon `w`: granted, and the weapon allowed.
bool aim_helped_weapon(const Q2Server& s, int slot, int w) {
  return static_cast<size_t>(slot) < s.sv.clients.size() && s.sv.clients[slot].aimhelp && w >= 0 &&
         w < kSqWeaponCount && aim_help_weapon_allowed(s, kSqAimNames[w]);
}

// The bend told to the player it helped: his client turns the view onto the player in slot
// `target` (entity target + 1, as the QuakeWorld endpoint numbers players; aim_turn.hpp).
void tell_bend(Q2Server& s, int slot, int target) {
  s.sv.clients[slot].aim_helped++;
  NetEvent ev;
  ev.kind = EventKind::aim_bend;
  ev.to = 1u << slot;
  ev.ent = target + 1;
  event(s, std::move(ev));
}

sh::AimLeeway aim_leeway(const Q2Server& s) {
  return {float(s.cvars.find("sv_aimhelp_x")->number), float(s.cvars.find("sv_aimhelp_y")->number)};
}

// The aim help's lead for `slot`'s missile from `start` at `velocity` (falling by `gravity` when
// thrown): the velocity that meets the player it would just miss where he will be (his run or his
// fall foreseen), or `velocity` as it was.
sh::Vec3f led_velocity(Q2Server& s, int slot, int w, sh::Vec3f start, sh::Vec3f velocity,
                       float gravity, sh::Vec3f view_forward) {
  if (!aim_helped_weapon(s, slot, w)) return velocity;
  const float fall = float(s.cvars.find("sv_gravity")->number);
  sh::AimMover targets[sh::kMaxClients];
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (i == slot || !fightable(s, i) || fight_teammates(s, slot, i)) continue;
    const Q2Player& o = s.players[i];
    const sh::Vec3f at = unpack(o.move.origin);
    targets[n++] = sh::lead_mover(i, at + o.mins, at + o.maxs, unpack(o.move.velocity),
                                  (o.move.flags & gc::kSqOnGround) == 0, -1e30f);
  }
  sh::LeadShot shot;
  shot.origin = start;
  shot.velocity = velocity;
  shot.gravity = gravity;
  const sh::LeadBend b =
      sh::aim_lead(shot, view_forward, {targets, size_t(n)}, aim_leeway(s), fall);
  if (!b.bent) return velocity;
  if (gravity == 0 && shoot_line(s, start, b.at, 1u << slot).player != b.target) return velocity;
  tell_bend(s, slot, b.target);
  return b.velocity;
}

// The aim help (genres/shooter/aim_help.hpp) for a player granted it: his view's forward bent
// onto the nearest other living player (not a teammate) a line just misses within the server's
// leeway, when nothing stands between; `forward` as it was otherwise. Hitscan shots only.
sh::Vec3f helped_forward(Q2Server& s, int slot, int w, sh::Vec3f eye, sh::Vec3f forward) {
  if (!aim_helped_weapon(s, slot, w)) return forward;
  const sh::AimLeeway leeway = aim_leeway(s);
  sh::AimTarget targets[sh::kMaxClients];
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (i == slot || !fightable(s, i) || fight_teammates(s, slot, i)) continue;
    const Q2Player& o = s.players[i];
    const sh::Vec3f at = unpack(o.move.origin);
    targets[n++] = sh::AimTarget{i, at + o.mins, at + o.maxs};
  }
  const sh::AimBend b = sh::aim_help(eye, forward, kRange, {targets, size_t(n)}, leeway);
  if (!b.bent) return forward;
  if (shoot_line(s, eye, b.aim + b.forward * 8, 1u << slot).player != b.target) return forward;
  tell_bend(s, slot, b.target);
  return b.forward;
}

// The side of the eye player `slot` holds his gun at, by his `hand`: 1 right, -1 left, 0 centred.
float gun_side(const Q2Server& s, int slot) {
  const int hand = fight_hand(s, slot);
  return hand == 1 ? -1.0f : hand == 2 ? 0.0f : 1.0f;
}

// `aimfix` 1: a shot from `from` turned onto the point a line from the eye along `forward` meets
// within 8192 units (walls, glass, doors, players and monsters; not the shooter); `forward` as
// it was when the line meets nothing, and always with `aimfix` 0.
sh::Vec3f muzzle_aim(Q2Server& s, int slot, sh::Vec3f from, sh::Vec3f forward) {
  if (s.cvars.find("aimfix")->integer() == 0) return forward;
  const Q2Player& p = s.players[slot];
  const sh::Vec3f eye = unpack(p.move.origin) + sh::Vec3f{0, 0, p.view_height};
  const sh::Vec3f far = eye + forward * 8192.0f;
  const Line l = shoot_line(s, eye, far, 1u << (unsigned(slot) & 31u));  // a slot is 0..31
  if (l.fraction >= 1) return forward;
  sh::Vec3f to = eye + (far - eye) * l.fraction - from;
  sh::normalize(to);
  return to;
}

// The machine gun's climb for the bullet just fired, degrees up: 1.5 for each bullet before it in
// the burst, at most 13.5; none in deathmatch or with `g_machinegun_norecoil` 1.
float machinegun_climb(const Q2Server& s, int slot) {
  if (deathmatch(s) || s.cvars.find("g_machinegun_norecoil")->integer() != 0) return 0;
  const int n = std::clamp(s.players[slot].hand.held_shots - 1, 0, gc::kQ2MachineClimbMost);
  return gc::kQ2MachineClimb * static_cast<float>(n);
}

// A player's bolt, rocket or BFG ball flying from `start` along `forward` at `speed`: the first
// monster on its line may dodge it (q2-monsters-full.md § Dodging and ducking). At skill 0
// only one shot in four is offered; there are no monsters in deathmatch.
void offer_dodge(Q2Server& s, int slot, sh::Vec3f start, sh::Vec3f forward, float speed) {
  if (deathmatch(s) || s.monsters.empty()) return;
  if (!gc::q2_mind::dodge_offered(skill(s), [&s] { return ge::core::next(s.rng); })) return;
  const Line l = shoot_line(s, start, start + forward * 8192, 1u << slot);
  if (l.player >= 0 || l.mover < 0 || monster_index(s, l.mover) < 0) return;
  monster_dodge(s, l.mover, slot, sh::length(l.end - start), speed, l.end);
}

// What missile `m` is when `a`, one of ours, fired it: its speed, life, hit and blast; a
// grenade keeps the lift and the scatter the game threw it with.
void own_flight(const Q2Server& s, Q2Missile& m, const gc::OwnArm& a, const sh::ViewAxes& ax,
                int quad) {
  const bool lofted = grenade(m.kind);
  if (m.kind != SqShot::hand_grenade) {  // a throw of the hand keeps its strength and its fuse
    m.velocity =
        lofted ? m.velocity + ax.forward * (a.speed - gc::kQ2GrenadeSpeed) : ax.forward * a.speed;
    m.dies_at = s.level_time + static_cast<double>(a.life_s);
  }
  m.radius_damage = static_cast<int>(a.splash) * quad;
  m.damage = lofted ? m.radius_damage : static_cast<int>(a.damage) * quad;
  m.radius = a.splash > 0 ? a.splash + 40 : 0;
  if (s.worn_ours && m.kind == SqShot::bolt) m.effects = kSqOwnPlasmaEffects;
}

// A missile from `start` along the axes; the hand grenade's `speed` and `fuse` are its throw's.
// The phalanx's `splash` is its ball's own (the first ball's ×4 under the quad, the second's not).
// `lent`: a lent weapon's throw, which says all of its flight and its blast.
void launch(Q2Server& s, int slot, SqShot kind, sh::Vec3f origin, sh::Vec3f start,
            const sh::ViewAxes& ax, int damage, int quad, int weapon, float speed, double fuse,
            int splash, const gc::LentThrow<sh::Vec3f>* lent) {
  const Line reach = shoot_line(s, origin, start, 1u << slot);
  Q2Missile* m = new_missile(s);
  if (m == nullptr) return;
  *m = Q2Missile{};
  m->live = true;
  m->kind = kind;
  m->owner = slot;
  m->weapon = weapon;
  m->origin = start;
  m->damage = damage;
  m->fired_z = origin.z;
  switch (kind) {
    case SqShot::bolt: {  // a hyperblaster's glows on its 7th and 10th frames, else plain
      m->velocity = ax.forward * gc::kQ2BoltSpeed;
      m->dies_at = s.level_time + gc::kQ2BoltLife;
      const int f = s.players[slot].hand.frame;
      if (weapon == int(SqWeapon::hyperblaster)) m->effects = f == 6 || f == 9 ? 64 : 0;
      break;
    }
    case SqShot::grenade:
    case SqShot::hand_grenade: {
      RoundWorld draws{s};
      m->velocity = gc::q2_grenade_throw(draws, axes_of(ax), speed);
      m->dies_at = s.level_time + fuse;
      m->radius_damage = damage;
      m->radius = kind == SqShot::grenade  // the quad does not widen it
                      ? gc::kQ2GrenadeRadius
                      : gc::kQ2HandGrenadeRadius;
      break;
    }
    case SqShot::rocket:
      m->velocity = ax.forward * gc::kQ2RocketSpeed;
      m->dies_at = s.level_time + 8000.0 / double(gc::kQ2RocketSpeed);
      m->damage = damage + ge::core::int_in(s.rng, 0, gc::kQ2RocketExtra) * quad;
      m->radius_damage = gc::kQ2RocketSplash * quad;
      m->radius = gc::kQ2RocketRadius;
      break;
    case SqShot::ripper:  // bounces off every wall until its life ends
      m->velocity = ax.forward * 500;
      m->dies_at = s.level_time + 3;
      break;
    case SqShot::plasma:
      m->velocity = ax.forward * 725;
      m->dies_at = s.level_time + 8000.0 / 725.0;
      m->radius_damage = splash;
      m->radius = 120;
      break;
    case SqShot::trap:
      reckoning_trap_launch(s, *m, ax.forward, ax.right, ax.up, speed);
      break;
    default:  // the BFG's ball
      m->velocity = ax.forward * gc::kQ2BfgSpeed;
      m->dies_at = s.level_time + 20;
      m->radius_damage = gc::kQ2BfgSplash * quad;
      m->radius = gc::kQ2BfgRadius;
      break;
  }
  if (const gc::OwnArm* a = s.worn_ours ? sq_own_arm(weapon) : nullptr)
    own_flight(s, *m, *a, ax, quad);
  if (lent != nullptr) {  // the quad does not widen it
    m->velocity = lent->velocity;
    m->dies_at = s.level_time + static_cast<double>(lent->life_s);
    m->radius_damage = static_cast<int>(lent->blast) * quad;
    // What strikes a body is the grenade's own blast.
    m->damage = lent->falls ? m->radius_damage : static_cast<int>(lent->hit) * quad;
    m->radius = lent->reach;
  }
  // The aim help's lead (a thrown grenade falls; the rest fly straight).
  const float fall = grenade(kind) ? float(s.cvars.find("sv_gravity")->number) : 0.0f;
  m->velocity = led_velocity(s, slot, weapon, start, m->velocity, fall, ax.forward);
  if (reach.fraction < 1) {  // the start is behind a wall: it meets it at once
    m->origin = reach.end - ax.forward * 10;
    if (reach.player >= 0) {
      const RocketBlow blow(s, *m);
      hurt(s, reach.player, slot, ax.forward, m->damage, 1, false, weapon);
    }
    // A monster closer than the muzzle (pressed against the player) takes the blow as one a
    // flying shot meets: a blaster fired into a soldier at arm's length hurt it not at all; a
    // pane or a button the bolt meets there takes its blow too (base2's pane under water, shot
    // from against it for a minute).
    const bool monster = reach.player < 0 && reach.mover >= 0 && monster_index(s, reach.mover) >= 0;
    if (monster && !grenade(kind)) {
      monster_damage(s, reach.mover, monster_hurt_by(slot, m->from), m->damage, m->velocity, false,
                     &reach.end);
      monster_noise(s, slot, reach.end, true);
    } else if (kind == SqShot::bolt && reach.player < 0 && reach.mover >= 0) {
      map_damage(s, reach.mover, slot, m->damage);  // a pane or a button he stands against
    }
    if (bolt_like(kind))
      m->live = false;
    else if (!grenade(kind) && kind != SqShot::trap)
      explode(s, *m, m->origin, reach.player, monster ? reach.mover : -1);
    return;
  }
  if (!grenade(kind) && kind != SqShot::trap)
    offer_dodge(s, slot, start, ax.forward, sh::length(m->velocity));
}

// The hand grenade (or The Reckoning's trap) let go at `speed` with `fuse` left, or (no speed)
// held to the end of its fuse: it explodes in the hand, a grenade's blast either way.
void throw_grenade(Q2Server& s, int slot, float speed, double fuse) {
  Q2Player& p = s.players[slot];
  const int w = p.hand.weapon;
  const bool trap = w == int(SqWeapon::trap);
  const SqWeaponRow& r = kSqWeapons[w];
  p.pose.threw = true;
  const sh::Vec3f origin = unpack(p.move.origin);
  const sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
  const sh::Vec3f eye = origin + sh::Vec3f{0, 0, p.view_height - 8};
  const int quad = fight_multiplier(s, p);
  const gc::OwnArm* ours = s.worn_ours ? sq_own_arm(w) : nullptr;
  const int damage = (ours != nullptr ? static_cast<int>(ours->splash) : r.damage_dm) * quad;
  if (speed <= 0) {
    Q2Missile* m = new_missile(s);
    if (m == nullptr) return;
    *m = Q2Missile{};
    m->live = true;
    m->kind = SqShot::hand_grenade;
    m->owner = slot;
    m->weapon = kSqByHeldGrenade;
    m->origin = origin;
    m->radius_damage = damage;
    m->radius = ours != nullptr ? sq_own_blast_reach(*ours) : 165;
    explode(s, *m, origin, -1);
    return;
  }
  if (!trap) {  // a trap leaves quietly, and the quad has no word for it
    sound(s, slot + 1, origin, r.sound, p.silencer_shots > 0 ? 0.2f : 1.0f);  // silenced: quieter
    if (p.silencer_shots > 0) p.silencer_shots--;
    if (quad > 1) body_sound(s, slot, kItemChannel, fight_multiplier_sound(quad));
  }
  const sh::Vec3f start = eye + ax.forward * r.forward + ax.right * (r.right * gun_side(s, slot));
  sh::ViewAxes aimed = ax;
  aimed.forward = muzzle_aim(s, slot, start, ax.forward);
  launch(s, slot, r.shot, origin, start, aimed, trap ? 0 : damage, quad, w, speed, fuse);
}

// The view's kick a shot gives (games/shooters_edge/q2/defs/q2_view.hpp), for one rules frame: up
// and back along the aim by the weapon; the machinegun's and chaingun's a shake (dealt off the
// frame and the slot, never the rules' own stream, so the shots fall where they did); the BFG's a
// long heave up.
void weapon_kick(Q2Server& s, int slot, int w, sh::Vec3f forward) {
  gc::Q2ViewState& v = s.players[slot].view;
  ge::core::Rng shake =
      ge::core::make_rng(static_cast<uint32_t>(s.frame_number) * 64u + uint32_t(slot) + 0x5eedu);
  const auto jitter = [&shake](float most) {
    return static_cast<float>(ge::core::range(shake, -most, most));
  };
  float up = 0, back = 0;
  // The base game's straight kicks are the weapons' own (games/shooters_edge/q2/defs/q2_arms.hpp,
  // which a window drawing Quake II's weapons on other rules reads too).
  if (w < gc::kQ2ArmCount && gc::kQ2Kicks[w].kind == gc::Q2KickKind::straight) {
    v.weapon_angles = {gc::kQ2Kicks[w].pitch, 0, 0};
    v.weapon_origin = forward * -gc::kQ2Kicks[w].back;
    return;
  }
  switch (static_cast<SqWeapon>(w)) {
    case SqWeapon::ion_ripper:
      up = 3, back = 3;
      break;
    case SqWeapon::phalanx:
      up = 2, back = 2;
      break;
    case SqWeapon::machinegun:
    case SqWeapon::chaingun:
      v.weapon_angles = {static_cast<SqWeapon>(w) == SqWeapon::chaingun
                             ? jitter(gc::kQ2KickShake)
                             : -machinegun_climb(s, slot),
                         jitter(gc::kQ2KickShake), jitter(gc::kQ2KickShake)};
      v.weapon_origin = {jitter(gc::kQ2KickShakeMove), jitter(gc::kQ2KickShakeMove),
                         jitter(gc::kQ2KickShakeMove)};
      return;
    case SqWeapon::bfg:
      v.weapon_origin = forward * -gc::kQ2Kicks[w].back;
      gc::q2_view_hard_kick(v, gc::kQ2HeavePitch, jitter(gc::kQ2HeaveRoll));
      return;
    default:
      return;
  }
  v.weapon_angles = {-up, 0, 0};
  v.weapon_origin = forward * -back;
}

// The gun as `fire` has aimed it: the muzzle `start` and its axes `ax` (the aim help's bend and
// `aimfix` in them), the aim `along` before `aimfix`, the view's own forward.
struct Muzzle {
  Q2Server& s;
  int slot;
  const SqWeaponRow& row;
  sh::Vec3f origin, eye, start;
  sh::ViewAxes ax;
  sh::Vec3f along, view_forward;
};

// A player's rounds out of that muzzle.
struct GunRounds : PlayerRounds {
  const Muzzle& m;
  GunRounds(const PlayerRounds& rounds, const Muzzle& muzzle) : PlayerRounds(rounds), m(muzzle) {}

  Barrel barrel(float turn) {
    if (turn == 0) return {m.origin, m.start, axes_of(m.ax)};
    sh::ViewAxes half = sh::angle_vectors(s.players[slot].view_angles + sh::Vec3f{0, turn, 0});
    half.forward = sh::aim_bend_dir(half.forward, m.view_forward, m.along);
    // aimfix: each half from the gun on its own turned axes, onto its own point.
    const bool fix = s.cvars.find("aimfix")->integer() != 0;
    const sh::Vec3f from =
        fix ? m.eye + half.forward * m.row.forward + half.right * (m.row.right * gun_side(s, slot))
            : m.start;
    half.forward = muzzle_aim(s, slot, from, half.forward);
    return {m.origin, from, axes_of(half)};
  }
  Barrel barrel_at(float across, float up) {
    const sh::Vec3f from = m.eye + m.along * m.row.forward + m.ax.right * across + m.ax.up * up;
    sh::ViewAxes own = m.ax;  // aimfix: each round from its own start onto the eye's point
    own.forward = muzzle_aim(s, slot, from, m.along);
    return {m.origin, from, axes_of(own)};
  }
};

void fire(Q2Server& s, int slot, int shots) {
  Q2Player& p = s.players[slot];
  const int w = p.hand.weapon;
  const gc::Q2Pack pack = kSqWeapons[w].pack;
  if (sq_lent_arm(s.lent, w) != nullptr) return lent_fire(s, slot, shots);
  if (pack == gc::Q2Pack::ground_zero) return gz_fire(s, slot, shots);
  if (sq_quake_weapon(w)) return quake_fire(s, slot, shots);
  if (sq_arena_weapon(w)) return arena_fire(s, slot, shots);
  // The phalanx's second ball (its frame then 9) makes no flash and no noise of its own.
  const bool second = w == int(SqWeapon::phalanx) && p.hand.frame == 9;
  // A shot is a noise, but for a silenced one and a thrown grenade (heard when it bursts).
  if (p.silencer_shots <= 0 && w != int(SqWeapon::hand_grenade) && !second) monster_noise(s, slot);
  p.hostile_until = s.level_time + 1;
  p.pose.shot = true;
  const SqWeaponRow& r = kSqWeapons[w];
  const gc::OwnArm* ours = s.worn_ours ? sq_own_arm(w) : nullptr;
  const bool sprays = ours != nullptr && ours->shot == gc::OwnShot::pellets;
  const sh::Vec3f origin = unpack(p.move.origin);
  // The machine gun's bullets go where its kick tips the view: its climb and its shake. Ours go
  // where our row spreads them.
  const bool machinegun = w == int(SqWeapon::machinegun) && ours == nullptr;
  if (machinegun) weapon_kick(s, slot, w, {});
  sh::ViewAxes ax =
      sh::angle_vectors(p.view_angles + (machinegun ? p.view.weapon_angles : sh::Vec3f{}));
  const sh::Vec3f eye = origin + sh::Vec3f{0, 0, p.view_height - 8};
  const sh::Vec3f view_forward = ax.forward;
  if (sprays || r.shot == SqShot::pellets || r.shot == SqShot::bullet || r.shot == SqShot::rail)
    ax.forward = helped_forward(s, slot, w, eye, ax.forward);
  sh::Vec3f start = eye + ax.forward * r.forward + ax.right * (r.right * gun_side(s, slot));
  if (w == int(SqWeapon::hyperblaster)) {  // the frame that fired is the one before the hand's
    const gc::Q2Ring ring = gc::q2_hyper_ring(p.hand.frame - 1);
    start = start + ax.forward * ring.forward + sh::Vec3f{0, 0, ring.up};
  }
  const sh::Vec3f along = ax.forward;  // the aim before `aimfix` turns it onto the eye's point
  if (sprays || (w != int(SqWeapon::super_shotgun) && w != int(SqWeapon::chaingun)))
    ax.forward = muzzle_aim(s, slot, start, ax.forward);
  const bool dm = deathmatch(s);
  const int quad = fight_multiplier(s, p);  // ×4 damage and kick (a pack's double damage ×2)
  const int damage = (ours != nullptr ? static_cast<int>(ours->damage)
                      : dm            ? r.damage_dm
                                      : r.damage_sp) *
                     quad;
  const int kick = r.kick * quad;
  // The shot's sound: in its muzzle flash (the light and the tails a client plays by the value),
  // or as a sound alone for a gun with none (a remix's own sound, the hand grenade's).
  const auto [flash, sample] = sq_shot_report(w, shots, s.worn_ours);
  if (flash >= 0 && sq_flash_plays(flash, sample))
    muzzle_flash(s, slot, origin, flash | (p.silencer_shots > 0 ? kQ2FlashSilenced : 0));
  else if (!second)
    sound(s, slot + 1, origin, sample, p.silencer_shots > 0 ? 0.2f : 1.0f);  // silenced: quieter
  if (p.silencer_shots > 0) p.silencer_shots--;
  if (quad > 1) body_sound(s, slot, kItemChannel, fight_multiplier_sound(quad));
  if (!machinegun) weapon_kick(s, slot, w, view_forward);
  stats_shot(s, slot, w, r.shot == SqShot::bullet ? shots : 1);
  if (sprays) {  // one cone, its width a share of the way flown
    const float wide = ours->spread * kRange;
    for (int i = 0; i < ours->count; i++)
      bullet(s, slot, origin, start, ax, wide, wide, damage, kick, w);
    return;
  }
  switch (r.shot) {
    case SqShot::pellets:
    case SqShot::bullet:
    case SqShot::rail: {
      const auto id = static_cast<gc::Q2ArmId>(w);
      const LagScope lag(s, slot);
      const int push =
          r.shot == SqShot::rail ? (dm ? gc::kQ2RailKickDm : gc::kQ2RailKickSp) * quad : kick;
      const Muzzle muzzle{s, slot, r, origin, eye, start, ax, along, view_forward};
      GunRounds gun(PlayerRounds(s, slot, damage, push, w, gc::q2_wall_effect(id)), muzzle);
      if (r.shot == SqShot::rail)
        gc::q2_rail(gun, gun.barrel(0));
      else
        gc::q2_fire_rounds(gun, id, shots);
      return;
    }
    case SqShot::ripper: {  // the yaw turned by up to a degree either way
      sh::ViewAxes turned = sh::angle_vectors(
          p.view_angles + sh::Vec3f{0, static_cast<float>(ge::core::range(s.rng, -1.0, 1.0)), 0});
      turned.forward = muzzle_aim(s, slot, start, turned.forward);
      launch(s, slot, r.shot, origin, start, turned, damage, quad, w);
      return;
    }
    case SqShot::plasma: {  // ball one 1.5° left, ball two 1.5° right, each 70 + 0..9
      const sh::ViewAxes turned =
          sh::angle_vectors(p.view_angles + sh::Vec3f{0, second ? -1.5f : 1.5f, 0});
      const int own = damage + ge::core::int_in(s.rng, 0, 9) * quad;
      launch(s, slot, r.shot, origin, start, turned, own, quad, w, 600, 2.5,
             second ? 30 : 120 * quad);
      return;
    }
    default:
      for (int i = 0; i < shots; i++) launch(s, slot, r.shot, origin, start, ax, damage, quad, w);
      return;
  }
}

}  // namespace detail::q2_fight

}  // namespace shooters_edge::server
