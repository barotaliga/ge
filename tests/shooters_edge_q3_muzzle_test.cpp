// Quake III's own gun under the shared muzzle fire: its powder guns burn it and its energy weapons
// keep their own light; a shot starts its fire once however many frames show it, the fire rides
// the gun as the eye moves on, and with r_muzzleflash_smoke off a shot throws nothing.
//
// ge:summary Tests: Quake III's own gun's muzzle handed to the shared muzzle fire
// ge:keywords q3 own_muzzle_fx own-hand-fires things-muzzle muzzle-fire r_muzzleflash_smoke test
// ge:skill shooter render testing

#include <cmath>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

// The machine gun held, its muzzle 20 units ahead of an eye at the origin, a shot `shot` seen at
// `fired_ms`.
cl::ThingsMuzzle machine_gun(int32_t shot, int32_t fired_ms) {
  cl::ThingsMuzzle m;
  m.held = true;
  m.weapon = gc::kQ3Machinegun;
  m.shot = shot;
  m.fired_ms = fired_ms;
  m.at[0] = 20;
  return m;
}

// The eye at the origin looking along the map's +x (heading 90 degrees: the engine's +x).
ge::render::FrameView eye_at(double x, double t) {
  ge::render::FrameView v;
  v.eye[0] = x;
  v.heading = 1.5707963267948966;
  v.time_s = t;
  return v;
}

}  // namespace

TEST(quake_iiis_powder_guns_burn_the_shared_muzzle_fire_and_its_energy_weapons_do_not) {
  CHECK(cl::q3_shared_muzzle(gc::kQ3Machinegun));
  CHECK(cl::q3_shared_muzzle(gc::kQ3Shotgun));
  CHECK(cl::q3_shared_muzzle(gc::kQ3RocketLauncher));
  CHECK(cl::q3_shared_muzzle(gc::kQ3Chaingun));
  CHECK(!cl::q3_shared_muzzle(gc::kQ3Railgun));
  CHECK(!cl::q3_shared_muzzle(gc::kQ3LightningGun));
  CHECK(!cl::q3_shared_muzzle(gc::kQ3Gauntlet));
  CHECK(!cl::q3_shared_muzzle(-1));
  CHECK(cl::fx_of("q3").own_hand_fires.size() == size_t(gc::kQ3TeamArenaWeaponCount));
}

TEST(a_shot_burns_once_on_the_muzzle_and_rides_the_gun_as_the_eye_moves) {
  const cl::FxModule& q3 = cl::fx_of("q3");
  cl::OwnHandFire hand;
  cl::FxState state;
  state.on.muzzles = true;
  cl::FxFrame one;
  cl::own_muzzle_fx(hand, q3, machine_gun(7, 0), eye_at(0, 0), state, one);
  CHECK(one.flames.size() == 1);
  if (one.flames.size() != 1) return;
  double at[3];
  const float muzzle[3] = {20, 0, 0};
  ge::bsp::to_engine(muzzle, at);
  CHECK(std::abs(one.flames[0].pose.at[0] - at[0]) < 1e-4);
  // The next frame: the eye a metre on and the gun with it; the things drew the muzzle a frame
  // ago, so it is carried to this eye. The same shot starts no second fire.
  cl::FxFrame two;
  cl::own_muzzle_fx(hand, q3, machine_gun(7, 5), eye_at(1, 0.004), state, two);
  CHECK(two.flames.size() == 1);
  if (two.flames.size() == 1) CHECK(std::abs(two.flames[0].pose.at[0] - (at[0] + 1)) < 1e-4);
}

TEST(with_the_switch_off_a_shot_throws_no_fire) {
  const cl::FxModule& q3 = cl::fx_of("q3");
  cl::OwnHandFire hand;
  cl::FxState state;
  state.on.muzzles = false;
  cl::FxFrame out;
  cl::own_muzzle_fx(hand, q3, machine_gun(9, 0), eye_at(0, 0), state, out);
  CHECK(out.flames.empty() && out.births.empty());
  // A game that draws no gun of its own has no fire to burn.
  cl::FxFrame none;
  state.on.muzzles = true;
  cl::OwnHandFire other;
  cl::own_muzzle_fx(other, cl::no_fx(), machine_gun(9, 0), eye_at(0, 0), state, none);
  CHECK(none.flames.empty());
}
