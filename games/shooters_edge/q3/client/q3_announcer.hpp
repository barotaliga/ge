// QUAKE III ARENA'S ANNOUNCER: what the watched player hears about their own game, told by
// nothing but the numbers their state carries from one frame to the next. No event says "you
// hit": the count of hits rose. No event says "impressive": the count of that award changed.
//
// `q3_announce` holds the frame before against this one and adds the cues, every one at the
// listener's own head:
//
// - a hit landed (the count rose), or landed on a team mate (it fell);
// - an award: each count that changed says its word;
// - a word the server flips a bit for (a pickup denied, a humiliation, a lucky kill): one a frame;
// - the flag taken, in a team game;
// - the lead taken, tied or lost in a game of no teams, when no award spoke and no warm-up runs;
// - the time left (five minutes, one, sudden death) and the frags left (three, two, one): each
//   said once a level, kept in `Q3Announced`.
//
// A frame on which the player's team changed says nothing: the counts are another side's. A
// match that is ending says only the hits.
//
// `q3_count_down` is the match about to begin, told by the server's word for when: "prepare" as
// a count down is set, "three", "two", "one" as its last seconds start, "fight" as it ends.
//
// ONE WORD AT A TIME. An award holds the line three seconds (its medal's time on the screen), a
// word about the lead or the frags left three quarters of a second; the rest wait for nothing.
// `q3_speak` keeps the line: a word that holds starts when the line is free, the others at once.
//
// ge:summary Quake III Arena's announcer: hits, awards, the lead, time and frags left, as cues
// ge:keywords q3 announcer q3_announce feedback hit-sound award impressive excellent humiliation
// ge:keywords lead-change frag-limit time-limit sudden-death flag denied
// ge:keywords q3_count_down count-down warm-up prepare fight q3_speak announcer-line award-queue
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_announcer_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/q3/client/q3_event_sounds.hpp"

namespace shooters_edge::client {

// The channels of what only the listener hears: the game's own beeps, and the announcer's voice.
inline constexpr int kQ3ChanLocal = 5, kQ3ChanAnnouncer = 6;

// What a frame says of the watched player.
struct Q3Standing {
  std::array<int32_t, 16> counts = {};  // the state's lasting numbers, by their rows
  bool flag = false;                    // a flag is carried
};

// What has been said this level, so it is said once.
struct Q3Announced {
  uint8_t time = 0;   // how many of the time's warnings: five minutes, one, sudden death
  uint8_t frags = 0;  // how many of the frags': three, two, one
};

struct Q3AnnounceAsk {
  Q3Standing before, now;
  bool teams = false;      // a team game
  bool warm_up = false;    // the match has not begun
  bool ending = false;     // the match is over
  bool flags = false;      // a game of flags (no frag limit speaks)
  int32_t played_ms = 0;   // since the level began
  int32_t time_limit = 0;  // minutes, 0 none
  int32_t frag_limit = 0;  // 0 none
  int32_t top_score = 0;   // the leader's, or the leading team's
};

void q3_announce(const Q3AnnounceAsk& ask, Q3Announced& said, std::vector<Q3SoundCue>& out);

// The announcer's line: the words waiting their turn, and the game time it is free from.
struct Q3AnnouncerLine {
  std::vector<Q3SoundCue> waiting;
  int32_t free_at = 0;
};
inline constexpr int kQ3AwardHoldMs = 3000, kQ3WordHoldMs = 750, kQ3LineLength = 10;

// `fresh` joins the line (a word past its length is dropped); what starts at `time_ms` is added
// to `out`. A clock that ran back empties the line.
void q3_speak(Q3AnnouncerLine& line, std::vector<Q3SoundCue> fresh, int32_t time_ms,
              std::vector<Q3SoundCue>& out);

// The count down as last heard.
struct Q3CountDown {
  int32_t starts = 0;   // the server's word a frame ago: when the match starts; 0 none, <0 waiting
  int32_t second = -1;  // the second last spoken
};

// `starts` is the server's word now, `time_ms` the frame's time on the same clock.
void q3_count_down(int32_t starts, int32_t time_ms, Q3CountDown& kept,
                   std::vector<Q3SoundCue>& out);

}  // namespace shooters_edge::client
