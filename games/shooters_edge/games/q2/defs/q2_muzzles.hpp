// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later): the guns' places.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// WHERE A QUAKE II MONSTER'S GUN IS, by the protocol's monster-flash value: units ahead, right and
// up of the monster's origin, in the direction it faces. The server's shot leaves from there and
// the window lights the flash there, so the two agree. `q2_gun_of` says which value a shot of a
// kind is: its place (`at`) and the value it sends (`sends`, now and then another's).
//
// ge:summary Quake II's monsters' muzzles: the gun's place by flash value, the value by shot
// ge:keywords q2 monster muzzle gun-place flash-value flash-offset barrel soldier-stance
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_muzzles_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <array>
#include <cstdint>
#include <string_view>

#include "shooters_edge/games/q2/defs/q2_monster_kind.hpp"

namespace ge::classic {

struct Q2Muzzle {
  float ahead = 0, right = 0, up = 0;
};

namespace q2_muzzles {

struct Run {  // the values `first` to `last` share a place
  int16_t first, last;
  Q2Muzzle at;
};

inline constexpr Run kRuns[] = {
    // The tank's blaster, its machine gun across its sweep, its rockets.
    {1, 1, {20.7f, -18.5f, 28.7f}},
    {2, 2, {16.6f, -21.5f, 30.1f}},
    {3, 3, {11.8f, -23.9f, 32.1f}},
    {4, 4, {22.9f, -0.7f, 25.3f}},
    {5, 5, {22.2f, 6.2f, 22.3f}},
    {6, 6, {19.4f, 13.1f, 18.6f}},
    {7, 7, {19.4f, 18.8f, 18.6f}},
    {8, 8, {17.9f, 25, 18.6f}},
    {9, 9, {14.1f, 30.5f, 20.6f}},
    {10, 10, {9.3f, 35.3f, 22.1f}},
    {11, 11, {4.7f, 38.4f, 22.1f}},
    {12, 12, {-1.1f, 40.4f, 24.1f}},
    {13, 13, {-6.5f, 41.2f, 24.1f}},
    {14, 14, {3.2f, 40.1f, 24.7f}},
    {15, 15, {11.7f, 36.7f, 26}},
    {16, 16, {18.9f, 31.3f, 26}},
    {17, 17, {24.4f, 24.4f, 26.4f}},
    {18, 18, {27.1f, 17.1f, 27.2f}},
    {19, 19, {28.5f, 9.1f, 28}},
    {20, 20, {27.1f, 2.2f, 28}},
    {21, 21, {24.9f, -2.8f, 28}},
    {22, 22, {21.6f, -7, 26.4f}},
    {23, 23, {6.2f, 29.1f, 49.1f}},
    {24, 24, {6.9f, 23.8f, 49.1f}},
    {25, 25, {8.3f, 17.8f, 49.5f}},
    // The infantryman, aiming, then thrown back as it dies.
    {26, 26, {26.6f, 7.1f, 13.1f}},
    {27, 27, {18.2f, 7.5f, 15.4f}},
    {28, 28, {17.2f, 10.3f, 17.9f}},
    {29, 29, {17, 12.8f, 20.1f}},
    {30, 30, {15.1f, 14.1f, 21.8f}},
    {31, 31, {11.8f, 17.2f, 23.1f}},
    {32, 32, {11.4f, 20.2f, 21}},
    {33, 33, {9, 23, 18.9f}},
    {34, 34, {13.9f, 18.6f, 17.7f}},
    {35, 35, {15.4f, 15.6f, 15.8f}},
    {36, 36, {10.2f, 15.2f, 25.1f}},
    {37, 37, {-1.9f, 15.1f, 28.2f}},
    {38, 38, {-12.4f, 13, 20.2f}},
    // The soldier's blaster, shotgun and machine gun: his first shot and his second.
    {39, 39, {12.72f, 9.24f, 9.36f}},
    {40, 40, {25.32f, 4.32f, 22.8f}},
    {41, 41, {12.72f, 9.24f, 9.36f}},
    {42, 42, {25.32f, 4.32f, 22.8f}},
    {43, 43, {12.72f, 9.24f, 9.36f}},
    {44, 44, {25.32f, 4.32f, 22.8f}},
    // The gunner's chaingun and its launcher.
    {45, 45, {34.615f, 4.485f, 22.54f}},
    {46, 46, {33.465f, 2.875f, 23.805f}},
    {47, 47, {32.43f, 2.875f, 25.53f}},
    {48, 48, {32.43f, 4.14f, 25.3f}},
    {49, 49, {30.935f, 2.3f, 26.91f}},
    {50, 50, {30.475f, 0.69f, 23.92f}},
    {51, 51, {30.935f, 0.575f, 24.725f}},
    {52, 52, {33.35f, 2.76f, 22.425f}},
    {53, 56, {5.29f, -19.32f, 8.395f}},
    // The iron maiden.
    {57, 57, {24.8f, -9, 39}},
    // The flyer, left and right.
    {58, 58, {12.1f, 13.4f, -14.5f}},
    {59, 59, {12.1f, -7.4f, -14.5f}},
    // The medic.
    {60, 60, {12.1f, 5.4f, 16.5f}},
    // The gladiator.
    {61, 61, {30, 18, 28}},
    // The icarus.
    {62, 62, {32.5f, -0.8f, 10}},
    // The scripted figure.
    {63, 63, {18.4f, 7.4f, 9.6f}},
    // The super tank.
    {64, 69, {30, 30, 88.5f}},
    {70, 70, {16, -22.5f, 91.2f}},
    {71, 71, {16, -33.4f, 86.7f}},
    {72, 72, {16, -42.8f, 83.3f}},
    // The hornet: the left gun, the rockets.
    {73, 77, {32, -40, 70}},
    {78, 78, {22, 16, 10}},
    {79, 79, {22, 8, 10}},
    {80, 80, {22, -8, 10}},
    {81, 81, {22, -16, 10}},
    // The technician.
    {82, 82, {32.5f, -0.8f, 10}},
    // The soldier ducked, kneeling, on the run, and as he falls.
    {83, 85, {24.96f, 12.12f, -3.24f}},
    {86, 88, {9.12f, 11.16f, 0.96f}},
    {89, 91, {36.6f, 11.88f, -22.44f}},
    {92, 94, {33.12f, 4.08f, -12.48f}},
    {95, 97, {34.68f, 5.52f, -9.72f}},
    {98, 98, {37.8f, 11.52f, 12.12f}},
    {99, 100, {41.4f, 11.52f, 7.32f}},
    // The Makron.
    {101, 101, {17, -19.5f, 62.9f}},
    {102, 102, {-3.6f, -24.1f, 59.5f}},
    {103, 103, {-1.6f, -19.3f, 59.5f}},
    {104, 104, {-0.1f, -14.4f, 59.5f}},
    {105, 105, {2, -7.6f, 59.5f}},
    {106, 106, {3.4f, 1.3f, 59.5f}},
    {107, 107, {3.7f, 11.1f, 59.5f}},
    {108, 108, {-0.3f, 22.3f, 59.5f}},
    {109, 109, {-6, 33, 59.5f}},
    {110, 110, {-9.3f, 36.4f, 59.5f}},
    {111, 111, {-7, 35, 59.5f}},
    {112, 112, {-2.1f, 29, 59.5f}},
    {113, 113, {3.9f, 17.3f, 59.5f}},
    {114, 114, {6.1f, 5.8f, 59.5f}},
    {115, 115, {5.9f, -4.4f, 59.5f}},
    {116, 116, {4.2f, -14.1f, 59.5f}},
    {117, 117, {2.4f, -18.8f, 59.5f}},
    {118, 118, {-1.8f, -25.5f, 59.5f}},
    {119, 119, {-17.3f, 7.8f, 72.4f}},
    // Jorg: left, right, the ball.
    {120, 125, {78.5f, -47.1f, 96}},
    {126, 131, {78.5f, 46.7f, 96}},
    {132, 132, {6.3f, -9, 111.2f}},
    // The hornet's right gun.
    {133, 137, {32, 40, 70}},
    // Ground Zero's: the carrier, the turret, the stalker, the daedalus, the medic commander.
    {138, 138, {56, -32, 32}},
    {139, 139, {56, 32, 32}},
    {140, 140, {42, 24, 50}},
    {141, 143, {16, 0, 0}},
    {144, 144, {24, 0, 6}},
    {145, 145, {32.5f, -0.8f, 10}},
    {146, 146, {12.1f, 5.4f, 16.5f}},
    {147, 147, {32, 0, 6}},
    // The black widow, and her second body from 195.
    {148, 148, {57.72f, 14.5f, 88.81f}},
    {149, 149, {56, 32, 32}},
    {150, 150, {62, -20, 84}},
    {151, 151, {32, 0, 6}},
    {152, 152, {61, -32, 12}},
    {153, 153, {61, 32, 12}},
    {154, 154, {17, -62, 91}},
    {155, 155, {68, 12, 86}},
    {156, 156, {47.5f, 56, 89}},
    {157, 157, {54, 52, 91}},
    {158, 158, {58, 40, 91}},
    {159, 159, {68, 30, 88}},
    {160, 160, {74, 20, 88}},
    {161, 161, {73, 11, 87}},
    {162, 162, {73, 3, 87}},
    {163, 163, {70, -12, 87}},
    {164, 164, {67, -20, 90}},
    {165, 165, {-20, 76, 90}},
    {166, 166, {-8, 74, 90}},
    {167, 167, {0, 72, 90}},
    {168, 168, {10, 71, 89}},
    {169, 169, {23, 70, 87}},
    {170, 170, {32, 64, 85}},
    {171, 171, {40, 58, 84}},
    {172, 172, {48, 50, 83}},
    {173, 173, {54, 42, 82}},
    {174, 174, {56, 34, 82}},
    {175, 175, {58, 26, 82}},
    {176, 176, {60, 16, 82}},
    {177, 177, {59, 6, 81}},
    {178, 178, {58, -2, 80}},
    {179, 179, {57, -10, 79}},
    {180, 180, {54, -18, 78}},
    {181, 181, {42, -32, 80}},
    {182, 182, {36, -40, 78}},
    {183, 183, {68.4f, 10.88f, 82.08f}},
    {184, 184, {68.51f, 8.64f, 85.14f}},
    {185, 185, {68.66f, 6.38f, 88.78f}},
    {186, 186, {68.73f, 5.1f, 84.47f}},
    {187, 187, {68.82f, 4.79f, 80.52f}},
    {188, 188, {68.77f, 6.11f, 85.37f}},
    {189, 189, {68.67f, 7.99f, 90.24f}},
    {190, 190, {68.55f, 9.54f, 87.36f}},
    // The carrier's rockets.
    {191, 194, {0, 0, -5}},
    {195, 195, {69, -17.63f, 93.77f}},
    {196, 196, {69, -17.08f, 89.82f}},
    {197, 197, {69, -18.4f, 90.7f}},
    {198, 198, {69, -18.34f, 94.32f}},
    {199, 199, {69, -18.3f, 97.98f}},
    {200, 200, {45.04f, -59.02f, 92.24f}},
    {201, 201, {50.68f, -54.7f, 91.96f}},
    {202, 202, {56.57f, -47.72f, 91.65f}},
    {203, 203, {61.75f, -38.75f, 91.38f}},
    {204, 204, {65.55f, -28.76f, 91.24f}},
    {205, 205, {67.79f, -18.9f, 91.22f}},
    {206, 206, {68.6f, -9.52f, 91.23f}},
    {207, 207, {68.08f, 0.18f, 91.32f}},
    {208, 208, {66.14f, 9.79f, 91.44f}},
    {209, 209, {62.77f, 18.91f, 91.65f}},
    {210, 210, {58.29f, 27.11f, 92}},
    // The newer game's monsters (rounded to 8, which is all their light asks: no kind here fires
    // them).
    {211, 226, {32, 8, 0}},
    {227, 227, {88, 48, 64}},
    {228, 229, {64, 0, 24}},
    {230, 231, {48, -8, 72}},
    {232, 239, {16, 16, 16}},
    {240, 241, {24, 8, 24}},
    {242, 247, {24, 8, 16}},
    {251, 253, {12.72f, 9.24f, 9.36f}},
    {254, 255, {32, 8, 0}},
    {256, 259, {32, -8, 16}},
    {260, 260, {16, 16, 16}},
    {261, 262, {32, 0, 56}},
    {263, 264, {32.5f, -0.8f, 10}},
    {265, 288, {32, 8, 16}},
};

inline constexpr int kValues = 289;

inline constexpr std::array<Q2Muzzle, kValues> kPlaces = [] {
  std::array<Q2Muzzle, kValues> t{};
  for (const Run& r : kRuns)
    for (int v = r.first; v <= r.last; v++) t[size_t(v)] = r.at;
  return t;
}();

// The gun a kind's attack fires from: shot `n` of a loop is value `first` + n, round again after
// `shots`; barrel `i` of several fired together `aside` values on. `sends` when every shot sends
// one value whatever its place.
struct Gun {
  std::string_view classname;
  roster::Fire fire;
  int16_t first;
  int16_t shots = 1;
  int16_t aside = 0;
  int16_t sends = 0;
};

inline constexpr Gun kGuns[] = {
    {"monster_tank", roster::Fire::bolt, 1, 3},
    {"monster_tank", roster::Fire::burst, 4, 19},
    {"monster_tank", roster::Fire::rockets, 23, 3},
    {"monster_infantry", roster::Fire::burst, 26},
    {"monster_gunner", roster::Fire::burst, 45, 8},
    {"monster_gunner", roster::Fire::grenade, 53, 4},
    {"monster_chick", roster::Fire::rockets, 57},
    {"monster_flyer", roster::Fire::bolt, 58, 2},
    {"monster_medic", roster::Fire::bolt, 60},
    {"monster_gladiator", roster::Fire::rail, 61},
    {"monster_gladiator", roster::Fire::bolt, 61},
    {"monster_hover", roster::Fire::bolt, 62},
    {"monster_fixbot", roster::Fire::bolt, 62},
    {"misc_actor", roster::Fire::burst, 63},
    {"monster_supertank", roster::Fire::burst, 64, 6},
    {"monster_supertank", roster::Fire::rockets, 70, 3},
    {"monster_boss2", roster::Fire::guns, 73, 5, 60},
    {"monster_boss2", roster::Fire::rockets, 78, 1, 1},
    {"monster_floater", roster::Fire::bolt, 82},
    {"monster_makron", roster::Fire::bfg, 101},
    {"monster_makron", roster::Fire::sweep, 102, 17, 0, 102},
    {"monster_makron", roster::Fire::rail, 119},
    {"monster_jorg", roster::Fire::guns, 120, 6, 6},
    {"monster_jorg", roster::Fire::bfg, 132},
    {"monster_stalker", roster::Fire::bolt, 144},
    {"monster_daedalus", roster::Fire::bolt, 145},
    {"monster_medic_commander", roster::Fire::bolt, 146},
};

}  // namespace q2_muzzles

// The place of flash value `value`; its origin for one the protocol has not.
constexpr Q2Muzzle q2_muzzle(int value) {
  return value > 0 && value < q2_muzzles::kValues ? q2_muzzles::kPlaces[size_t(value)] : Q2Muzzle{};
}

// How a soldier stands as he fires (his first shot, his second, ducked, the heavy guard's held
// burst, prone, his two dying shots, on the run): each of his guns has a place for each.
enum class Q2Stance : uint8_t { first, second, ducked, burst, prone, falling, fallen, running };

// The gekk's mouth as it spits: no gun, so no value.
inline constexpr Q2Muzzle kQ2SpitMouth{-18, -0.8f, 26};
// The parasite's, its tongue out.
inline constexpr Q2Muzzle kQ2ParasiteMouth{24, 0, 6};

struct Q2GunShot {
  int at = 0;     // the value whose place it leaves from; 0: no gun of its own (it has only an eye)
  int sends = 0;  // the value its flash sends
};

// The value of a soldier's shot: his blaster (and the packs' bolts), shotgun or machine gun.
constexpr int q2_soldier_gun(roster::Fire fire, Q2Stance stance) {
  const int gun = fire == roster::Fire::pellets ? 1 : fire == roster::Fire::bolt ? 0 : 2;
  const int s = static_cast<int>(stance);
  return s < 2 ? 39 + 2 * gun + s : 83 + 3 * (s - 2) + gun;
}

// The gun kind `k` fires `fire` from: shot `n` of its loop, barrel `barrel` of those fired
// together, a soldier's by his `stance`.
constexpr Q2GunShot q2_gun_of(const roster::Kind& k, roster::Fire fire, int n, int barrel,
                              Q2Stance stance) {
  const auto finish = [&k](int at, int sends) {
    return Q2GunShot{at, k.flash != 0 ? k.flash : sends != 0 ? sends : at};
  };
  const std::string_view like = roster::looks_like(k);
  if (like.starts_with("monster_soldier")) return finish(q2_soldier_gun(fire, stance), 0);
  // The trooper's burst as it is thrown back: a place a round.
  if (like == "monster_infantry" && stance == Q2Stance::falling) return finish(27 + n % 12, 0);
  // The kind's own row, else its base kind's (a commander is a tank).
  const std::string_view base = like == "monster_tank_commander" ? "monster_tank" : like;
  for (const std::string_view name : {std::string_view(k.classname), base})
    for (const q2_muzzles::Gun& g : q2_muzzles::kGuns)
      if (g.classname == name && g.fire == fire)
        return finish(g.first + n % g.shots + barrel * g.aside, g.sends);
  return {0, k.flash};
}

}  // namespace ge::classic
