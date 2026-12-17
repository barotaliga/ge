// QUAKE III ARENA'S RECORDINGS CONVERTED: the game's own client recording (`.dm_68`, one player's
// view; q3/client/q3_demo_dm68.hpp) into the replay file a server of ours writes (`.ged`: the
// match in q3_tv.hpp's frames on the server core's two tracks), and one player's eye of a replay
// file back into a client recording that the game's own program plays.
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
// alone), up to the game's 256 a snapshot: more than the server sent him, never less.
//
// KEPT: every snapshot's time, the player's state and each entity, to the wire's own precision,
// and the lines in order. NOT KEPT, and counted in the notes: a snapshot's area bits (the replay
// file has none: every area is written as open), entity baselines (none are written; every
// entity is whole against nothing), and a message's own sequence numbers.
//
// ge:summary Quake III Arena's client recording to and from the server's replay file
// ge:keywords q3 demo-convert dm_68 ged replay-file single-view multi-view pov q3_demo_to_replay
// ge:keywords q3_replay_to_demo conversion round-trip q3_replay_export every-player level-cut
// ge:keywords q3_live_eye live-eye growing-stream tv-live
// ge:skill net replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/q3/net/q3_tv.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"

namespace shooters_edge::client {
struct LiveEye;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct Q3ConvertNotes {
  int64_t levels = 0;         // game states
  int64_t snapshots = 0;      // frames converted
  int64_t lines = 0;          // server commands carried
  int64_t areas_dropped = 0;  // snapshots whose area bits the target has no place for
  int32_t player = -1;        // the view: the recording's player, or the eye taken
};

// ONE EYE'S SNAPSHOT AS A MATCH OF ONE PLAYER: `player`'s state as the snapshot has it, and the
// entities it carries as what that player alone was sent. `out` keeps nothing of before but its
// lines.
void q3_tv_from_eye(const Q3ServerStream& stream, const Q3Snapshot& snap, int player,
                    Q3TvState& out);

// A client recording as a replay file. False with `error` for bytes that are not one, or one
// with no snapshot in it.
bool q3_demo_to_replay(std::span<const uint8_t> recording, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error);

// One player's eye of a replay file as a client recording. `player` is a slot, or -1 for the
// lowest slot in the match. False with `error` for bytes that are not a match of this game, or
// a player who is never in it.
bool q3_replay_to_demo(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error);

// EVERY RECORDING A REPLAY FILE HOLDS: one client recording a player a level. A file that goes
// on through a change of level (a series) is cut there, so each piece is one level through one
// player's eyes, as that player's own program would have kept it.
inline constexpr int kQ3EveryPlayer = -2;

struct Q3Exported {
  int level = 0;            // 0 for the file's first level, rising
  std::string map;          // the level's map
  int player = -1;          // the slot whose eye it is
  std::string player_name;  // as the match names the slot, colour marks left out
  std::string name;         // a file name for it, the level's number first when there are several
  std::vector<uint8_t> bytes;
  Q3ConvertNotes notes;
};

// `player` is a slot, or `kQ3EveryPlayer`. Pieces come level by level, slots rising; a player
// who is in no frame of a level has no piece for it. False with `error` as `q3_replay_to_demo`.
bool q3_replay_export(std::span<const uint8_t> replay, int player, std::vector<Q3Exported>& out,
                      std::string& error);

// The players a replay file holds at any time (their slots, rising): whose eye can be taken.
bool q3_replay_players(std::span<const uint8_t> replay, std::vector<int>& out, std::string& error);

// ONE EYE OF A BROADCAST AS IT COMES (the window watching a server's or a TV node's match live,
// client/tv_live.hpp): the growing replay file read block by block, each frame written as the
// followed player's next message, as `q3_replay_to_demo` writes the whole file. A stream joined
// late starts at its first keyframe. The eye changes at the next frame written, without a new
// game state: the recording's own player stays the one the game state names, and the eye is
// ridden as a spectator rides a player. A match that goes back in time (a TV node playing its
// recording round again) is a new level. Null for a stream that is not a Quake III Arena match of
// one of our servers.
std::unique_ptr<client::LiveEye> q3_live_eye(std::span<const uint8_t> stream);

}  // namespace shooters_edge::net
