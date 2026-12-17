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
//
// ge:summary Another game's weapons' models (view, held, missile) read and found by the slot
// ge:keywords q3 remix cr_items sv_wear worn-arms worn-things view-model mdl md2 first-family
// ge:keywords second-family one-surface q3_read_worn q3_worn_arm q3_read_any_thing
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <array>
#include <string>
#include <vector>

#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::client {

// A slot's worn weapon as drawn: its view model, the model a player holds it as, its missile.
struct Q3WornArm {
  Q3Thing view, held, missile;
  bool has_view = false, has_held = false, has_missile = false;
};

// One wear's weapons by Quake III Arena's weapon number.
struct Q3WornSet {
  const server::Q3Wear* wear = nullptr;
  std::array<Q3WornArm, ge::classic::kQ3WeaponCount> arms{};
};

// `name` read with its material joined to the read's scene: a third-family model as
// `q3_read_thing` reads it, one of the first two families as one surface drawn with its first
// picture. False: no such file, or nothing to draw it with.
bool q3_read_any_thing(const ThingsRead& r, const std::string& name, Q3Thing& out);

// Every wear this build knows whose models the read's files hold (another game's install is in
// them while the remix is on), each slot read as far as they go.
std::vector<Q3WornSet> q3_read_worn(const ThingsRead& r);

// The arm `wear` puts in `weapon`'s slot, as read; null: the slot draws its own.
const Q3WornArm* q3_worn_arm(const std::vector<Q3WornSet>& sets, const server::Q3Wear* wear,
                             int32_t weapon);

}  // namespace shooters_edge::client
