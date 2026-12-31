// WHERE A QUAKE MONSTER'S SHOT LEAVES IT: units ahead, right and up of its origin, in the
// direction it faces. Measured on the original game: each kind made to fire, its missile's (or its
// lightning's) first place read back against its body's. The campaign's rules and Quake II's
// server wearing Quake's monsters (classic remix's `cr_monsters q1`) both start their shots here.
//
// ge:summary Quake's monsters' muzzles: where each kind's shot leaves it, measured on the original
// ge:keywords q1 monster muzzle gun-place shot-start laser spike grenade flesh lightning
// ge:skill classic shooter
// ge:test tests/shooters_edge_q1_muzzles_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <string_view>

namespace ge::classic {

struct Q1Muzzle {
  float ahead = 0, right = 0, up = 0;
};

namespace q1_muzzles {

struct Row {
  std::string_view classname;
  Q1Muzzle at;
  bool sides = false;  // its shots leave from one side and the other in turn, the left first
};

inline constexpr Row kRows[] = {
    {"monster_army", {10, 0, 20.8f}},      // the rifle, at seven tenths of its height
    {"monster_enforcer", {30, 8.5f, 16}},  // the barrel on its right arm
    {"monster_ogre", {0, 0, 0}},           // from the hip: its grenade starts inside it
    {"monster_ogre_marksman", {0, 0, 0}}, {"monster_wizard", {14, 14, 30}, true},
    {"monster_zombie", {-10, -22, 6}},  // the arm drawn back
    {"monster_hell_knight", {20, 0, 8}},  {"monster_shalrath", {0, 0, 10}},
    {"monster_shambler", {0, 0, 40}},  // between its raised claws
};

}  // namespace q1_muzzles

// Where shot `n` of an attack leaves a `classname`; not `known` for a kind that fires nothing.
struct Q1ShotPlace {
  bool known = false;
  Q1Muzzle at{};
};
constexpr Q1ShotPlace q1_muzzle(std::string_view classname, int n = 0) {
  for (const q1_muzzles::Row& r : q1_muzzles::kRows) {
    if (r.classname != classname) continue;
    Q1Muzzle at = r.at;
    if (r.sides && n % 2 == 0) at.right = -at.right;
    return {true, at};
  }
  return {};
}

}  // namespace ge::classic
