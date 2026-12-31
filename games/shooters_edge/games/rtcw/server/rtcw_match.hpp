// A MULTIPLAYER MATCH'S SIDES IN RETURN TO CASTLE WOLFENSTEIN: who fights for whom and as what,
// where they appear, and how the fallen come back.
//
// - **A side is asked for** (`team <side> <class> <gun> ...`): the class and the gun count from
//   the next life, the side at once. Joining is told to everyone, leaving one while alive is a
//   death, and nobody changes twice within half a minute. A side that names neither the Axis nor
//   the Allies puts the player on the smaller one, or the one behind.
// - **A side's own spots**: a player's first body stands at one of the places its side starts the
//   match from; each later one at a place its side holds then, the nearest to the objective the
//   player chose (`setspawnpt <n>`) or, choosing none, to the one its side attacks (the one it
//   guards, for the defenders).
// - **Limbo**: the fallen wait for the next wave, watching a teammate. A side's wave comes every
//   `wave_ms`, by the level's clock, for all of its waiting at once. A player who joins more than
//   a minute after connecting waits for one too.
// - **Watchers** fly about, or follow a player: attack goes on to the next one, activate lets go.
//   One who follows is sent that player's own state.
// - **The fallen's bodies** lie for five seconds and sink; the oldest of eight gives way.
//
// ge:summary Return to Castle Wolfenstein's multiplayer sides: joining, classes, spawns, waves
// ge:keywords rtcw match team-select join-team class-select limbo reinforcement respawn-wave
// ge:keywords spawn-target follow spectator body-queue corpse medic-regeneration
// ge:skill shooter
// ge:test tests/rtcw_match_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "server/idle.hpp"
#include "server/lives.hpp"
#include "server/talk_debt.hpp"
#include "shooter/antilag.hpp"
#include "shooter/held_points.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flames.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

enum class RtcwWatching : uint8_t { kNone, kFree, kFollow, kScores };

// What one did in the round it plays, since it joined its side (rtcw_match_harm.cpp counts it).
struct RtcwMatchTally {
  int32_t kills = 0, team_kills = 0, suicides = 0, mishaps = 0, deaths = 0;
  std::vector<std::pair<int32_t, int32_t>> by_cause;  // its kills of the other side, by the cause
};

// One who left the round he played in.
struct RtcwMatchGone {
  std::string name;
  int32_t team = 0, play_as = 0, score = 0, ping = 0, played_ms = 0;
  bool bot = false;
  RtcwMatchTally tally;
};

struct RtcwMatchPlayer {
  // As it was last given a body, and what it asked for since.
  int32_t play_as = 0, gun = 0, skin = 0;
  int32_t next_class = 0, next_gun = 0, next_skin = 0;
  RtcwWatching watching = RtcwWatching::kNone;
  int32_t follows = -1;   // who it watches
  int32_t objective = 0;  // the one it wants to appear by, from 1; 0: the server's choice
  int32_t connected_at = 0;
  int32_t entered_at = 0;                            // when it last joined a side or the watchers
  bool chose = false;                                // it has been on a side before
  int32_t fell_at = 0;                               // level ms of its last death
  bool first_body = true;                            // it has had no body for this side yet
  int32_t past_second = 0;                           // ms run since its last whole second
  std::array<int32_t, gc::kRtcwListEntries> kept{};  // its own kept values while it watches
  int32_t held = 0;                                  // the gun in its hands as it fell
  bool let_go = false;                               // the drop button is still down
  int32_t carries = -1;                              // an objective: the entity it lay at
  int32_t packs = 0;  // how many of the packs it threw a teammate took
  // Votes and complaints (rtcw_match_votes.hpp).
  int32_t votes_called = 0;
  bool voted = false;         // in the vote that is, or was last, on
  int32_t complains_of = -1;  // the teammate it may complain of, until then (level ms)
  int32_t complains_until = 0;
  int32_t complaints = 0;           // against it
  ge::server::TalkDebt called_out;  // what it owes for its voice lines (rtcw_match_talk.hpp)
  // On the server's own machine, a bot among them: never asked for a password nor dropped for
  // doing nothing; and the watch kept on the others (none until a body's first command).
  bool at_home = false;
  std::optional<ge::server::IdleWatch> idle;
  int32_t place = 0;     // the named place it is near (rtcw_match_where.hpp), 0: none
  int32_t aimed_ms = 0;  // level ms its last command was made at, as it said
  RtcwMatchTally tally;
};

