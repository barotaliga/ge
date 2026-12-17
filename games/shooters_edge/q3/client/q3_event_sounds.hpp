// QUAKE III ARENA'S EVENTS AS SOUNDS: what a client plays when the server's frame carries an
// event on an entity or on the player's own state. The server names only the sounds a map brings
// (its sound list); every other sound of the game is the client's to choose by the event: a step,
// a jump, a weapon fired, a thing picked up, a blast.
//
// A CUE is a file under the game's sound folder, the channel it takes on its entity (a new sound
// on a channel cuts the one before it; `any` cuts nothing), and where it is heard from:
//
// - the entity that carries the event (most);
// - the place the event happened, tied to no entity (a jump pad's launch);
// - the listener's own head, at full strength wherever it happened (an item everyone hears).
//
// A name that begins with `*` is the VOICE of the player it happens to (`*jump1.wav`): the file
// of that name in the player's figure's folder, `q3_voice_file`.
//
// Where the game picks one of several files by chance, the pick here is `roll`: the caller folds
// it from the frame's time and the entity, so a recording played twice sounds the same twice.
//
// A HUM is a sound that goes round for as long as its cause lasts: a weapon held (the railgun's
// charge), a weapon firing (the lightning gun's arc), a missile in flight (a rocket's roar). The
// server names none of them: `q3_weapon_hum` and `q3_missile_hum` give the file, `q3_hums` every
// one, for a level's sound list.
//
// NOT HERE: the sounds a map names (the general and the global sound, the reader starts those by
// the list) and the announcer.
//
// ge:summary Quake III Arena's events as sound cues: file, channel and where it is heard from
// ge:keywords q3 event-sounds cues footsteps weapon-fire item-pickup impact voice pain
// ge:keywords q3_event_cues q3_voice_file q3_pain_voice sound-channel
// ge:keywords q3_weapon_hum q3_missile_hum q3_hums q3_voice_stand_in q3_figure_step q3_step_file
// ge:keywords q3_flight_hum flight-hum
// ge:keywords step-kind hum loop weapon-hum missile-hum
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_event_sounds_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"

namespace shooters_edge::client {

// The channels an entity's sounds take (the numbers the window's sound keeps them by).
inline constexpr int kQ3ChanAny = 0, kQ3ChanWeapon = 1, kQ3ChanVoice = 2, kQ3ChanItem = 3,
                     kQ3ChanBody = 4;

enum class Q3CueFrom : uint8_t { entity, place, listener };

struct Q3SoundCue {
  std::string name;  // under the sound folder; `*...`: the player's own voice
  int channel = kQ3ChanAny;
  Q3CueFrom from = Q3CueFrom::entity;
  // The announcer's: how long the word holds the line before the next may start (0: it waits
  // for nothing and holds nothing).
  int32_t hold_ms = 0;
};

// A rail's trail that ended on no wall carries this in its event's number.
inline constexpr int32_t kQ3NoWall = 255;

// One event as the frame gave it.
struct Q3SoundAsk {
  int32_t event = 0;   // the event's number, its sequence bits taken off
  int32_t parm = 0;    // the event's own number: an item's row, the health left, a holdable
  int32_t weapon = 0;  // the weapon the entity holds, or the one a shot came from
  bool quad = false;   // the entity carries quad damage
  // The entity was already firing a held beam a frame ago: the lightning gun's shot and quad sound
  // start only on the first press (its arc hums on while it is held).
  bool held_beam = false;
  uint32_t roll = 0;  // the chance, the same for the same moment
  // Another game's weapon fired from the slot (the server's `sv_wear`): its own fire and its
  // missile's blast or hit are heard in the slot's place; null: the slot's own.
  const profiles::WeaponRow* worn = nullptr;
};

// The cues of `ask`, added to `out` in the order they start; none for an event that is silent
// (or drawn, not heard).
void q3_event_cues(const Q3SoundAsk& ask, std::vector<Q3SoundCue>& out);

// The voice a player gives when hurt down to `health`.
std::string_view q3_pain_voice(int health);

// A voice cue's file for a player of `figure` ("visor", or "visor/blue": the part before the
// stroke; none: the game's first figure).
std::string q3_voice_file(std::string_view figure, std::string_view cue);

// The first figure's copy of a voice file, for a figure that ships none of its own: "" when
// `file` is no figure's voice or is the first figure's already.
std::string q3_voice_stand_in(std::string_view file);

// A STEP is the figure's own kind of step (boots, flesh, a machine's): its cue is the voice
// name `*+step<n>.wav`, so the file asked for is `player/<figure>/+step<n>.wav`, which no pack
// holds. `q3_figure_step` knows such a name and gives the figure; `q3_step_file` the file under
// the steps' folder for the figure's kind and the same number.
struct Q3FigureStep {
  std::string_view figure;  // a part of the file name given: lives as long as it does
  char number = '1';
};
bool q3_figure_step(std::string_view file, Q3FigureStep& out);
std::string q3_step_file(ge::classic::Q3Footsteps kind, char number);

// The file that goes round on whoever holds `weapon`, `firing` it or not; none for a weapon that
// is silent then.
std::string_view q3_weapon_hum(int32_t weapon, bool firing);

// The file that goes round on a missile `weapon` shot; none for one that flies silent.
std::string_view q3_missile_hum(int32_t weapon);

// The file that goes round on whoever flies (the flight power), in place of any other hum.
std::string_view q3_flight_hum();
// A chaingun's barrel winding down once its holder lets go of the trigger.
std::string_view q3_wind_down();

// Every hum's file, each once.
std::span<const std::string_view> q3_hums();

// A sound the drawn effects started (a piece of a body striking for the first time): its file
// and where. The effects are drawn after the frame they show was read, so the next frame read on
// this thread takes them into its sounds (`q3_take_effect_sounds`); only the last few are kept.
struct Q3EffectSound {
  const char* name = nullptr;  // static text
  ge::shooter::Vec3f at{};
};
void q3_effect_sound(const Q3EffectSound& sound);
std::vector<Q3EffectSound> q3_take_effect_sounds();

}  // namespace shooters_edge::client
