// QUAKE III ARENA'S PLAYER STOOD STILL for a hub's Settings page (client/tv/still_scene.hpp), as a
// snapshot would show him: a little hurt, armoured, the rocket launcher in his hands, alone in a
// free-for-all.
//
// ge:summary Quake III Arena's still player for the Settings page's pictures and preview
// ge:keywords q3 still_player still-scene q3_still_player settings preview
// ge:skill shooter net
// ge:test tests/shooters_edge_still_scene_test.cpp
#include <algorithm>
#include <memory>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

void q3_still_player(DemoState& s);  // games/q3/client/q3_module.cpp's row
void q3_still_player(DemoState& s) {
  namespace gc = ge::classic;
  constexpr int32_t kNow = 60'000;  // ms: a minute into the match
  s.format = DemoFormat::q3;
  s.player = 0;
  s.view_height = 26;
  s.names[0] = "player";
  s.figure_keys[0] = "sarge";
  s.skins[0] = "default";
  const auto view = std::make_shared<Q3DemoView>();
  gc::Q3PlayerState& p = view->player;
  p.command_time = kNow;
  p.ground_entity = gc::kQ3EntityWorld;
  p.weapon = gc::kQ3RocketLauncher;
  p.view_height = 26;
  const float eye[3] = {s.eye.x, s.eye.y, s.eye.z}, look[3] = {s.angles.x, s.angles.y, s.angles.z};
  std::ranges::copy(eye, p.origin);
  p.origin[2] -= 26;
  std::ranges::copy(look, p.view_angles);
  p.stats[gc::kQ3StatHealth] = 87;
  p.stats[gc::kQ3StatMaxHealth] = 100;
  p.stats[gc::kQ3StatArmor] = 62;
  p.stats[gc::kQ3StatWeapons] = 1 << gc::kQ3Gauntlet | 1 << gc::kQ3Machinegun |
                                1 << gc::kQ3Shotgun | 1 << gc::kQ3RocketLauncher;
  p.ammo[gc::kQ3RocketLauncher] = 24;
  s.stats[kStatHealth] = 87;
  s.stats[kStatActiveWeapon] = gc::kQ3RocketLauncher;
  view->server_time = kNow;
  view->scene.time_ms = kNow;
  q3_scene_own(view->scene, p);
  s.module_view = view;
}

}  // namespace shooters_edge::client
