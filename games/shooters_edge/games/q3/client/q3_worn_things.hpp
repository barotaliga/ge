// ANOTHER GAME'S WEAPONS IN QUAKE III ARENA'S WINDOW (classic remix's `cr_items`, the server's
// `sv_wear`): the models each slot's worn weapon is drawn by, read with the world's things
// (q3_things.hpp) and drawn in the slot's place: its own view model at the eye, the model it lies
// on a map as in another player's hands, its own missile in flight.
//
// Quake's and Quake II's models are of the first two families (`.mdl` with its pictures inside,
// `.md2` naming a picture file): each is read as one surface over the whole model, drawn with its
// first picture (an `.mdl`'s through the game's palette), and lit by every frame's smooth normals.
//
//   const std::vector<Q3WornSet> sets = q3_read_worn(read);   // every wear the files can draw
//   const Q3WornArm* arm = q3_worn_arm(sets, scene.wear, fig.weapon);
//   const Q3WornLook* look = q3_worn_look(sets, scene.wear, item.item);  // an item's place
//
// ge:summary Another game's weapons' models (view, held, missile) and items' models, read and found
// ge:keywords q3 remix cr_items sv_wear worn-arms worn-things view-model mdl md2 first-family
// ge:keywords second-family one-surface q3_read_worn q3_worn_arm q3_read_any_thing q3_worn_look
// ge:keywords worn-items item-looks
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <array>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::client {

// A slot's worn weapon as drawn: its view model, the model a player holds it as, its missile.
struct Q3WornArm {
  Q3Thing view, held, missile;
  bool has_view = false, has_held = false, has_missile = false;
  bool gripped = false;        // `held` has its grip at its origin (ours); else its middle is held
  std::array<float, 3> tip{};  // the front of `view` at rest, in the model: where its bolt starts
};

// An item place's worn look: the model and how far over Quake III Arena's place it stands.
struct Q3WornLook {
  Q3Thing thing;
  int32_t lift = 0;
  bool has = false;
  // It moves as the game it is from has it, not as Quake III Arena's items do: no bob, turning
  // where `turns` says so, its light pulsing where `glows` does. Ours move as Quake III Arena's.
  bool own_motion = false, turns = false, glows = false;
};

// One wear's weapons by Quake III Arena's weapon number, and its items' looks by the item table's
// row (games/q3/defs/q3_worn_items.hpp).
struct Q3WornSet {
  const server::Q3Wear* wear = nullptr;
  std::array<Q3WornArm, ge::classic::kQ3TeamArenaWeaponCount> arms{};
  std::vector<Q3WornLook> items;
};

// `name` read with its material joined to the read's scene: a third-family model as
// `q3_read_thing` reads it, one of the first two families as one surface drawn with its picture
// `skin` (the first when it has fewer), or the picture file `picture` where it names none; a
// folder's name (ending in a slash) as its figure on bones baked in the skin `picture`
// (classic/figure_bones.hpp). `painted`: given the picture a file of the first two families is
// drawn with. False: no such file, or nothing to draw it with.
bool q3_read_any_thing(const ThingsRead& r, const std::string& name, Q3Thing& out, int skin = 0,
                       const std::string& picture = {}, ge::assets::Image* painted = nullptr);

// The middle of the front of a held model at rest, in the model: its muzzle, or between its prongs.
std::array<float, 3> q3_front_of(const ge::morph::Model& model);

// Every wear this build knows whose models the read's files hold (another game's install is in
// them while the remix is on), each slot read as far as they go.
std::vector<Q3WornSet> q3_read_worn(const ThingsRead& r);

// The arm `wear` puts in `weapon`'s slot, as read; null: the slot draws its own.
const Q3WornArm* q3_worn_arm(const std::vector<Q3WornSet>& sets, const server::Q3Wear* wear,
                             int32_t weapon);

// The look `wear` gives the item of table row `row`, as read; null: the item draws its own. A
// weapon lying on the map is drawn as its slot's worn weapon.
const Q3WornLook* q3_worn_look(const std::vector<Q3WornSet>& sets, const server::Q3Wear* wear,
                               int32_t row);

}  // namespace shooters_edge::client
