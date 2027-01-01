// A BROADCAST TO AND FROM A CLIENT'S RECORDING, for any game on this technology: the program's own
// recording (one player's view; demo_file.hpp) into the replay file a server of ours writes (the
// match in tv.hpp's frames on the server core's two tracks), and one player's eye of a replay file
// back into a client recording that the game's own program plays.
//
// INTO A REPLAY FILE the recording's player is the only player in the match and every entity he
// was sent is for him alone, so the file plays, seeks and is broadcast like a server's while
// holding no more than the recording did. A frame is one snapshot at its own server time; a
// block is a second of them; a level's game state starts a keyframe.
//
// OUT OF A REPLAY FILE the chosen player's state and the entities he was shown become snapshots,
// each a delta from the one before, after a game state of the level's strings; the lines the
// match told him (and everyone) are the recording's server commands. A change of level in the
// file (its server id) starts a new game state in the same recording, as a player's own
// recording across a map change has. The file is not cut by what a player could see from where
// he stood, so the eye holds every entity the match showed anyone (but those for another player
// alone), up to 256 a snapshot: more than the server sent him, never less.
//
// KEPT: every snapshot's time, the player's state and each entity, to the wire's own precision,
// and the lines in order. NOT KEPT, and counted in the notes: a snapshot's area bits (the replay
// file has none: every area is written as open), entity baselines (none are written; every
// entity is whole against nothing), and a message's own sequence numbers.
//
// A game describes itself with `C`: `Tv` (its broadcast's game, tv.hpp), `kTitle` (its name in a
// refusal), `kEnding` (a recording's file ending), `kPlayerStrings` and `kNameKey` (the numbered
// text of the first player, and the key of a name in it), `program()` (its dedicated server, whose
// name and version the file carries), and `scores_line(told, state)`: the line that tells an eye
// the scoreboard when it moved since `told`, "" when it did not. `told` is the game's to keep and
// compare, and starts empty for each eye: a list of scores and slots, or the game's own `C::Told`
// when its scoreboard says more than scores (awards, a class, the lives left), so the line comes
// again when any of it moves.
//
// ge:summary A match's broadcast written as one player's own recording, and one read into it
// ge:keywords gen3 tv-demo demo-convert replay-file single-view multi-view pov tv_from_demo
// ge:keywords tv_to_demo tv_demo_export tv_demo_players every-player level-cut tv-eye live-eye
// ge:keywords growing-stream tv-live scores-told told-again
// ge:skill gen3 net replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gen3/server_message.hpp"
#include "gen3/tv.hpp"
#include "gen3/tv_clock.hpp"
#include "replay/stream.hpp"

namespace ge::gen3 {

inline constexpr int kTvDemoEntities = 256;  // the most one snapshot written carries

struct TvDemoNotes {
  int64_t levels = 0;              // game states
  int64_t snapshots = 0;           // frames converted
  int64_t lines = 0;               // server commands carried
  int64_t areas_dropped = 0;       // snapshots whose area bits the target has no place for
  int32_t player = -1;             // the view: the recording's player, or the eye taken
  std::vector<TvClockStep> clock;  // from a replay file: its two clocks
};

// ONE EYE'S SNAPSHOT AS A MATCH OF ONE PLAYER: `player`'s state as the snapshot has it, and the
// entities it carries as what that player alone was sent. `out` keeps nothing of before but its
// lines.
template <class C>
void tv_from_eye(const ServerStream<typename C::Tv::Records>& stream,
                 const Snapshot<typename C::Tv::Records>& snap, int player,
                 TvState<typename C::Tv>& out);

// A client recording as a replay file. False with `error` for bytes that are not one, or one
// with no snapshot in it.
template <class C>
bool tv_from_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& out, TvDemoNotes& notes,
                  std::string& error);

// A match nobody is in (a level recorded empty, for a film's own scenes), as its first slot would
// have been sent it.
inline constexpr int kNobody = -3;

// One player's eye of a replay file as a client recording. `player` is a slot, `kNobody`, or -1
// for the lowest slot in the match. False with `error` for bytes that are not a match of this game,
// or a player who is never in it.
template <class C>
bool tv_to_demo(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                TvDemoNotes& notes, std::string& error);

