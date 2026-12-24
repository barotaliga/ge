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
    {"e1m6", "touch item_key1\nwork t1\ntouch item_key2\nleave"},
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
    {"e1m1", "e1m1", 0, 0xefff8fc97482c62a},   {"e1m1", "e1m2", 0, 0xb05979e96dacf6c4},
    {"e1m1", "e1m3", 0, 0x8f25bd9d6de74d73},   {"e1m1", "e1m4", 0, 0xc8cacd51e6b17d18},
    {"e1m1", "e1m5", 0, 0x6bc0276ad76ea35b},   {"e1m1", "e1m6", 0, 0xcc1a9651b2213e30},
    {"e1m1", "e1m7", 0, 0x60006c7faaad4dd4},   {"e1m8", "e1m8", 0, 0x736fd85b5a2dec31},
    {"demo1", "demo1", 0, 0x8cc10f4ccd2808d5}, {"demo1", "demo2", 0, 0x6923a1ac1adee4c5},
    {"demo1", "demo3", 0, 0x5b1a96447af08153}, {"demo1", "demo2.2", 0, 0x185923904321fadf},
    {"demo1", "demo1", 1, 0xf9a0e26f4db89aae}, {"demo1", "demo2", 1, 0xa119001e48e635e6},
    {"demo1", "demo3", 1, 0x85b431baef860aeb}, {"demo1", "demo2.2", 1, 0x642f4b9049895206},
};

inline uint64_t solo_golden(std::string_view first, std::string_view map, int skill) {
  for (const SoloGolden& g : kSoloGoldens)
    if (g.first == first && g.map == map && g.skill == skill) return g.trail;
  return 0;
}

}  // namespace shooters_edge::labs
