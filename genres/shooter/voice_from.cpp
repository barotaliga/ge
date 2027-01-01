// Whose voice a player hears: the setting and the judgement (voice_from.hpp).
//
// ge:summary Whose voice a player hears in any shooter: the setting and the judgement
// ge:keywords voice-from cl_voice_from voice_let_in add_voice_from_cvar
// ge:skill shooter variables
// ge:test tests/shooter_voice_from_test.cpp
#include "shooter/voice_from.hpp"

namespace ge::shooter {

void add_voice_from_cvar(console::Cvars& cvars, VoiceFromSettings& s) {
  cvars.bind({.name = "cl_voice_from",
              .fallback = "0",
              .flags = console::kArchive,
              .help = "Whose voice you hear. Players you mute with ignore stay silent either way.",
              .kind = console::CvarKind::integer,
              .min = 0,
              .max = 3,
              .values = "0: everyone (the default); 1: your team; 2: your friends (sb_friends); "
                        "3: nobody",
              .related = "ignore voice_volume cl_voip sb_friends"},
             &s.from);
}

bool voice_let_in(const VoiceFromSettings& s, const VoiceTalker& t) {
  if (t.self) return true;
  if (t.muted) return false;
  switch (static_cast<VoiceFrom>(s.from)) {
    case VoiceFrom::team:
      return t.team_mate;
    case VoiceFrom::friends:
      return t.friendly;
    case VoiceFrom::nobody:
      return false;
    case VoiceFrom::all:
      break;
  }
  return true;
}

}  // namespace ge::shooter
