// WHOSE VOICE THE PLAYER HEARS, FOR ANY SHOOTER: one choice of a group over the single players he
// muted. It is the listener's own, judged on his machine for every voice that reaches him, so it
// works on any server and from the next voice on.
//
// - `cl_voice_from`: 0 everyone (the default), 1 his team, 2 his friends, 3 nobody.
// - `voice_let_in`: a muted player is never heard, whatever the choice; his own voice sent back to
//   him (a server's echo, to try a microphone) always is. Watching the match, his team is the
//   others who watch; with no teams at all, team means nobody.
//
// What a team is, who is muted and who is a friend are the game's to say (`VoiceTalker`).
//
// ge:summary Whose voice a player hears in any shooter: everyone, his team, his friends or nobody
// ge:keywords voice-from cl_voice_from voice_let_in mute-enemies mute-everyone friends-only
// ge:keywords voice-chat listener add_voice_from_cvar
// ge:skill shooter variables
// ge:test tests/shooter_voice_from_test.cpp
#pragma once

#include <cstdint>

#include "console/cvar.hpp"

namespace ge::shooter {

enum class VoiceFrom : uint8_t { all, team, friends, nobody };

struct VoiceFromSettings {
  int from = 0;  // cl_voice_from, a VoiceFrom
};

// `cl_voice_from` over `s`, which must outlive `cvars`.
void add_voice_from_cvar(console::Cvars& cvars, VoiceFromSettings& s);

// One player who speaks, as the one who listens knows him.
struct VoiceTalker {
  bool self = false;       // the listener's own voice
  bool muted = false;      // the listener muted him
  bool team_mate = false;  // on his team (watching: another who watches)
  bool friendly = false;   // one of his friends
};

bool voice_let_in(const VoiceFromSettings& s, const VoiceTalker& t);

}  // namespace ge::shooter