// EVERY RECORDING A REPLAY FILE HOLDS: one client recording a player a level. A file that goes
// on through a change of level (a series) is cut there, so each piece is one level through one
// player's eyes, as that player's own program would have kept it.
inline constexpr int kEveryPlayer = -2;

struct TvDemoPiece {
  int level = 0;            // 0 for the file's first level, rising
  std::string map;          // the level's map
  int player = -1;          // the slot whose eye it is
  std::string player_name;  // as the match names the slot, colour marks left out
  std::string name;         // a file name for it, the level's number first when there are several
  std::vector<uint8_t> bytes;
  TvDemoNotes notes;
};

// `player` is a slot, or `kEveryPlayer`. Pieces come level by level, slots rising; a player
// who is in no frame of a level has no piece for it. False with `error` as `tv_to_demo`.
template <class C>
bool tv_demo_export(std::span<const uint8_t> replay, int player, std::vector<TvDemoPiece>& out,
                    std::string& error);

// The players a replay file holds at any time (their slots, rising): whose eye can be taken.
template <class C>
bool tv_demo_players(std::span<const uint8_t> replay, std::vector<int>& out, std::string& error);

// What an eye was last told of the scoreboard (`C::scores_line`): the game's own when it names one.
template <class C>
struct TvToldOf {
  using type = std::vector<std::pair<int32_t, int32_t>>;  // score, slot
};
template <class C>
  requires requires { typename C::Told; }
struct TvToldOf<C> {
  using type = typename C::Told;
};

// THE CLIENT RECORDING BEING WRITTEN: messages of our own making, numbered from 1.
template <class C>
struct TvDemoOut {
  std::vector<uint8_t>* file = nullptr;
  int32_t message = 0;
  int32_t command = 0;  // the newest server command written
  std::vector<std::string> strings =
      std::vector<std::string>(kConfigStringsOf<typename C::Tv::Records>);
  std::string level;  // the server id the game state was written for
  bool have_level = false;
  typename TvToldOf<C>::type scores_told = {};
  // The snapshot before, which the next is a delta from.
  bool have_last = false;
  int32_t last_time = 0;
  typename C::Tv::Records::Player last_player = {};
  std::vector<typename C::Tv::Records::Entity> last_entities;
};

// ONE EYE OF A BROADCAST AS IT COMES (a window watching a server's or a TV node's match live): the
// growing replay file read block by block, each frame written as the followed player's next
// message, as `tv_to_demo` writes the whole file. A stream joined late starts at its first
// keyframe. The eye changes at the next frame written, without a new game state: the recording's
// own player stays the one the game state names, and the eye is ridden as a spectator rides a
// player. A match that goes back in time (a TV node playing its recording round again) is a new
// level.
template <class C>
class TvEye {
 public:
  // The whole blocks of `stream` not read yet, the eye's recording appended to `out`. False with
  // the reason when a block does not read.
  bool more(std::span<const uint8_t> stream, std::vector<uint8_t>& out, std::string& error);
  int64_t blocks() const { return blocks_; }  // the stream's blocks read so far
  // From the next frame, the eye of `slot` (a slot nobody is in: the eye stays).
  void follow(int slot) { wanted_ = slot; }
  int following() const { return player_; }  // -1: none yet
  const std::vector<TvClockStep>& clock() const { return notes_.clock; }

 private:
  bool in(int slot) const {
    return slot >= 0 && size_t(slot) < state_.players.size() &&
           state_.players[size_t(slot)].present;
  }
  // One frame as the eye's next message: the player asked for when he is in, else the one
  // ridden, else the lowest in.
  bool take(std::string& error);

  ge::replay::StreamReader reader_;
  bool opened_ = false, keyed_ = false;
  int64_t blocks_ = 0;
  TvState<typename C::Tv> state_;
  TvDemoOut<C> o_;
  TvDemoNotes notes_;
  int player_ = -1, wanted_ = -1;
};

}  // namespace ge::gen3
