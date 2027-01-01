// QUAKE II'S PLAYER STOOD STILL for a hub's Settings page (client/tv/still_scene.hpp), as a
// recording's frame would show him: a little hurt, in combat armour, the rocket launcher in his
// hands, his bar run from the program and the numbers a match's server sends.
//
// ge:summary Quake II's still player for the Settings page's pictures and preview
// ge:keywords q2 still_player still-scene q2_still_player settings preview
// ge:skill shooter net
// ge:test tests/shooters_edge_still_scene_test.cpp
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/defs/q2_weapon_table.hpp"
#include "shooters_edge/games/q2/server/q2_bar.hpp"

namespace shooters_edge::client {

void q2_still_player(DemoState& s);  // games/q2/client/q2_module.cpp's row
void q2_still_player(DemoState& s) {
  s.format = DemoFormat::q2;
  s.player = 0;
  s.names[0] = "player";
  const server::SqWeaponRow& gun =
      server::kSqWeapons[static_cast<size_t>(server::SqWeapon::rocket_launcher)];
  s.models = {"", gun.view_model};
  s.players.resize(1);
  s.players[0].weapon_frame = gun.last_fire + 1;  // at rest: its first frames raise it into view
  s.stats[kStatHealth] = 87;
  s.stats[kStatWeapon] = 1;
  s.status_bar = server::sq_bar_program(true);
  s.images = {"", "i_health", "a_rockets", "i_combatarmor"};
  // By the stats' numbers (server/q2_bar.hpp): health, ammo and armour, each after its picture.
  s.q2_stats[0] = 1, s.q2_stats[1] = 87;
  s.q2_stats[2] = 2, s.q2_stats[3] = 24;
  s.q2_stats[4] = 3, s.q2_stats[5] = 62;
}

}  // namespace shooters_edge::client
