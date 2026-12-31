// RETURN TO CASTLE WOLFENSTEIN NUMBERS ITS EVENTS, ENTITY TYPES AND CONFIG TEXTS TWICE: once in the
// campaign, once in multiplayer, in nearly the same order. The rules that both games share say the
// campaign's number; these give multiplayer's, 0 for what multiplayer does not have.
//
// ge:summary Return to Castle Wolfenstein's numbers: a campaign event, type or text in multiplayer
// ge:keywords rtcw multiplayer event-numbers entity-type config-string renumber rtcw_mp_event
// ge:skill shooter classic
// ge:test tests/rtcw_numbers_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace ge::classic {

// From the number `first` on, multiplayer's is `by` more; a `by` of kRtcwNotThere: it has none.
struct RtcwRenumber {
  int32_t first, by;
};
inline constexpr int32_t kRtcwNotThere = -10000;

constexpr int32_t rtcw_renumbered(std::span<const RtcwRenumber> table, int32_t n) {
  int32_t by = 0;
  for (const RtcwRenumber& row : table) {
    if (n < row.first) break;
    by = row.by;
  }
  return by == kRtcwNotThere ? 0 : n + by;
}

inline constexpr auto kRtcwMpEvents = std::to_array<RtcwRenumber>({
    {0, 0},
    {37, 1},              // the weapons
    {45, kRtcwNotThere},  // the characters' own choices of weapon
    {47, -1},             // things used, grenades bouncing, sounds
    {70, 0},              // shots landing, pain, death
    {85, kRtcwNotThere},  // a thing destroyed by its script
    {86, -1},             // who fell to whom
    {87, 0},              // powers, gibs
    {93, -7},             // the running sound stopped
    {94, -1},             // taunts, smoke, sparks
    {105, 2},             // snow, breaking, effects, pages
    {139, kRtcwNotThere},
});

inline constexpr auto kRtcwMpTypes = std::to_array<RtcwRenumber>({
    {0, 0},
    {12, 3},              // breakables, coils, searchlights, alarm boxes, glows, models
    {21, kRtcwNotThere},  // leaking walls
    {22, 17},             // the mounted gun
    {23, kRtcwNotThere},  // the zombie's things
    {24, 0},              // the burning barrel
    {25, kRtcwNotThere},
    {26, -1},  // parts, fire columns, flame jets
    {30, 0},   // the fire trail
    {31, kRtcwNotThere},
    {32, -1},  // loose things, bats, scaled movers
    {37, kRtcwNotThere},
    {40, 0},  // events told at a place
});

inline constexpr auto kRtcwMpTexts = std::to_array<RtcwRenumber>({
    {0, 0},
    {16, 1},              // the map's description, the objectives
    {23, kRtcwNotThere},  // the mission's figures
    {24, 6},              // surfaces' swaps
    {25, kRtcwNotThere},  // the music to come
    {27, 4},              // items, the fade, the fog, the sky's scene
    {32, 32},             // models, sounds, players
    {672, -32},           // places' names, particles, spawn targets
    {880, -16},           // lights, pages, paths
});

constexpr int32_t rtcw_mp_event(int32_t n) { return rtcw_renumbered(kRtcwMpEvents, n); }
constexpr int32_t rtcw_mp_type(int32_t n) { return rtcw_renumbered(kRtcwMpTypes, n); }
constexpr int32_t rtcw_mp_text(int32_t n) { return rtcw_renumbered(kRtcwMpTexts, n); }

}  // namespace ge::classic
