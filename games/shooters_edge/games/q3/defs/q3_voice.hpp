// QUAKE III ARENA'S ANNOUNCER AS WORDS AND RULES: which word the voice says about a player's own
// game, and when, from nothing but how the player stood a frame ago and stands now. No sound is
// played here and no game's state is read: Quake III Arena's own client
// (games/q3/client/q3_announcer.hpp) fills the ask from its player's lasting numbers, and classic
// remix's voice (`cr_announcer`, client/remix/remix_voice.hpp) fills it from any game's scores, so
// every game that wears the voice hears it say the same words at the same moments.
//
// - **An award**: each count that changed says its word (a capture, impressive, excellent,
//   humiliation, defence, assist).
// - **A word the server flips a bit for** (a pickup denied, a humiliation, a lucky kill): the first
//   bit that flipped, alone.
// - **The flag taken**, in a team game.
// - **The lead** taken, tied or lost in a game of no teams, when no award spoke and no warm-up
// runs.
// - **The time left** (five minutes, one, sudden death) and **the frags left** (three, two, one):
//   each said once a level, kept in `Q3VoiceSaid`.
//
// A match that is ending says nothing. `q3_count_down_words` is the match about to begin, told by
// the server's word for when: "prepare" as a count down is set, "three", "two", "one" as its last
// seconds start, "fight" as it ends.
//
// A TEAM CALL is what the server calls out to every player at once (a flag captured, returned or
// taken, a team that scored, took the lead or drew level): `q3_team_call_words` says it to one
// listener by their side. A capture or a return is "your team" or "the opponent"; a flag taken is
// "the enemy has your flag" or "your team has the enemy flag", said to neither the one who took it
// nor anyone off the two teams; the flag's own words only in a game of capture the flag. Each
// call holds the line three quarters of a second, as the lead does. Team Arena's Overload tells a
// side its obelisk is under attack; its kamikaze gone off anywhere is a far blast, heard at once.
//
// ONE WORD AT A TIME. An award holds the line three seconds (its medal's time on the screen), a
// word about the lead or the frags left three quarters of a second; the rest wait for nothing.
// `q3_line_speak` keeps the line: a word that holds starts when the line is free, the others at
// once.
//
// ge:summary Quake III Arena's announcer as words and rules: awards, the lead, time and frags left
// ge:keywords q3 announcer voice q3_voice award impressive excellent humiliation defend assist
// ge:keywords lead-change frag-limit time-limit sudden-death count-down prepare fight
// ge:keywords announcer-line q3_line_speak cr_announcer cr_awards remix-voice
// ge:keywords team-call q3_team_call_words flag-captured flag-returned flag-taken red-scores
// ge:keywords blue-leads teams-tied
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_announcer_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::classic {

// The awards, in the order their words are said when two change at once.
enum class Q3Award : uint8_t { capture, impressive, excellent, humiliation, defend, assist };
inline constexpr int kQ3Awards = 6;
using Q3AwardCounts = std::array<int32_t, kQ3Awards>;

// The word an award says, and the medal it shows under (`medal_<name>` in the game's pictures).
std::string_view q3_award_word(Q3Award a);
std::string_view q3_award_name(Q3Award a);

// A word to say: its recording under the sound folder, and how long it holds the line (0: it
// waits for nothing and holds nothing).
struct Q3Word {
  std::string_view file;
  int32_t hold_ms = 0;
};
inline constexpr int32_t kQ3AwardHoldMs = 3000, kQ3WordHoldMs = 750;
inline constexpr int kQ3LineLength = 10;

// A place in the standings: 0 first, `kQ3PlaceTied` marks a place shared.
inline constexpr int32_t kQ3PlaceTied = 0x4000;

// The player's place from their score and the best of the others' (`others` false: alone, first).
inline int32_t q3_place(int32_t score, int32_t best_other, bool others) {
  if (!others || score > best_other) return 0;
  return score == best_other ? kQ3PlaceTied : 1;
}

struct Q3VoiceAsk {
  Q3AwardCounts awards_before = {}, awards_now = {};
  int32_t flipped = 0;  // the server's word bits that flipped: 1 denied, 2 humiliation, 4 lucky
  int32_t place_before = 0, place_now = 0;
  bool flag_taken = false;  // a flag picked up this frame
  bool teams = false;       // a team game
  bool warm_up = false;     // the match has not begun
  bool ending = false;      // the match is over
  bool flags = false;       // a game of flags (no frag limit speaks)
  int32_t played_ms = 0;    // since the level began
  int32_t time_limit = 0;   // minutes, 0 none
  int32_t frag_limit = 0;   // 0 none
  int32_t top_score = 0;    // the leader's, or the leading team's
  bool awards_said = true;  // the awards speak (classic remix's `cr_awards`)
};

// What has been said this level, so it is said once.
struct Q3VoiceSaid {
  uint8_t time = 0;   // how many of the time's warnings: five minutes, one, sudden death
  uint8_t frags = 0;  // how many of the frags': three, two, one
};

void q3_voice(const Q3VoiceAsk& ask, Q3VoiceSaid& said, std::vector<Q3Word>& out);

// The count down as last heard.
struct Q3CountDown {
  int32_t starts = 0;   // the server's word a frame ago: when the match starts; 0 none, <0 waiting
  int32_t second = -1;  // the second last spoken
};

// `starts` is the server's word now, `time_ms` the frame's time on the same clock.
void q3_count_down_words(int32_t starts, int32_t time_ms, Q3CountDown& kept,
                         std::vector<Q3Word>& out);

// One team call as one listener hears it.
struct Q3TeamCallAsk {
  int32_t call = 0;  // what the server called out (q3_defs.hpp's `Q3TeamCall`)
  int32_t team = 0;  // the listener's side (q3_defs.hpp's `Q3Team`)
  bool red_flag = false, blue_flag = false, neutral_flag = false;  // the flags the listener holds
  bool flags = false;                                              // a game of capture the flag
};
void q3_team_call_words(const Q3TeamCallAsk& ask, std::vector<Q3Word>& out);

// The announcer's line over any cue with a `hold_ms`: the words waiting their turn, and the time
// it is free from. `fresh` joins the line (a word past its length is dropped); what starts at
// `time_ms` is added to `out`. A clock that ran back empties the line.
template <class Cue>
struct Q3Line {
  std::vector<Cue> waiting;
  int32_t free_at = 0;
};

template <class Cue>
void q3_line_speak(Q3Line<Cue>& line, std::vector<Cue> fresh, int32_t time_ms,
                   std::vector<Cue>& out) {
  constexpr int32_t kRanBackMs = 10000;
  if (time_ms + kRanBackMs < line.free_at) line = {};
  for (Cue& cue : fresh) {
    if (cue.hold_ms <= 0)
      out.push_back(std::move(cue));
    else if (line.waiting.size() < size_t(kQ3LineLength))
      line.waiting.push_back(std::move(cue));
  }
  if (line.waiting.empty() || time_ms < line.free_at) return;
  line.free_at = time_ms + line.waiting.front().hold_ms;
  out.push_back(std::move(line.waiting.front()));
  line.waiting.erase(line.waiting.begin());
}

}  // namespace ge::classic
