// A CHARACTER MADE READY TO JOIN A LEVEL: what an `ai_*` entity becomes when its character is
// set up, before the AI thinks.
//
// - **Attributes** start from the character's row (`rtcw_cast_table.hpp`), then the entity's
//   `aiattributes` key sets some by name, then the cast's `attributes` block in the level's `.ai`
//   file sets some again: the block wins. Names match in any case; a word that is no attribute's
//   name is passed over by itself, and a lone `}` ends the list.
// - **Health** is the entity's `health` key when it is not zero, else the starting health the
//   attributes end with.
// - **Side**: the `aiteam` key when the entity has one and it is not negative, else the row's. Only
// the allies and the
//   neutral can be used by the player.
// - **Skin**: the `skin` key, or the row's skin when it is empty; the head is the `head` key, or
//   "default".
// - **Weapons**: the row's, each with 999 rounds, except the stick grenade, which comes with 6.
// - **Marks**: the row's, with corpse sharing on unless the cast's block has a
//   `friendlysightcorpse` event; the cast named "deathshead" (any case) is also flame-proof.
// - **Spawn flags**: 1 (trigger spawn) keeps it out of the level until a script alerts it, with no
//   spawn event; 2 (no revive) marks it to stay dead.
// - **Move**: crouching moves at crouch speed over run speed, the ground's friction is run speed
//   over 300, and its box is its row's (`rtcw_cast_box`), its crouching top the row's.
//
// ge:summary Return to Castle Wolfenstein's character set up from its entity,
// ge:summary its row and its level script
// ge:keywords rtcw cast-setup ai-character aiattributes attributes-block aiteam starting-health
// ge:keywords trigger-spawn no-revive corpse-sharing crouch-speed-scale friction rtcw_cast_setup
// ge:skill shooter
// ge:test tests/rtcw_cast_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::server {

using ge::classic::RtcwCastAttributes;
using ge::classic::RtcwCastCharacter;

struct RtcwCastWeapon {
  ge::classic::RtcwWeapon weapon;
  int32_t ammo;
};

inline constexpr int32_t kRtcwCastTriggerSpawn = 1;  // spawn flags
inline constexpr int32_t kRtcwCastNoRevive = 2;

struct RtcwCastSetup {
  RtcwCastCharacter character = RtcwCastCharacter::kNone;
  RtcwCastAttributes attributes{};
  int32_t team = 0;  // a RtcwCastTeam, or any number the level's key gave
  std::string skin, head;
  std::vector<RtcwCastWeapon> weapons;
  int32_t health = 0;
  uint32_t flags = 0;
  ge::classic::RtcwCastState state = ge::classic::RtcwCastState::kRelaxed;
  bool inactive = false;  // waits for a script to alert it; no spawn event until then
  bool no_revive = false;
  bool usable = false;      // the player can use it (allies, neutral)
  bool quiet_feet = false;  // no footstep sounds
  float crouch_scale = 0, friction = 0;
  float mins[3] = {}, maxs[3] = {};
  float crouch_z = 0;
};

// Sets the attributes the text names (the `aiattributes` key's rule, above).
void rtcw_cast_apply_attributes(std::string_view text, RtcwCastAttributes& attributes);

// The character an `ai_*` entity sets up, with the cast's block of the level's `.ai` file (null
// when it has none). A class that is no character's gives a setup of character none.
RtcwCastSetup rtcw_cast_setup(const RtcwSpEntity& entity, const RtcwScriptBlock* block);

}  // namespace shooters_edge::server
