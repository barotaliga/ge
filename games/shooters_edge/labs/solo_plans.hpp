// THE LEVELS' STEPS for the `campaign-play` lab, a table a game: what a level does not tell the
// player who plays it (kits/shooterbots/solo_plan.hpp has the words), and the trails its runs are
// held to. A level that is not here is played by `leave` alone.
//
// A golden is a run's trail hash (`SoloReport`). It moves with any change to the bot, the move, the
// weapons, the monsters or the rules: play the levels again, see that each still ends, write the
// new one. No pack is in the tree: a run with `--game` holds them, CI does not.
//
// ge:summary The campaign levels' steps and golden trails for the lab that plays them
// ge:keywords campaign-play solo plans steps golden trail e1m1 demo1
// ge:skill shooterbots labs
// ge:test tests/shooters_edge_solo_q1_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

namespace shooters_edge::labs {

struct SoloLevel {
  std::string_view map, steps;
};

inline constexpr SoloLevel kSoloLevels[] = {
    {"hall", "leave"},
    // The one who holds the passage shut only a blast puts down: the launcher first.
    {"e1m3", "touch weapon_grenadelauncher\nwork t12\ntouch item_key2\nleave"},
    {"e1m5", "touch item_key1\nwork t2\nleave"},
    {"e1m6", "slay t50\nleave"},
    // The bolt is loosed with both its poles up, three times, and each time they sink again.
    {"e1m7",
     "touch item_sigil\nrush\nwork t13\nwork t12\nwork t14\nstand 780 64 168 stay 3\n"
     "work t13\nwork t12\nwork t14\nstand 780 64 168 stay 3\nwork t13\nwork t12\nwork t14\n"
     "loud\nleave"},
    // The first way down leads to the lower of the next level's two ways in.
    {"demo2", "leave t9"},
    {"demo3", "work t108\ntouch key_blue_key\nleave"},
    // Come back to by the far side of it.
    {"demo2.2", "leave t86"},
};

inline std::string_view solo_steps(std::string_view map) {
  for (const SoloLevel& l : kSoloLevels)
    if (l.map == map) return l.steps;
  return "leave";
}

// The trail of a level played in the run that began on `first`: he comes with what he won before.
struct SoloGolden {
  std::string_view first, map;
  int skill;
  uint64_t trail;
};

inline constexpr SoloGolden kSoloGoldens[] = {
    {"e1m1", "e1m1", 0, 0x63d26cbb8d113b71},   {"e1m1", "e1m2", 0, 0xeb15156259743a68},
    {"e1m1", "e1m3", 0, 0xeea5f7b8e9e2fd9b},   {"e1m1", "e1m4", 0, 0x072c8e6e309cea91},
    {"e1m1", "e1m5", 0, 0x5e1766621b001948},   {"e1m1", "e1m6", 0, 0x68c7fa6577479171},
    {"e1m1", "e1m7", 0, 0x60006c7faaad4dd4},   {"e1m8", "e1m8", 0, 0x2a1c59ddfd8dbc2b},
    {"demo1", "demo1", 0, 0xa9b2f51c040d5d44}, {"demo1", "demo2", 0, 0xe793a99d6e57d14c},
    {"demo1", "demo3", 0, 0xa23920758939f9b5}, {"demo1", "demo2.2", 0, 0xcf9ce20ca864f54f},
    {"demo1", "demo1", 1, 0xf9ab46d721bf75ee}, {"demo1", "demo2", 1, 0xf920bde17862c854},
    {"demo1", "demo3", 1, 0xe09a1746bdc429ce}, {"demo1", "demo2.2", 1, 0x3aaa097b0f52b57c},
};

inline uint64_t solo_golden(std::string_view first, std::string_view map, int skill) {
  for (const SoloGolden& g : kSoloGoldens)
    if (g.first == first && g.map == map && g.skill == skill) return g.trail;
  return 0;
}

}  // namespace shooters_edge::labs
