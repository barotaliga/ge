// WHAT A CLIENT OF RETURN TO CASTLE WOLFENSTEIN HEARS AND FEELS OF AN EVENT: an entity's state (or
// the player's own) carries an event's number, and the client chooses the sounds: a step, a shot,
// a reload, a thing picked up, a blast, a cry. The same event may shake the view.
//
//   RtcwHeard heard;
//   rtcw_event_heard({.event = e, .parm = p, .weapon = w, .roll = roll}, heard);
//   for (const RtcwCue& c : heard.cues) ...              // a file, a voice or a named sound
//   for (const RtcwCueShake& s : heard.shakes) ...       // rtcw_eye_shake at the event's place
//
// **A cue's name** is a file (`sound/...wav`), a voice of whoever it happens to (`*jump1.wav`:
// `rtcw_voice_file` gives the file by the figure's folder, `rtcw_voice_stand_in` the one played
// when the figure has none), or a named sound (rtcw_sound_scripts.hpp). It is heard from the
// entity, from the event's place, from the listener's own head, or from one of two places made up
// on the way to the event: a FAR shot's echo is put a little ahead of the listener toward the gun,
// and another's wound three times as far off as it is, so that it is quiet.
//
// **Steps** go by the ground and by who walks: the great soldiers, the Elite Guard, the lopers and
// the undead have their own on some grounds, Helga a named sound, everyone else the kind their
// figure's file names. A heavy one shakes the view. No step sounds twice running (`RtcwStepTurn`).
//
// **By chance**: a bullet in a wall whines away three times in 32; near by (or through a scope) the
// surface is heard instead. The chance is `roll`, folded by the caller from the time and the
// entity, so a recording played twice sounds the same twice.
//
// The named and the global sound events (`parm` a row of the server's list) are the caller's: it
// has the list (`rtcw_sound_is_file` says which kind a row is).
//
// ge:summary Return to Castle Wolfenstein's events as sound cues and shakes of the view
// ge:keywords rtcw rtcw_event_sounds event-sounds cues footsteps weapon-fire reload echo impact
// ge:keywords ricochet blast voice pain item-pickup sound-channel camera-shake grenade-bounce
// ge:keywords rtcw_event_heard rtcw_wall_heard rtcw_voice_file rtcw_weapon_sounds
// ge:skill audio classic shooter
// ge:test tests/rtcw_event_sounds_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

