// WHOSE VOICE IS HEARD: each choice lets in its own group and no more, a muted player is silent
// under every one, and the player's own voice sent back to him is heard under every one.
//
// ge:summary Tests: whose voice a player hears in any shooter, by the choice and by muting
// ge:keywords test voice-from cl_voice_from voice_let_in
// ge:skill shooter testing
#include "check.hpp"
#include "console/cvar.hpp"
#include "shooter/voice_from.hpp"

namespace sh = ge::shooter;

TEST(each_choice_lets_in_its_group) {
  ge::console::Cvars cvars;
  sh::VoiceFromSettings s;
  sh::add_voice_from_cvar(cvars, s);
  const sh::VoiceTalker stranger{}, mate{.team_mate = true}, pal{.friendly = true};
  const auto heard = [&](const char* choice) {
    cvars.set("cl_voice_from", choice, ge::console::Source::local);
    return (sh::voice_let_in(s, stranger) ? 1 : 0) + (sh::voice_let_in(s, mate) ? 2 : 0) +
           (sh::voice_let_in(s, pal) ? 4 : 0);
  };
  CHECK(heard("0") == 7);
  CHECK(heard("1") == 2);
  CHECK(heard("2") == 4);
  CHECK(heard("3") == 0);
}

TEST(a_muted_player_stays_muted_and_your_own_voice_is_heard) {
  const sh::VoiceTalker muted{.muted = true, .team_mate = true, .friendly = true};
  const sh::VoiceTalker self{.self = true};
  for (int from = 0; from <= 3; ++from) {
    CHECK(!sh::voice_let_in({from}, muted));
    CHECK(sh::voice_let_in({from}, self));
  }
}
