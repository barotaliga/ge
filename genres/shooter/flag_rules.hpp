// CAPTURE THE FLAG'S RULES AS ANY SHOOTER READS THEM: what touching a flag does, what each deed is
// worth, how long a deed is remembered and which one bonus a kill earns. A game brings its own
// numbers (`FlagPoints`, `FlagReach`), its flags, its players and its words; two games never write
// these decisions twice.
//
// - **A touch** (`flag_touch`): the other side's flag is taken wherever it lies; one's own lying
//   dropped goes home; one's own at its base is a capture for whoever carries the other side's, and
//   nothing for anybody else.
// - **A kill** (`flag_kill`) earns at most one bonus, the first that fits: the other side's carrier
//   killed; someone who hurt a carrier of ours lately; a kill near our own flag at its base; a
//   kill near our own carrier (not by the carrier).
// - **What is remembered** (`flag_recent`): times are the game's clock in milliseconds, and a time
//   of 0 or less is never.
//
// ge:summary Capture the flag's shared rules: a flag touched, the kill bonuses, points, assists
// ge:keywords capture-the-flag ctf flag-rules flag-touch flag-kill frag-bonus assist team-points
// ge:keywords carrier-killed carrier-avenged base-defense carrier-defense grudge
// ge:skill shooter
// ge:test tests/shooter_flag_rules_test.cpp
#pragma once

#include <cstdint>

namespace ge::shooter {

// What each deed is worth to the player who did it.
struct FlagPoints {
  int32_t capture = 0;
  int32_t flag_brought_back = 0;  // his own side's flag, touched where it was dropped
  int32_t carrier_killed = 0;
  int32_t carrier_avenged = 0;  // killed someone who had hurt his side's carrier
  int32_t base_held = 0;        // killed someone near his own flag at its base
  int32_t carrier_guarded = 0;  // killed someone near his side's carrier
  int32_t assist_by_return = 0, assist_by_kill = 0;
  int32_t mates = 0;  // everyone else of the capturing side
  int32_t taking = 0;
};

// How long a deed is remembered: a hurt carrier's grudge, and help before a capture.
inline constexpr double kFlagGrudgeMs = 8000, kFlagAssistMs = 10000;

// Whether something done at `at` still counts at `now`.
constexpr bool flag_recent(double at, double now, double lasts) {
  return at > 0 && now - at < lasts;
}

enum class FlagTouch : uint8_t { nothing, take, bring_back, capture };

// A player touches a flag: `own` his side's, `dropped` away from its base, `carrying` the other
// side's flag in his hands.
constexpr FlagTouch flag_touch(bool own, bool dropped, bool carrying) {
  if (!own) return FlagTouch::take;
  if (dropped) return FlagTouch::bring_back;
  return carrying ? FlagTouch::capture : FlagTouch::nothing;
}

// What a kill of the other side's player may earn. The last two are asked of the game only when the
// first two do not hold, because they cost sight lines.
enum class FlagKill : uint8_t {
  none,
  carrier_killed,
  carrier_avenged,
  base_held,
  carrier_guarded,
};

template <class NearFlag, class NearCarrier>
constexpr FlagKill flag_kill(bool carried, bool owed, NearFlag&& near_flag,
                             NearCarrier&& near_carrier) {
  if (carried) return FlagKill::carrier_killed;
  if (owed) return FlagKill::carrier_avenged;
  if (near_flag()) return FlagKill::base_held;
  if (near_carrier()) return FlagKill::carrier_guarded;
  return FlagKill::none;
}

// A mate's help before a capture: what he did lately, both kept apart so a game says how they add.
struct FlagHelp {
  bool returned = false, killed_carrier = false;
};
constexpr FlagHelp flag_help(double returned_at, double killed_at, double now) {
  return {flag_recent(returned_at, now, kFlagAssistMs), flag_recent(killed_at, now, kFlagAssistMs)};
}

}  // namespace ge::shooter