// A place to fight for that a player may ask to appear by.
struct RtcwObjectivePlace {
  int32_t entity = 0;
  sh::Vec3f origin;
  std::string words;
};

// A place the map has a name for (rtcw_match_where.hpp).
struct RtcwNamedPlace {
  sh::Vec3f at;
  std::string words;
  int32_t colour = 0;  // 1 to 7; 0: the line's own
};

// A flag on its pole (rtcw_match_flags.hpp): a point its `side` holds, `presses` the other side's
// hands on one taken with the use key.
struct RtcwFlag : sh::HeldPoint {
  int32_t entity = 0;
  int32_t spawnflags = 0;
  int32_t sound = 0;       // the text of what it plays as it changes hands
  int32_t settles_ms = 0;  // level ms: it moves, and nobody takes it, until then; 0: at rest
  int32_t counts_ms = 0;   // level ms: its holders' time is next counted; 0: never
  std::string target;      // the places to appear at that go with it
};

// How the round stands (rtcw_match_round.hpp).
struct RtcwRound {
  double limit_minutes = 0;          // 0: no end by the clock
  bool ended = false;                // the end is shown from the next frame on
  int32_t shown_ms = 0;              // level ms the end was shown at; 0: the round is being fought
  bool over = false;                 // the server starts the next one
  bool reported = false;             // its report was made (net/rtcw_match_report.hpp)
  int32_t number = 1;                // of a stopwatch's two, once ended
  std::array<int32_t, 2> held{};     // how long each side held flags, in counts of five seconds
  sh::Vec3f view_from, view_angles;  // what everyone sees at the end
};

// What the match is at (rtcw_match_stage.hpp), by the numbers the players are told.
enum class RtcwStage : int8_t {
  kNew = -1,      // a map just loaded
  kFight = 0,     // the round is fought
  kCounting = 1,  // the warmup counts down to it
  kWarmup = 2,    // the count starts with the next frame
  kShown = 3,     // the end is shown
  kWaiting = 4    // for enough players
};

// What one start of a level leaves to the next on the same map: two rounds make a stopwatch match.
struct RtcwRounds {
  RtcwStage stage = RtcwStage::kNew;
  RtcwStage asked = RtcwStage::kFight;  // what the next start is for
  bool swap = false;                    // the sides change places at the next start
  double next_limit = 0;                // the time to beat, minutes; 0: none
  bool second = false;
};

// Something the map's script is told of (rtcw_match_items.hpp): the script's name, and the word.
struct RtcwMatchCall {
  std::string_view script, word;
};

// A box round an objective (rtcw_match_grounds.hpp).
struct RtcwGround {
  int32_t entity = 0;
  int32_t side = 0;   // whose it is to hold; 0: nobody's
  int32_t worth = 0;  // to whoever blows it up
  std::string name, target;
  int32_t mark = -1;  // the entity that shows where it is
  bool gone = false;  // blown up
};

// A bomb or a round on its way down (rtcw_match_strikes.hpp).
struct RtcwShell {
  sh::Vec3f at;
  int32_t lands_ms = 0;  // level time
  int32_t shooter = 0;
  bool axis = false;
  bool spots = false;     // the spotter's round: a small burst, and trails of smoke
  bool whistles = false;  // it is still to be heard coming
};

// The vote that is on (rtcw_match_votes.hpp).
struct RtcwVote {
  int32_t called_ms = 0;  // level ms; 0: none is on
  int32_t runs_ms = 0;    // level ms a passed one is carried out at; 0: none is to be
  int32_t yes = 0, no = 0;
  std::string line;  // what the server runs
};

// An objective through the round: who began with it (unset until the map says) and who has it.
struct RtcwHeld {
  std::optional<int32_t> began;
  int32_t now = -1;                 // 0 the Axis, 1 the Allies, -1 no one
  std::optional<int32_t> since_ms;  // level time it last changed hands
};

