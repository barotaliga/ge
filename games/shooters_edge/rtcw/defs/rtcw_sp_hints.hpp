// WHAT THE PLAYER LOOKS AT in Return to Castle Wolfenstein's single player: the numbers a player
// state's `cursor_hint` carries, by which the client picks the icon under the crosshair, and the
// words a map's `cursorhint` key says them by. `cursor_hint_value` goes with some: what a thing
// has left before it breaks, or how far an exit is.
//
// ge:summary Return to Castle Wolfenstein's cursor hints: the numbers sent and the maps' words
// ge:keywords rtcw cursor-hint cursorhint icon crosshair exit door knife ladder rtcw_sp_hint_named
// ge:skill classic shooter
// ge:test tests/rtcw_game_hints_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

namespace ge::classic {

enum class RtcwHint : uint8_t {
  kNone = 0,
  kForcedNone,
  kPlayer,
  kActivate,
  kNoActivate,
  kDoor,
  kSwingingDoor,
  kLockedDoor,
  kLockedSwingingDoor,
  kMountedGun,
  kBreakable,
  kBreakableBig,
  kChair,
  kAlarm,
  kHealth,
  kTreasure,
  kKnife,
  kLadder,
  kButton,
  kWater,
  kCaution,
  kDanger,
  kSecret,
  kQuestion,
  kExclamation,
  kClipboard,
  kWeapon,
  kAmmo,
  kArmor,
  kPowerup,
  kHoldable,
  kInventory,
  kScenery,
  kExit,
  kNoExit,
  kExitFar,
  kNoExitFar,
  kFriend,
  kNeutral,
  kEnemy,
  kUnknown,
  kBuild,
  kBadUser,  // a use area that names nothing
  // A match's alone (defs/rtcw_mp_hints.hpp).
  kDisarm,
  kRevive,
  kDynamite,
  kDynamiteOnly,  // it breaks, but by nothing else
};

// The hint a map's word names (any case); none for a word that is no hint's.
RtcwHint rtcw_sp_hint_named(std::string_view word);

}  // namespace ge::classic
