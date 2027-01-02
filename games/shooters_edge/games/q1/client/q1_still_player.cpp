// QUAKE'S PLAYER STOOD STILL for a hub's Settings page (client/tv/still_scene.hpp), as a multiview
// recording's frame would show him: a little hurt, in yellow armour, the rocket
// launcher in his hands and something of every ammunition.
//
// ge:summary Quake's still player for the Settings page's pictures and preview
// ge:keywords q1 still_player still-scene q1_still_player settings preview
// ge:skill shooter net
// ge:test tests/shooters_edge_still_scene_test.cpp
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

void q1_still_player(DemoState& s);  // games/q1/client/q1_module.cpp's row
void q1_still_player(DemoState& s) {
  constexpr int kLauncher = 32, kGuns = 1 | 2 | 4 | 8 | kLauncher | 64, kMelee = 4096,
                kYellow = 16384, kRockets = 1024;
  s.format = DemoFormat::multiview;
  s.stats[kStatHealth] = 87;
  s.stats[kStatArmour] = 112;
  s.stats[kStatItems] = kGuns | kMelee | kYellow | kRockets;
  s.stats[kStatActiveWeapon] = kLauncher;
  s.stats[kStatWeapon] = 1;
  s.stats[kStatAmmo] = s.stats[kStatRockets] = 24;
  s.stats[kStatShells] = 40;
  s.stats[kStatNails] = 120;
  s.stats[kStatCells] = 65;
}

}  // namespace shooters_edge::client
