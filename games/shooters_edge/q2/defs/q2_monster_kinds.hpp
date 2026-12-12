// QUAKE II'S MONSTER ROSTER: every kind's numbers as data, read by q2_monsters.cpp. The
// numbers are the clean-room notes' (porting/shooters-edge/q2-monsters.md for the demo's
// roster, q2-monsters-full.md for the full game's); the timings between them are ours, built
// from the notes' frame counts at 0.1 s a frame.
//
// An attack is a wind-up, then shots on a loop (`every` s apart, `shots` of them a loop), then a
// recovery; at a loop's end it goes on with the chance `again` while it still has its mark. A kind
// has up to two blows (at even odds) and three ranged attacks (by `weight`).
//
// The rows are in q2_monster_kinds_base.hpp and q2_monster_kinds_packs.hpp, the row's shape in
// q2_monster_kind.hpp; this file joins them and finds a row by name.
//
// ge:summary Quake II's monster roster: every row joined, a row by class name, the ducks
// ge:keywords q2 monsters roster monster-kinds kind_named kind-lookup duck dodge cr_monsters remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include "shooters_edge/q2/defs/q2_built.hpp"

#include <array>
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "shooters_edge/q2/defs/q2_monster_kind.hpp"
#include "shooters_edge/q2/defs/q2_monster_kinds_base.hpp"
#include "shooters_edge/q2/defs/q2_monster_kinds_packs.hpp"

namespace ge::classic::roster {

// Every row in one table, the base game's first: a row's index is its kind (a monster keeps it).
template <size_t A, size_t B>
constexpr std::array<Kind, A + B> join_kinds(const Kind (&a)[A], const Kind (&b)[B]) {
  std::array<Kind, A + B> out{};
  for (size_t i = 0; i < A; i++) out[i] = a[i];
  for (size_t i = 0; i < B; i++) out[A + i] = b[i];
  return out;
}

inline constexpr auto kKinds = join_kinds(kBaseKinds, kPackKinds);
inline constexpr int kKindCount = int(sizeof(kKinds) / sizeof(kKinds[0]));

// The roster's row of `classname` under `pack` by a scan of every row (`kind_named`).
constexpr int kind_named_scan(std::string_view classname, Q2Pack pack) {
  if (pack != Q2Pack::base)
    for (int k = 0; k < kKindCount; k++)
      if (kKinds[k].pack == pack && kKinds[k].classname != nullptr &&
          classname == kKinds[k].classname)
        return k;
  for (int k = 0; k < kKindCount; k++)
    if (kKinds[k].pack == Q2Pack::base && kKinds[k].classname != nullptr &&
        classname == kKinds[k].classname)
      return k;
  return -1;
}

// `kind_named_scan` answered from a table built once per pack: the server asks it of every
// entity's class name many times a frame, and the scan's string compares cost a fifth of a
// campaign's frame (docs/perf.md § Quake II's class names).
inline int kind_named_lookup(std::string_view classname, Q2Pack pack) {
  using Rows = std::vector<std::pair<std::string_view, int>>;
  static const auto kTables = [] {
    std::array<Rows, 3> rows;
    for (size_t p = 0; p < rows.size(); p++)
      for (int k = 0; k < kKindCount; k++)
        if (kKinds[k].classname != nullptr)
          rows[p].emplace_back(kKinds[k].classname,
                               kind_named_scan(kKinds[k].classname, static_cast<Q2Pack>(p)));
    return std::array<NameTable<int>, 3>{NameTable<int>(rows[0], -1), NameTable<int>(rows[1], -1),
                                         NameTable<int>(rows[2], -1)};
  }();
  return kTables[static_cast<size_t>(pack)](classname);
}

// The roster's row of `classname` under `pack`: the pack's own row first (one that replaces a base
// monster), then the base game's; -1 when there is none.
constexpr int kind_named(std::string_view classname, Q2Pack pack) {
  if (std::is_constant_evaluated()) return kind_named_scan(classname, pack);
  return kind_named_lookup(classname, pack);
}

// ---- Dodging: each kind's duck as data (q2_monsters.cpp's ducking) ----

// A kind's duck: its model's first frame of it (measured from the frame names), its frames, the
// one the box goes down on, the one held low until the hold's end, the one it comes up on, and
// each frame's walk along its facing (times `scale`, walked once a frame, not while held).
struct Duck {
  const char* classname;
  int16_t first;
  int16_t frames, down, held, up;
  float scale;
  int8_t steps[16];
};

constexpr Duck kDucks[] = {
    {"monster_soldier_light", 45, 5, 0, 1, 3, 1.2f, {5, -1, 1, 0, 5}},
    {"monster_soldier", 45, 5, 0, 1, 3, 1.2f, {5, -1, 1, 0, 5}},
    {"monster_soldier_ss", 45, 5, 0, 1, 3, 1.2f, {5, -1, 1, 0, 5}},
    {"monster_infantry", 120, 5, 0, 1, 3, 1, {-2, -5, 3, 4, 0}},
    {"monster_gunner", 201, 8, 0, 2, 6, 1.15f, {1, 1, 1, 0, -1, -1, 0, -1}},
    {"monster_medic",
     131,
     16,
     2,
     3,
     6,
     1,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
    {"monster_brain", 146, 8, 1, 2, 4, 1, {0, -2, 17, -3, -1, -5, -6, -6}},
    {"monster_chick", 83, 7, 0, 2, 4, 1, {0, 1, 4, -4, -5, 3, 1}},
};
// The soldiers' duck that shoots: down and a shot on its third frame, round again from its sixth
// while 0.4 s still falls inside the hold, up on its seventh; turning to the enemy all through.
constexpr Duck kDuckShoot{"", 30, 9, 2, -1, 6, 1.2f, {}};
constexpr int kDuckShootLoop = 5;

}  // namespace ge::classic::roster