struct RtcwMatch {
  std::array<RtcwMatchPlayer, kRtcwGameClients> players{};
  std::vector<RtcwObjectivePlace> places;
  bool places_told = false;
  std::array<int32_t, 2> scores{};   // the Axis, the Allies
  std::array<int32_t, 8> laid_at{};  // when each body was laid; 0: none there
  int32_t next_body = 0;
  std::string log;                   // since the host last took it (rtcw_match_log.hpp)
  std::vector<RtcwMatchCall> calls;  // this frame's
  std::vector<RtcwGround> grounds;
  std::vector<RtcwShell> shells;
  std::vector<RtcwFlag> flags;
  RtcwMatchFlames flames;
  RtcwRound round;
  std::array<RtcwHeld, 6> held{};  // by objective
  RtcwVote vote;
  std::vector<RtcwNamedPlace> named;  // numbered from 1
  bool named_told = false;
  std::vector<RtcwMatchGone> gone;   // who left the round while it was fought
  ge::server::LivesBook played;      // who has had this round's lives: one visit each, by id
  int32_t sides_told_ms = 0;         // level ms each side was last told of its own players
  int32_t count_ends_ms = 0;         // level ms the warmup's count runs out; 0: none runs
  std::array<int32_t, 2> wave_ms{};  // between each side's waves: the settings' or the map's
  sh::AntilagHistory past;           // where every body was lately (rtcw_match_past.hpp)
};

// The entities the fallen lie in: the first eight after the players'.
inline constexpr int32_t kRtcwMatchBodies = 8;

// Multiplayer's kept values.
inline constexpr int32_t kRtcwKeptScore = 0, kRtcwMpKeptSpawns = 4, kRtcwMpKeptLives = 9;

// The score of the player in `slot`: one who watches another carries that one's numbers, his own
// kept apart.
int32_t rtcw_match_points(const RtcwGameRules& r, int slot);
void rtcw_match_place(RtcwGameRules& r, int32_t entity, sh::Vec3f origin, std::string_view words);
// The players of a match as a new round on it finds them: their class, gun and wishes kept.
void rtcw_match_carry_over(const RtcwMatch& from, RtcwMatch& to);
void rtcw_match_connected(RtcwGameRules& r, int slot, bool first);
// The player enters the level, on the side it is on: a body, or a place among the waiting.
void rtcw_match_begin(RtcwGameRules& r, int slot);
// Who `word` means, a number or a name; -1 when nobody in the match, and `why` says so.
int rtcw_match_who(const RtcwGameRules& r, std::string_view word, std::string& why);
// The operator has the player `word` means join `side`, as if it had asked to.
void rtcw_match_put_on_side(RtcwGameRules& r, std::string_view word, std::string_view side);
// A client's command of the match; false when `words` are none.
bool rtcw_match_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words);
// The player's life ends by its own hand, and it goes to wait. (`leave_body`: it lies there.)
void rtcw_match_give_up(RtcwGameRules& r, int slot);
void rtcw_match_to_limbo(RtcwGameRules& r, int slot, bool leave_body);
bool rtcw_match_in_limbo(const RtcwGameRules& r, int slot);
// Buttons pressed by one that watches, in a command of time `at_ms`. True: it follows someone or
// waits to come back, and does not move of its own.
bool rtcw_match_watch(RtcwGameRules& r, int slot, int32_t pressed, int32_t at_ms);
// A living player's command of `ms`: healing and what wears off by the second.
void rtcw_match_lived(RtcwGameRules& r, int slot, int32_t ms);
// The dead `slot` stands up where it lies, with all it carried and half its health: held there
// while it does, or at once where the server has them quick.
void rtcw_match_revive(RtcwGameRules& r, int slot);
// The fallen `slot` turns to the nearest medic of its side in sight, or looks about as it likes.
void rtcw_match_look_for_medic(RtcwGameRules& r, int slot);
// `file` to every client's ears, for the players of `team`.
void rtcw_match_hears(RtcwGameRules& r, sh::Vec3f at, int32_t team, std::string_view file);
// Each frame, before the players are shown: waves, those followed, the bodies.
void rtcw_match_frame(RtcwGameRules& r);
// `slot` leaves the server: what it carried stays behind.
void rtcw_match_left(RtcwGameRules& r, int slot);
// Whether `slot` has no entity of its own to show: it follows another, or waits.
bool rtcw_match_unseen(const RtcwGameRules& r, int slot);
// What everyone is told of a player: name, side, model and skin.
std::string rtcw_match_player_text(const RtcwGameRules& r, int slot);

}  // namespace shooters_edge::server
