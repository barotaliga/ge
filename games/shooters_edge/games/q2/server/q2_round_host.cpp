// Quake II's own world as a host of its shots (q2_round_host.hpp).
//
// ge:summary Quake II's rounds against its world: water, blood, sparks and marks, the rail's bodies
// ge:keywords q2-round-host strike through rail_end splash bubbles te_bullet_sparks te_sparks
// ge:skill shooter
// ge:test tests/shooters_edge_q2_shots_test.cpp
#include "shooters_edge/games/q2/server/q2_round_host.hpp"

#include <string>

#include "shooters_edge/games/q2/defs/q2_whole_aim.hpp"
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"

namespace shooters_edge::server::detail::q2_fight {

namespace {

constexpr int32_t kLava = 8, kSlime = 16, kWater = 32;  // what a point holds (map_contents)
constexpr int32_t kLiquids = kWater | kSlime | kLava;

}  // namespace

bool aims_true(const Q2Server& s) { return s.cvars.find("aimfix")->integer() != 0; }

bool breaks(const Q2Server& s, int e) {
  return e >= 0 && monster_index(s, e) < 0 && s.entities[static_cast<size_t>(e)].health > 0;
}

const char* blood_of(const Q2Server& s, int monster) {
  return monster_green(s, monster) ? "te_greenblood" : gc::kQ2HitBlood;  // the gekk's is green
}

// What a round of `slot`'s weapon leaves: a lent one's hit by its own name, else `own`.
void PlayerRounds::leave(gc::ShotEnd end, const char* own, const Line& l) {
  const std::string told = sq_lent_told(s.lent, weapon, end);
  effect(s, told.empty() ? own : told.c_str(), l.end, l.normal);
}

bool RoundWorld::liquid(sh::Vec3f at) const { return (map_contents(s, at) & kLiquids) != 0; }

gc::Q2Surface<sh::Vec3f> RoundWorld::surface(sh::Vec3f from, sh::Vec3f to) const {
  const gc::Q2Trace in = map_trace(s, from, {}, {}, to, kLiquids);
  if (in.fraction >= 1) return {};
  const gc::Q2Liquid kind = (in.contents & kWater) != 0   ? gc::Q2Liquid::water
                            : (in.contents & kSlime) != 0 ? gc::Q2Liquid::slime
                                                          : gc::Q2Liquid::lava;
  return {kind, in.end, in.normal};
}

Axes RoundWorld::turned(sh::Vec3f from, sh::Vec3f to) const {
  if (whole) return gc::q2_whole_axes(from, to);
  float yaw = 0, pitch = 0;
  sh::aim_angles(from, to, yaw, pitch);
  return axes_of(sh::angle_vectors({pitch, yaw, 0}));
}

void RoundWorld::splash(const gc::Q2Surface<sh::Vec3f>& in) {
  effect(s, gc::q2_splash_effect(in.liquid), in.at, in.normal);
}

void RoundWorld::bubbles(sh::Vec3f from, sh::Vec3f to) {
  // The trail stops where the line came out of the liquid, if it did before it hit.
  sh::Vec3f way = to - from;
  sh::normalize(way);
  sh::Vec3f last = to - way * 2;
  if (!liquid(last)) last = map_trace(s, last, {}, {}, from, kLiquids).end;
  line_effect(s, gc::kQ2Bubbles, from, last, 0);
}

void PlayerRounds::strike(const Line& l, sh::Vec3f dir) {
  if (l.player >= 0) {
    hurt(s, l.player, slot, dir, damage, kick, false, weapon);
    leave(gc::ShotEnd::flesh, gc::kQ2HitBlood, l);
    return;
  }
  if (l.fraction >= 1 || l.sky) return;
  const bool body = monster_index(s, l.mover) >= 0;
  const bool harmed = breaks(s, l.mover);
  // A wall that takes no blow rings out: a noise a monster with no enemy may hear.
  if (!body && !harmed) monster_noise(s, slot, l.end, true);
  const char* told = body ? blood_of(s, l.mover) : harmed ? sparks : mark;
  map_damage(s, l.mover, slot, damage, dir, false, &l.end);
  leave(body ? gc::ShotEnd::flesh : gc::ShotEnd::wall, told, l);
}

bool PlayerRounds::through(const Line& l, sh::Vec3f dir, sh::Vec3f& from) {
  if (l.player >= 0) {
    hurt(s, l.player, slot, dir, damage, kick, false, weapon);
    effect(s, gc::kQ2HitBlood, l.end, l.normal);
    skip |= 1u << l.player;
    return true;
  }
  if (l.fraction >= 1 || monster_index(s, l.mover) < 0) return false;
  const char* blood = blood_of(s, l.mover);
  map_damage(s, l.mover, slot, damage, dir, false, &l.end);
  effect(s, blood, l.end, l.normal);
  skip_entity = l.mover;
  from = l.end;
  return true;
}

void PlayerRounds::rail_end(sh::Vec3f start, const Line& l) {
  if (breaks(s, l.mover)) effect(s, gc::kQ2RailSparks, l.end, l.normal);
  map_damage(s, l.mover, slot, damage);
  line_effect(s, gc::kQ2RailLine, start, l.end, slot + 1);
  monster_noise(s, slot, l.end, true);
}

void MonsterRound::strike(const Line& l, sh::Vec3f dir) {
  if (l.player >= 0) {
    const FightBlowFrom by(s, from);
    hurt(s, l.player, -1, dir, damage, kick, false, cause);
    effect(s, gc::kQ2HitBlood, l.end, l.normal);
    return;
  }
  if (l.fraction >= 1 || l.sky) return;
  const bool body = l.mover >= 0 && monster_index(s, l.mover) >= 0;
  const char* told = body                 ? blood_of(s, l.mover)
                     : breaks(s, l.mover) ? gc::kQ2HitSparks
                                          : gc::kQ2HitBullet;
  if (body)
    monster_damage(s, l.mover, -2 - from, damage, dir, false, &l.end);
  else
    map_damage(s, l.mover, -1, damage);
  effect(s, told, l.end, l.normal);
}

}  // namespace shooters_edge::server::detail::q2_fight
