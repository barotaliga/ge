// QUAKE III ARENA'S THINGS IN THE CLASSIC PICTURE: a frame's scene (q3_scene.hpp: figures, items,
// shots, lights) turned into the meshes and the moving lights a 46 map's picture is drawn with
// (shooters_edge/client/world/world_things.hpp), each as the game's own renderer drew it.
//
// - **Read once** (`make_q3_things`, the world's read): every item's models off the item table,
//   each weapon's barrel and flash beside its item's model, the missiles, the power-ups' shells,
//   and the figures the match shows. All their materials join the picture's scene there.
// - **A figure**: legs, torso and head posed off its state (games/q3/defs/q3_figure.hpp, a memory
// an
//   entity), the weapon it holds on the torso's tag with its barrel turning while it fires and
//   coasting after, the flash at the muzzle of a weapon fired without pause; a power's shell
//   over each part (the quad's, the battle suit's, regeneration's blink), or the shimmer alone
//   for one all but unseen. The viewer's own is drawn only in a mirror or through a portal. A
//   client whose figure was not read wears the first that was (`stood_in`). One new to the frame
//   (or back in it) stands whole in the clips its state plays, its parts facing its view.With
//   `v_ragdoll 1` one whose death has just begun falls as a body does and comes apart when the
//   game bursts it (q3_fallen.hpp), its shadow under where it lies, no weapon in its hands.
// - **An item** bobs and turns on the frame's clock (health twice as fast), a weapon half as
//   large again and turning about its middle, a power-up's ring or a health's sphere with it.
//   One that has just come back for taking grows from nothing over its first second. Under
//   `cg_simpleItems` all but a flag is its icon facing the eye, still. The red team's quad
//   shell glows red.
// - **A shot** is its weapon's missile, nose along the way it left (so a grenade keeps its
//   heading through its arc) and spinning a whole degree every four milliseconds; one at rest
//   stands on end and is still. The plasma gun's is a picture facing the eye; a rocket lights
//   its way.
// - **The lights**: the scene's own first, then what a rocket, the quad and a flag carried cast.
// - **The effects** (bursts, blood, rails, bolts, teleport flashes, smoke) are
//   q3_effect_meshes.hpp's, added to the same frame; a bolt starts at the muzzle of the weapon
//   hung in its shooter's hands here.
//
// ge:summary Quake III's frame scene drawn in the classic picture: figures, items, shots, lights
// ge:keywords q3 q3-things make_q3_things world-things classic-picture figure item missile shell
// ge:keywords barrel-spin muzzle-flash item-bob stood-in moving-light power-up quad plasma sprite
// ge:keywords ragdoll v_ragdoll fallen
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <cstdint>
#include <memory>

#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"

namespace shooters_edge::client {

// Null when the files hold nothing of the game's to draw (no item's model reads).
std::unique_ptr<WorldThings> make_q3_things(const ThingsRead& read);
// The same for another game's rules, whose list (`read.models`) names some of them: the items lying
// about, the missiles and the weapon in hand (q3_lent_scene.hpp).
std::unique_ptr<WorldThings> make_q3_lent_things(const ThingsRead& read);

// The clocks an item lying about is drawn by, at `time_ms` of the frame.
struct Q3ItemClock {
  float lift = 0;       // units over where it rests
  float turn = 0;       // degrees about the upright, an item's
  float turn_fast = 0;  // and a health's
  float ring = 0;       // a power-up's ring, the other way
};
Q3ItemClock q3_item_clock(int32_t time_ms, int32_t entity);

// A barrel's turn about its own length, kept from frame to frame.
struct Q3BarrelSpin {
  int32_t since_ms = 0;  // when it last started or let go
  float from = 0;        // degrees then
  bool turning = false;
};
// The barrel's angle at `now_ms`, degrees, the trigger `held` or not: a steady turn while held,
// a second's coast to rest after.
float q3_barrel_angle(Q3BarrelSpin& spin, int32_t now_ms, bool held);

// A shot's axes (forward, left, up): forward along `flight` (straight up for one at rest), the
// rest turned `degrees` about it.
void q3_shot_axes(const float flight[3], float degrees, float axis[3][3]);

// A railgun's glow in `fig`'s hands, its model's colour: the holder's first colour, dark the
// moment it fires and back over a second and a half. Any other weapon keeps `colour` as it is.
void q3_rail_glow(const Q3SceneFigure& fig, uint8_t colour[4]);

}  // namespace shooters_edge::client
