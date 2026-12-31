// CLASSIC REMIX'S VOICE AND AWARDS AS QUAKE III ARENA SAYS THEM (`cr_announcer q3`, `cr_awards
// q3`): the voice's memory of the frame before and the awards' judge, by Quake III Arena's own
// rules (games/q3/defs/q3_voice.hpp, q3_awards.hpp), and the medals shown. Built only with Quake
// III Arena; the window reaches them through `VoiceSpeaker` (remix_voice.hpp), which holds none in
// a build without.
//
// ge:summary Classic remix's voice and awards by Quake III Arena's rules, built only with it
// ge:keywords cr_announcer cr_awards remix-voice remix_voice_frame remix_awards_frame voice-parts
// ge:keywords award-judge medals
// ge:skill shooter audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
#pragma once

#include <type_traits>
#include <vector>

#include "shooters_edge/client/remix/remix_hurt.hpp"
#include "shooters_edge/client/remix/remix_medals.hpp"
#include "shooters_edge/client/remix/remix_voice.hpp"
#include "shooters_edge/games/q3/defs/q3_awards.hpp"
#include "shooters_edge/games/q3/defs/q3_voice.hpp"

namespace shooters_edge::client {

static_assert(kVoiceAwards == ge::classic::kQ3Awards,
              "VoiceAwards holds Quake III Arena's awards, one a kind");
static_assert(std::is_same_v<VoiceAwards, ge::classic::Q3AwardCounts>);

// The awards as the player earns them, judged from their own numbers frame by frame by Quake III
// Arena's rules (games/q3/defs/q3_awards.hpp): a frag is a kill (excellent within three seconds of
// the last, humiliation with a close-combat weapon in hand); a round of the precise weapon spent is
// a shot, a hit when the hits rose in the same frame (impressive at two in a row).
struct RemixAwards {
  ge::classic::Q3AwardJudge judge;
  ge::classic::Q3AwardCounts counts = {};
  VoiceStanding before;
  bool heard = false;
};

// `now.awards` set to the awards earned up to `now`; a new level, or a frame out of a match,
// starts afresh.
void remix_awards_frame(RemixAwards& a, VoiceStanding& now);

// The voice as it last heard.
struct RemixVoice {
  VoiceStanding before;
  bool heard = false;  // `before` holds a frame of this level
  ge::classic::Q3VoiceSaid said;
  ge::classic::Q3CountDown count_down;
  ge::classic::Q3Line<ge::classic::Q3Word> line;
};

// The words to say this frame for `now`, added to `out`; `awards` whether the awards speak
// (`cr_awards` names Quake III Arena's). A frame out of a match, a new level or the first frame
// heard says nothing and starts the voice afresh.
void remix_voice_frame(RemixVoice& v, const VoiceStanding& now, bool awards,
                       std::vector<ge::classic::Q3Word>& out);

// What `VoiceSpeaker` holds: the voice, the awards and the medals on show, the blood on the view
// and the hit beep's count (remix_hurt.hpp).
struct VoiceParts {
  RemixVoice voice;
  RemixAwards awards;
  RemixMedals medals;
  RemixHurt hurt;
  RemixHits hits;
};

}  // namespace shooters_edge::client