namespace shooters_edge::client {

enum class RtcwCueFrom : uint8_t {
  kEntity,
  kPlace,   // the event's, tied to no entity
  kEars,    // the listener's head
  kToward,  // 64 units from the eye toward the entity
  kThrice,  // on the way from the listener to the entity, three times as far
};

struct RtcwCue {
  std::string name;
  RtcwChannel channel = RtcwChannel::kAuto;
  RtcwCueFrom from = RtcwCueFrom::kEntity;
  bool cuts = true;   // it ends what its channel plays (an echo doesn't)
  float ahead = 64;   // how far from the ears kToward puts it
  bool worn = false;  // out of the packs of the game whose weapon is worn
  float after_s = 0;  // it starts so long after the event
};

struct RtcwCueShake {
  float strength = 0;
  int32_t for_ms = 0;
  float radius = 0;
  bool blast = false;  // of an explosion that v_jolt makes felt in its place
};

struct RtcwHeard {
  std::vector<RtcwCue> cues;  // in the order they start
  std::vector<RtcwCueShake> shakes;
};

// The events that only a match has, past every number of the campaign's.
enum RtcwMatchEvent : int32_t {  // NOLINT(performance-enum-size): compared with the state's 32 bits
  kRtcwMatchOnly = 1000,
  kRtcwMatchGunMended = kRtcwMatchOnly + 37,
  kRtcwMatchToldOne = kRtcwMatchOnly + 69,  // a sound for one player's ears
  kRtcwMatchGunFlesh = kRtcwMatchOnly + 141,
  kRtcwMatchGunWall = kRtcwMatchOnly + 142,
};

struct RtcwSoundAsk {
  int32_t event = 0;  // the campaign's number or a RtcwMatchEvent, the sequence bits taken off
  int32_t parm = 0;
  int32_t weapon = 0;  // the entity's, or a missile's
  ge::classic::RtcwCastCharacter who = ge::classic::RtcwCastCharacter::kNone;
  ge::classic::RtcwFootsteps steps = ge::classic::RtcwFootsteps::kNormal;
  uint8_t step = 0;             // which of the four, RtcwStepTurn's
  bool own = false;             // the entity is the player who sees
  bool quad = false;            // it carries quad damage
  bool mounted = false;         // it holds a mounted gun
  bool scripted_gun = false;    // the player's mounted gun makes its own sounds (`gun_fx`)
  bool already_firing = false;  // a flamethrower that burned a frame ago
  bool low_throw = false;       // a grenade rolled, not thrown
  bool hisses = false;          // a worn beam that is due to be heard again
  // Another game's weapon worn over `weapon` (rtcw_worn_looks.hpp); null: none.
  const RtcwWornLook* worn = nullptr;
  std::string_view picked = {};  // what another game's item says as it is taken; empty: this game's
  bool match = false;            // multiplayer: its items and its own sounds
  float distance = 0;            // from the eye
  uint32_t roll = 0;
};

// Which of a step's four recordings is next. One for the steps, one for the splashes; both turn
// after every event, a step or not.
struct RtcwStepTurn {
  uint8_t at = 0;
  void turn(uint32_t roll);
};

void rtcw_event_heard(const RtcwSoundAsk& ask, RtcwHeard& out);

// A bullet of `weapon` in a wall: `surface` the surface's flags, `sparks` that it strikes some
// (metal always, else one in ten, a mounted gun's always), `into_water` that it only splashes.
struct RtcwWallHit {
  int32_t weapon = 0;
  int32_t surface = 0;
  float distance = 0;  // from the eye
  bool sparks = false;
  bool into_water = false;
  uint32_t roll = 0;
  const RtcwWornLook* worn = nullptr;  // another game's weapon that sent it
};
void rtcw_wall_heard(const RtcwWallHit& hit, RtcwHeard& out);

struct RtcwWeaponSounds {
  int32_t weapon = 0;             // or a tool (RtcwHeldTool)
  std::string_view fire[2] = {};  // one of them by chance
  std::string_view echo = {};
  std::string_view last = {};  // the clip's last round
  std::string_view reload = {};
  std::string_view overheat = {};
  std::string_view chosen = {};  // when it takes the place of its other half; else the usual
  std::string_view flight = {};  // of its missile, over again
};
// The weapon's row; all empty for one that makes none of these.
const RtcwWeaponSounds& rtcw_weapon_sounds(int32_t weapon);
// The echo of its shots from afar, a match's own where it has one.
std::string_view rtcw_weapon_echo(int32_t weapon, bool match);

inline constexpr std::string_view kRtcwSwitchSound = "sound/weapons/change.wav",
                                  kRtcwSpinUpSound = "sound/weapons/venom/venomsu1.wav",
                                  kRtcwSpinDownSound = "sound/weapons/venom/venomsd1.wav",
                                  kRtcwNoAmmoSound = "sound/weapons/noammo.wav",
                                  kRtcwPowerEndsSound = "sound/items/wearoff.wav",
                                  kRtcwDynamiteTicks = "sound/multiplayer/dynamite_01.wav",
                                  kRtcwTalkSound = "sound/player/talk.wav";

// The tick of a grenade held with its pin out, as its time left passes from `before_ms` to
// `now_ms`: one at each whole second from three down; empty when none is due.
std::string_view rtcw_grenade_tick(int32_t before_ms, int32_t now_ms);

// The cry of a player hurt down to `health` (the caller lets half a second pass between two).
std::string_view rtcw_pain_voice(int32_t health);
// `*x.wav` in the folder of the figure `model`, and in the folder every figure falls back on.
std::string rtcw_voice_file(std::string_view model, std::string_view cue);
std::string rtcw_voice_stand_in(std::string_view cue);

}  // namespace shooters_edge::client
