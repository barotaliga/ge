// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// TEAM ARENA'S PERSISTENT POWERS IN QUAKE III ARENA'S RULES: the scout, the guard, the doubler
// and the ammo regen. One is held at a time, taken only by the side the map gives it to
// (q3_can_grab), kept until its holder dies or leaves, and then it stands at its place again.
//
// - **Taken**, each sets the holder's most health by his handicap (1 to 100, 100 when unset):
//   the guard doubles it and fills health and armour to it; the scout takes his armour away.
// - **Held** (elsewhere, by the held power's tag in the state's persistent stat): the scout runs
//   and fires half again as fast (q3_turn.cpp, q3_move.cpp); the ammo regen fires as haste does
//   and grows each weapon's rounds back on its own clock (`q3_regrow_ammo`); the doubler doubles
//   every shot's damage (q3_weapons.cpp); the guard regrows health toward the handicap
//   (q3_body.hpp's second) and halves the handicap its holder deals by (`q3_dealer_most`).
//
// ge:summary Team Arena's persistent powers: scout, guard, doubler, ammo regen; taken, dropped
// ge:keywords q3 team-arena persistent-powerup scout guard doubler ammo-regen ammoregen handicap
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>

#include "gen3/text.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kFullHandicap = 100;

// The rounds the ammo regen grows a weapon to, by how many at a time, and how often (ms).
struct Regrowth {
  int32_t weapon, most, step, every_ms;
};
constexpr Regrowth kRegrowth[] = {
    {gc::kQ3Machinegun, 50, 4, 1000},      {gc::kQ3Shotgun, 10, 1, 1500},
    {gc::kQ3GrenadeLauncher, 10, 1, 2000}, {gc::kQ3RocketLauncher, 10, 1, 1750},
    {gc::kQ3LightningGun, 50, 5, 1500},    {gc::kQ3Railgun, 10, 1, 1750},
    {gc::kQ3PlasmaGun, 50, 5, 1500},       {gc::kQ3Bfg, 10, 1, 4000},
    {gc::kQ3Nailgun, 10, 1, 1250},         {gc::kQ3ProxLauncher, 5, 1, 2000},
    {gc::kQ3Chaingun, 100, 5, 1000},
};

float handicap(const Q3Game& g, const Q3Ent& player) {
  const float said =
      ge::gen3::read_float(ge::gen3::info_get(g.user_info[player.s.number], "handicap"));
  return said <= 0 || said > kFullHandicap ? kFullHandicap : said;
}

}  // namespace

int32_t q3_take_persistent(Q3Game& g, Q3Ent& power, Q3Ent& taker) {
  Q3Client& c = g.client_of(taker);
  const int32_t back = gc::q3_pick_up(c.ps, taker.health, power.item, {});
  c.persistent_item = q3_num(g, power);
  const float most = handicap(g, taker);
  switch (gc::q3_persistent_of(power.item)) {
    case gc::kQ3PowerGuard: {
      const auto doubled = static_cast<int32_t>(2 * most);
      taker.health = doubled;
      for (const int32_t stat : {gc::kQ3StatHealth, gc::kQ3StatMaxHealth, gc::kQ3StatArmor})
        c.ps.stats[stat] = doubled;
      c.pers.max_health = doubled;
      return back;
    }
    case gc::kQ3PowerScout:
      c.ps.stats[gc::kQ3StatArmor] = 0;
      break;
    case gc::kQ3PowerAmmoRegen:
      std::ranges::fill(c.ammo_times, 0);
      break;
    default:
      break;
  }
  c.pers.max_health = static_cast<int32_t>(most);
  return back;
}

void q3_drop_persistent(Q3Game& g, Q3Ent& player) {
  Q3Client& c = g.client_of(player);
  if (c.persistent_item < 0) return;
  Q3Ent& power = g.ents[std::exchange(c.persistent_item, -1)];
  power.r.sv_flags &= ~kQ3SvNoClient;
  power.s.flags &= ~gc::kQ3EfNoDraw;
  power.r.contents = gc::kQ3Trigger;
  q3_link(g.space, power);
  c.ps.stats[gc::kQ3StatPersistent] = 0;
}

void q3_regrow_ammo(Q3Client& c, int32_t msec) {
  if (gc::q3_persistent_of(c.ps.stats[gc::kQ3StatPersistent]) != gc::kQ3PowerAmmoRegen) return;
  for (const Regrowth& r : kRegrowth) {
    int32_t& clock = c.ammo_times[r.weapon];
    int32_t& rounds = c.ps.ammo[r.weapon];
    clock = rounds >= r.most ? 0 : clock + msec;
    if (clock < r.every_ms) continue;
    clock %= r.every_ms;
    rounds = std::min(rounds + r.step, r.most);
  }
}

int32_t q3_dealer_most(const gc::Q3PlayerState& ps) {
  const int32_t most = ps.stats[gc::kQ3StatMaxHealth];
  return gc::q3_persistent_of(ps.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerGuard ? most / 2
                                                                                    : most;
}

}  // namespace shooters_edge::server
