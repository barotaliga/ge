// The team line read off a player's body, hand and powerups.
//
// ge:summary sq_team_info defined
// ge:keywords q2 team-info sq_team_info team-overlay best-weapon
// ge:skill shooter net
// ge:test tests/shooters_edge_q2_team_info_test.cpp
#include "shooters_edge/games/q2/server/q2_team_info.hpp"

#include <utility>

#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server {

namespace {

using Named = std::pair<SqWeapon, const char*>;

// Best first.
constexpr Named kOwn[] = {{SqWeapon::bfg, "BFG"},
                          {SqWeapon::railgun, "RG"},
                          {SqWeapon::rocket_launcher, "RL"},
                          {SqWeapon::hyperblaster, "HB"},
                          {SqWeapon::chaingun, "CG"},
                          {SqWeapon::grenade_launcher, "GL"},
                          {SqWeapon::super_shotgun, "SSG"},
                          {SqWeapon::machinegun, "MG"},
                          {SqWeapon::shotgun, "SG"}};
constexpr Named kQuake[] = {
    {SqWeapon::q1_rocket_launcher, "RL"},  {SqWeapon::q1_lightning, "LG"},
    {SqWeapon::q1_grenade_launcher, "GL"}, {SqWeapon::q1_super_nailgun, "SNG"},
    {SqWeapon::q1_super_shotgun, "SSG"},   {SqWeapon::q1_nailgun, "NG"},
    {SqWeapon::q1_shotgun, "SG"}};
constexpr Named kArena[] = {{SqWeapon::q3_bfg, "BFG"},
                            {SqWeapon::q3_railgun, "RG"},
                            {SqWeapon::q3_rocket_launcher, "RL"},
                            {SqWeapon::q3_lightning, "LG"},
                            {SqWeapon::q3_plasma, "PG"},
                            {SqWeapon::q3_grenade_launcher, "GL"},
                            {SqWeapon::q3_shotgun, "SG"},
                            {SqWeapon::q3_machinegun, "MG"}};

}  // namespace

ge::shooter::TeamInfo sq_team_info(const Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  const SqBody& b = p.body;
  ge::shooter::TeamInfo t;
  t.slot = slot;
  t.origin = {static_cast<float>(p.move.origin[0]) * 0.125f,
              static_cast<float>(p.move.origin[1]) * 0.125f,
              static_cast<float>(p.move.origin[2]) * 0.125f};
  t.health = b.health;
  t.armour = b.armour_count;
  t.geared = true;
  t.gear.armour_class = b.armour_count > 0 ? static_cast<int>(b.armour) : 0;
  const auto holds = [&](SqWeapon w) { return sq_holds(b, static_cast<int>(w)); };
  int best = -1;
  const auto first = [&](std::span<const Named> rows) {
    for (const Named& r : rows)
      if (holds(r.first)) {
        best = static_cast<int>(r.first);
        t.gear.weapons = r.second;
        return;
      }
  };
  if (b.worn == SqArsenal::quake) {
    first(kQuake);
    if (holds(SqWeapon::q1_rocket_launcher) && holds(SqWeapon::q1_lightning))
      t.gear.weapons = "RLG";
  } else if (b.worn == SqArsenal::arena) {
    first(kArena);
  } else {
    first(kOwn);
    if (best != static_cast<int>(SqWeapon::bfg) && holds(SqWeapon::railgun) &&
        holds(SqWeapon::rocket_launcher))
      t.gear.weapons = "RLRG";
  }
  if (best >= 0 && kSqWeapons[best].per_shot > 0)
    t.ammo = b.ammo[static_cast<int>(kSqWeapons[best].ammo)];
  const double now = s.level_time;
  if (p.quad_until > now) t.gear.powers += 'Q';
  if (p.invulnerable_until > now) t.gear.powers += 'I';
  return t;
}

}  // namespace shooters_edge::server
