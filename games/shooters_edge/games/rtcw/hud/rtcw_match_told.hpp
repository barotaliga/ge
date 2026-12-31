// WHAT A MULTIPLAYER SERVER OF RETURN TO CASTLE WOLFENSTEIN TELLS ITS PLAYERS, kept for the HUD.
//
// - `RtcwMatchTexts` is read whole from the server's texts each time one of them changes
//   (`rtcw_match_texts`): the game, its limits and waves, the round, the goals and who holds each,
//   the vote, everyone's name and side, the names of the map's places, what the map is about.
// - `RtcwMatchTold` is what its words bring as they come (`rtcw_match_word`): the player's side
//   with its health and places (`tinfo`), the scoreboard's rows (`scores`), a complaint; and the
//   lines of chat and of what happened, each with the time it was said.
//
// A line too long is broken at its last blank, and the rest goes on in the colour it had.
//
// ge:summary A Return to Castle Wolfenstein match's texts and server words, kept for its HUD
// ge:keywords rtcw multiplayer match-texts goals round-clock reinforcements team-list tinfo scores
// ge:keywords vote complaint chat-lines notices rtcw_match_texts rtcw_match_word rtcw_match_say
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::hud {

inline constexpr int32_t kRtcwAxis = 1, kRtcwAllies = 2, kRtcwWatchers = 3;  // the sides
inline constexpr size_t kRtcwMatchPlayers = 64;

// Where a match stands.
enum class RtcwMatchStage : uint8_t { fought, counting, warmup, shown, waiting };

struct RtcwGoal {
  std::string full[2], brief[2];  // as the Axis are told it, and the Allies
  std::string picture;            // a picture's name or a film's; empty: none of its own
  int32_t holder = -1;            // 0 the Axis, 1 the Allies, else no one
};

struct RtcwMatchPlayerText {
  std::string name;
  int32_t side = 0;  // 0: nobody there
};

struct RtcwVote {
  int32_t since = 0;  // ms, 0: none is held
  int32_t yes = 0, no = 0;
  std::string on;
};

// What can be voted on, as the server's `g_voteFlags` numbers it.
enum RtcwVotable : uint8_t {
  kRtcwVoteRestart = 1,
  kRtcwVoteReset = 2,
  kRtcwVoteStart = 4,
  kRtcwVoteNext = 8,
  kRtcwVoteSwap = 16,
  kRtcwVoteType = 32,
  kRtcwVoteKick = 64,
  kRtcwVoteMap = 128,
  kRtcwVoteAll = 255,
};

struct RtcwMatchTexts {
  int32_t game = 0;  // a RtcwGameType
  float limit_minutes = 0, next_limit_minutes = 0;
  int32_t least_players = 0;
  std::array<int32_t, 2> wave_ms{};    // the Axis', the Allies'
  std::array<int32_t, 4> charge_ms{};  // by class
  int32_t begun = 0;                   // when the level's clock started, ms
  int32_t counts_to = 0;               // when the warmup ends, ms; 0 none
  RtcwMatchStage stage = RtcwMatchStage::fought;
  int32_t round = 0;     // of a stopwatch match, from 0
  int32_t winner = -1;   // 0 the Axis, 1 the Allies
  int32_t defender = 0;  // the same
  RtcwVote vote;
  int32_t votable = kRtcwVoteAll;  // what the server lets be voted on, a bit each
  std::vector<RtcwGoal> goals;
  std::vector<RtcwMatchPlayerText> players;  // by client
  std::vector<std::string> places;           // [0] none
  std::string about, picture;                // of the map: what it is about; as a goal's
  std::vector<std::string> spawns;           // the places a player may ask to come back at
};

RtcwMatchTexts rtcw_match_texts(std::span<const std::string> texts);

// One of the player's own side, as the server last told it.
struct RtcwMate {
  int32_t client = 0, place = 0, health = 0, powers = 0, play_as = 0;
};

struct RtcwScoreRow {
  int32_t client = 0, score = 0, ping = 0, minutes = 0, flags = 0, powers = 0, play_as = 0,
          lives = -1;
  bool operator==(const RtcwScoreRow&) const = default;
};

struct RtcwSaidLine {
  std::string text;
  int32_t at = 0;
};

// What a player last called out.
struct RtcwSpoke {
  std::array<float, 3> at{};   // where he stood
  int32_t until = 0;           // how long its sign is shown, ms
  const char* sign = nullptr;  // the picture's name; set while `until` runs
};

struct RtcwMatchTold {
  std::shared_ptr<const RtcwMatchTexts> texts;
  int32_t own = -1;  // the client the server tells, whoever is watched
  std::vector<RtcwMate> mates;
  int32_t looked_client = -1, looked_health = 0;  // whose health the server told on being asked
  std::vector<RtcwScoreRow> rows;                 // best first
  std::array<int32_t, 2> side_scores{};
  std::vector<RtcwSaidLine> chat, notices;           // oldest first
  std::vector<RtcwSaidLine> page_chat;               // the side page's: typed lines, each whole
  int32_t complaint_until = 0, complaint_about = 0;  // a client, or below 0 an answer
  int32_t centre_rank = 0;                           // the middle message's
  std::string killed_by;                             // who last killed the player
  int32_t killed_at = 0;                             // and when
  std::array<RtcwSpoke, kRtcwMatchPlayers> spoke{};  // by client
};

inline constexpr int32_t kRtcwNoticeMs = 7000;

// The words of one server command at `time`; false for one that is none of the match's.
bool rtcw_match_word(RtcwMatchTold& m, std::span<const std::string> words, int32_t time);

// `text` added as lines of at most `kRtcwSayWide` letters, the oldest of more than `kept` dropped.
inline constexpr int kRtcwSayWide = 80;
inline constexpr size_t kRtcwChatKept = 8, kRtcwNoticesKept = 5, kRtcwPageChatKept = 6;
void rtcw_match_say(std::vector<RtcwSaidLine>& lines, std::string_view text, size_t kept,
                    int32_t time);

}  // namespace shooters_edge::hud
