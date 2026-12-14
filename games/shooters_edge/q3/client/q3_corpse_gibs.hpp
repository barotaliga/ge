// A BODY QUAKE III ARENA'S RULES BURST, THROWN AS THE OTHER GAMES' DEAD ARE (v_ragdoll_gibs under
// v_ragdoll, the modern look): the game's own pieces (its skull or brain, its abdomen, arm, chest
// and the rest), but as many as app/corpse_burst.hpp throws a body and flown by the energy of the
// blow that burst it rather than the game's fixed throw. Off (v_ragdoll_gibs 0, v_ragdoll 0, the
// classic picture) the game's own throw (q3_gibs.hpp's `q3_gibs_thrown`) is kept.
//
// - **The blow** is read off the scene's fresh effects round the burst: a blast's at its distance
//   from the heart (corpse_burst.hpp's `blast_damage_at`), a rail through it (100), a missile's
//   or a bullet's hit on it (each weapon's raw damage), the hardest of them; none seen, a rail's
//   worth straight up (the game bursts only a body hit hard).
// - **The body** is laid where it burst, along a way the seed picks, the head at one end; each
//   piece sets off from its part of it.
// - **Each piece** keeps the game's model, falls and bleeds as the game's do (q3_gib_step), keeps
//   less of its speed off what it strikes (flesh), and is drawn at its own size, turning as it
//   flies.
//
// ge:summary Quake III Arena's burst bodies thrown by the blow's energy (v_ragdoll_gibs)
// ge:keywords v_ragdoll_gibs corpse-burst gibs q3 energy shootable-corpse pieces
// ge:skill shooter
// ge:test tests/shooters_edge_corpse_burst_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/q3/client/q3_gibs.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"

namespace shooters_edge::client {

// The hardest blow `scene`'s fresh effects show on the body at `at` (map units), as a limp body's
// blow at `t` (world m): a blast's heart, a round's hit, a rail's point nearest it (a beam's:
// r_gore slices along it); its damage the raw damage. None seen: a rail's worth straight up at
// `at`.
LimpBlow q3_burst_blow(const Q3Scene& scene, const ge::shooter::Vec3f& at, double t);

// The pieces of the body `burst` (a gibs effect) names, thrown at `now_ms` by the hardest blow
// `scene`'s fresh effects show near it; `seed` picks the rest.
std::vector<Q3Gib> q3_corpse_gibs(const Q3Scene& scene, const Q3SceneEffect& burst, int32_t now_ms,
                                  uint32_t seed);

}  // namespace shooters_edge::client
