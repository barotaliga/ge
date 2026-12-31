// Quake II runner's missiles in flight and the fight's rows (q2_fight.hpp): each missile
// moved, bounced, touched and exploded a frame, and the rows the world sends for missiles and
// their loop sounds.
//
// ge:summary Quake II runner's missiles in flight and the fight's world rows and loop sounds
// ge:keywords q2 fight missiles grenade-bounce missile-touch world-rows loop-sounds
// ge:skill shooter
// ge:test tests/shooters_edge_q2_fight_test.cpp
#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"

namespace shooters_edge::server {

using namespace detail::q2_fight;

void fight_missiles(Q2Server& s) {
  list_blockers(s);
  const float gravity = static_cast<float>(s.cvars.find("sv_gravity")->number);
  for (Q2Missile& m : s.missiles) {
    if (!m.live || gz_missile(s, m) || grapple_missile(s, m) || quake_missile(s, m) ||
        arena_missile(s, m) || lent_missile(s, m))
      continue;  // theirs, by their rules
    if (s.level_time + 0.001 >= m.dies_at) {
      if (grenade(m.kind))
        explode(s, m, m.origin, -1);
      else
        reckoning_missile_end(s, m);  // The Reckoning's leave a mark; every other kind goes
      m.live = false;
      continue;
    }
    if (reckoning_missile_think(s, m) || m.resting) continue;
    q2_hold_speed(s, m.velocity);
    if (grenade(m.kind) || m.kind == SqShot::trap) m.velocity.z -= gravity * s.step;
    const sh::Vec3f to = m.origin + m.velocity * s.step;
    const uint32_t owner = m.owner >= 0 ? 1u << m.owner : 0u;
    // sv_antilag 2 with sv_antilag_projectiles: it meets the players where its owner saw them.
    Line l;
    {
      const LagScope lag(s, s.lag_missiles ? m.owner : -1);
      l = shoot_line(s, m.origin, to, owner, m.from);
    }
    // A direct hit on a monster: its blow (a grenade's less half its distance from the burst),
    // then the burst leaves it out; a bolt goes on as against a wall.
    if (l.player < 0 && l.fraction < 1 && l.mover >= 0 && monster_index(s, l.mover) >= 0 &&
        m.kind != SqShot::trap) {
      const Q2Entity& t = s.entities[size_t(l.mover)];
      const float d = sh::length(l.end - (t.origin + (t.mins + t.maxs) * 0.5f));
      const int direct = grenade(m.kind) ? static_cast<int>(float(m.damage) - 0.5f * d) : m.damage;
      monster_damage(s, l.mover, monster_hurt_by(m.owner, m.from), direct, m.velocity, false,
                     &l.end);
      if (bolt_like(m.kind) && m.owner >= 0) monster_noise(s, m.owner, l.end, true);
      if (m.kind == SqShot::ripper) m.live = false;  // gone into what it struck
      if (!bolt_like(m.kind)) {
        explode(s, m, l.end, -1, l.mover);
        continue;
      }
    }
    if (!m.live) continue;
    if (l.player >= 0) {
      const int hit = l.player;
      const FightBlowFrom from(s, m.from);
      switch (m.kind) {
        case SqShot::bolt:
        case SqShot::blue_bolt:
        case SqShot::green_bolt:
        case SqShot::spit:
        case SqShot::ripper:
          hurt(s, hit, m.owner, m.velocity, m.damage, 1, true, m.weapon);
          if (m.owner >= 0) monster_noise(s, m.owner, l.end, true);
          m.live = false;
          break;
        case SqShot::trap:  // it stops against him and falls
          m.velocity = {};
          break;
        case SqShot::grenade:
        case SqShot::hand_grenade: {
          const float d = sh::length(l.end - centre_of(s.players[hit]));
          hurt(s, hit, m.owner, m.velocity, static_cast<int>(float(m.damage) - 0.5f * d),
               static_cast<int>(float(m.damage) - 0.5f * d), false, m.weapon);
          explode(s, m, l.end, hit);
          break;
        }
        default: {
          const RocketBlow blow(s, m);
          hurt(s, hit, m.owner, m.velocity, m.damage, 0, m.kind == SqShot::bfg, m.weapon);
          explode(s, m, l.end, hit);
          break;
        }
      }
      continue;
    }
    if (l.fraction < 1) {
      if (l.sky) {
        m.live = false;
        continue;
      }
      switch (m.kind) {
        case SqShot::bolt:  // a mover or a pane that takes blows takes the bolt's
        case SqShot::blue_bolt:
        case SqShot::green_bolt:  // its own green mark
        case SqShot::spit:        // the spit leaves no mark
          if (l.mover >= 0 && monster_index(s, l.mover) < 0)
            map_damage(s, l.mover, m.owner, m.damage);
          if (m.kind != SqShot::spit)
            effect(s, m.kind == SqShot::green_bolt ? "te_blaster2" : "te_blaster", l.end, l.normal);
          if (m.owner >= 0) monster_noise(s, m.owner, l.end, true);
          m.live = false;
          break;
        case SqShot::ripper:  // a blow on what takes one, else a bounce that loses nothing
          if (l.mover >= 0 && map_damage(s, l.mover, m.owner, m.damage)) {
            m.live = false;
            break;
          }
          m.origin = l.end + l.normal * 0.1f;
          m.velocity = m.velocity - l.normal * (2.0f * sh::dot(m.velocity, l.normal));
          break;
        case SqShot::grenade:
        case SqShot::trap:
        case SqShot::hand_grenade: {  // a bounce off the wall
          m.origin = l.end + l.normal * 0.1f;
          m.velocity = m.velocity - l.normal * (1.5f * sh::dot(m.velocity, l.normal));
          if (l.normal.z > 0.7f && sh::length(m.velocity) < 60) {
            m.velocity = {};
            m.resting = true;
          }
          sound(s, int(missile_row(s, m)), m.origin,
                m.kind == SqShot::hand_grenade ? kHandBounce : kBounce);
          break;
        }
        default:
          explode(s, m, l.end - m.velocity * (0.001f), -1);
          break;
      }
      continue;
    }
    m.origin = to;
    if (m.kind != SqShot::bfg || s.worn_ours) continue;  // our ball only bursts
    // The ball's lasers: every player within 256 it can see takes a light blow.
    for (int i = 0; i < sh::kMaxClients; i++) {
      if (i == m.owner || !fightable(s, i)) continue;
      const sh::Vec3f c = centre_of(s.players[i]);
      if (sh::length(c - m.origin) > gc::kQ2BfgLaserReach) continue;
      if (shoot_line(s, m.origin, c, owner).player != i) continue;
      const BlowHow how(s, kSqHowLaser);
      hurt(s, i, m.owner, c - m.origin, deathmatch(s) ? gc::kQ2BfgLaserDm : gc::kQ2BfgLaserSp, 0,
           true, m.weapon);
    }
    for (size_t e = 0; e < s.entities.size(); e++) {  // and every monster but the hornet
      const Q2Entity& t = s.entities[e];
      if (t.gone || t.health <= 0 || monster_index(s, static_cast<int>(e)) < 0 ||
          t.classname == "monster_boss2")
        continue;
      const sh::Vec3f c = t.origin + (t.mins + t.maxs) * 0.5f;
      if (sh::length(c - m.origin) > 256 || !reaches(s, m.origin, c)) continue;
      map_damage(s, static_cast<int>(e), m.owner, deathmatch(s) ? 5 : 10, c - m.origin, true);
    }
  }
}

namespace detail::q2_fight {

// A shot in flight as the world names it: what explodes, what bounces first, what glows; the
// hitscan kinds never fly.
WorldShot shot_kind(SqShot k) {
  static constexpr std::pair<SqShot, WorldShot> kFlights[] = {
      {SqShot::rocket, WorldShot::rocket},
      {SqShot::heat_rocket, WorldShot::rocket},
      {SqShot::plasma, WorldShot::rocket},
      {SqShot::grenade, WorldShot::grenade},
      {SqShot::hand_grenade, WorldShot::grenade},
      {SqShot::bolt, WorldShot::bolt},
      {SqShot::blue_bolt, WorldShot::bolt},
      {SqShot::green_bolt, WorldShot::bolt},
      {SqShot::ripper, WorldShot::bolt},
      {SqShot::spit, WorldShot::bolt},
      {SqShot::bfg, WorldShot::ball},
  };
  for (const auto& [shot, as] : kFlights)
    if (shot == k) return as;
  return WorldShot::none;
}

}  // namespace detail::q2_fight

namespace detail::q2_fight {

int loop_of(const Q2Server& s, SqLoop k) { return s.loop_sounds[static_cast<int>(k)]; }

// The loop a player carries, the first that holds: frying in lava or slime, the railgun's or the
// BFG's hum while held, the hyperblaster's or the chaingun's spin while firing, a hand grenade's
// fuse in the hand; none dead or at the intermission.
int player_loop(const Q2Server& s, const Q2Player& p) {
  if (!p.alive || s.intermission_at > 0) return 0;
  if (p.water_level > 0 && (p.water_type & (sh::kSqLava | sh::kSqSlime)) != 0)
    return loop_of(s, SqLoop::fry);
  if (sq_lent_arm(s.lent, p.hand.weapon) != nullptr) return 0;  // none of the place's own
  const char* hand = sq_hand_loop(p.hand);  // the rules' (q2_combat.hpp), the prediction's too
  if (hand == nullptr) return 0;
  for (int k = 0; k < kSqLoops; k++)
    if (std::strcmp(kLoops[k], hand) == 0) return s.loop_sounds[k];
  return 0;
}

// The loop a shot carries in flight: a bolt's, a rocket's, a thrown hand grenade's fuse, the BFG's
// ball; a launcher's grenade and the rest fly quiet.
int shot_loop(const Q2Server& s, const Q2Missile& m) {
  switch (m.kind) {
    case SqShot::bolt:
    case SqShot::blue_bolt:
    case SqShot::green_bolt:
    case SqShot::ripper:
      return loop_of(s, SqLoop::bolt);
    case SqShot::rocket:
    case SqShot::heat_rocket:
    case SqShot::plasma:
      return loop_of(s, SqLoop::rocket);
    case SqShot::trap:
      return loop_of(s, SqLoop::trap);
    case SqShot::hand_grenade:
      return loop_of(s, SqLoop::fuse);
    case SqShot::bfg:
      return loop_of(s, SqLoop::bfg_ball);
    case SqShot::defender_sphere:
      return loop_of(s, SqLoop::defender);
    case SqShot::hunter_sphere:  // idle, hunting in sight, lurking where it lost its prey
      return loop_of(s, m.stage == 0   ? SqLoop::hunter_idle
                        : m.stage == 1 ? SqLoop::hunter_active
                                       : SqLoop::hunter_lurk);
    case SqShot::vengeance_sphere:
      return loop_of(s, SqLoop::vengeance);
    default:
      return 0;
  }
}

}  // namespace detail::q2_fight

void fight_rows(Q2Server& s) {
  RulesWorld& w = s.world;
  w.weapon_frames = true;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!s.clients[i].active) continue;
    const Q2Player& p = s.players[i];
    PlayerNumbers& n = w.clients[i].numbers;
    const SqWeaponRow& r = kSqWeapons[p.hand.weapon];
    n.weapon = float(p.hand.weapon + 1);
    const bool lit =
        p.hand.weapon == int(SqWeapon::plasma_beam) && p.hand.state == SqHandState::firing;
    const int gun = lit ? s.beam_lit_model : s.weapon_models[p.hand.weapon];
    n.weapon_model = p.alive && s.intermission_at <= 0 ? gun : 0;
    // The hand's own but for another game's weapons: Quake's by its runs, Quake III Arena's
    // models a single frame.
    n.weapon_frame = sq_arena_weapon(p.hand.weapon) ? 0 : float(quake_view_frame(s, p));
    n.current_ammo = r.ammo == SqAmmo::none ? 0 : float(p.body.ammo[static_cast<int>(r.ammo)]);
    w.entities[size_t(i) + 1].loop = player_loop(s, p);
  }
  const size_t first = fight_first_row(s);
  if (w.entities.size() < first + kQ2Missiles + kQ2Drops + kQ2Bodies + kQ2Gibs) return;
  gibs_rows(s, first + kQ2Missiles + kQ2Drops + kQ2Bodies);
  for (int k = 0; k < kQ2Bodies; k++) {
    const Q2Body& b = s.bodies[k];
    WorldEntity& e = w.entities[first + kQ2Missiles + kQ2Drops + size_t(k)];
    e = WorldEntity{};
    if (!b.live) continue;
    e.free = false;
    e.origin = b.origin;
    e.angles = {0, b.yaw, 0};
    e.mins = {-16, -16, -24};
    e.maxs = {16, 16, -8};
    e.absmin = e.origin + e.mins;
    e.absmax = e.origin + e.maxs;
    e.health = b.health;
    e.frame = b.frame;
    e.modelindex = s.player_model;  // a body lying there: the player's model
  }
  for (int k = 0; k < kQ2Drops; k++) {
    const Q2Drop& d = s.drops[k];
    WorldEntity& e = w.entities[first + kQ2Missiles + size_t(k)];
    e = WorldEntity{};
    if (!d.live) continue;
    e.free = false;
    e.origin = d.origin;
    e.velocity = d.velocity;
    e.modelindex = s.item_models[size_t(d.item)];
    e.turns = sq_turns(d.item);
    e.effects = e.turns ? kSqTurnEffect : 0;
    if (gz_tag_token(d.item)) e.effects |= kGzTagTrailEffect;
    e.render_fx = kSqGlowRender;  // a dropped item's light pulses too
    sq_dress(s, e);
  }
  for (int k = 0; k < kQ2Missiles; k++) {
    const Q2Missile& m = s.missiles[k];
    WorldEntity& e = w.entities[first + size_t(k)];
    e = WorldEntity{};
    if (!m.live || !gz_drawn(m)) continue;
    e.free = false;
    e.origin = m.origin;
    e.velocity = m.velocity;
    const double flat =
        double(sh::root_of(m.velocity.x * m.velocity.x + m.velocity.y * m.velocity.y));
    constexpr double kDegrees = 180.0 / 3.14159265358979323846;
    e.angles = {static_cast<float>(-ge::core::libm::atan2(m.velocity.z, flat) * kDegrees),
                static_cast<float>(ge::core::libm::atan2(m.velocity.y, m.velocity.x) * kDegrees),
                0};
    if (gz_sphere_kind(m.kind)) e.angles = m.facing;  // a sphere turns by its own rules
    e.modelindex = s.missile_models[static_cast<int>(m.kind)];
    e.shot = shot_kind(m.kind);
    e.effects = m.effects >= 0 ? m.effects : kSqShotEffects[static_cast<int>(m.kind)];
    e.render_fx = kSqShotRender[static_cast<int>(m.kind)];
    e.frame = m.frame;
    e.loop = shot_loop(s, m);
    lent_missile_row(s, m, e);
  }
}

}  // namespace shooters_edge::server
