// QUAKE III ARENA'S SERVER MESSAGES: what a server sends a client in band, and so what each block
// of a `.dm_68` recording holds. A message is a bit stream (q3_bits.hpp): the sequence of the last
// client command the server took (32 bits), then operations, each a byte and its body, up to the
// END byte.
//
// THE GAME STATE (once a level, and again when a client asks): the server command sequence it
// stands at (32), then a list of CONFIG STRINGS (a byte, the index in 16 bits, a big string) and
// BASELINES (a byte, an entity's number and its delta from zeros), ended by END; then the
// client's own number (32) and the checksum feed (32). A config string is a named fact of the
// level (the server's info, the map, each model and sound, each player's line); a baseline is
// what an entity's delta starts from the first time a client is told of it.
//
// A SERVER COMMAND: its sequence (32) and a string (`print "..."`, `cs <index> "..."`, the
// scores). A server repeats every command the client has not acknowledged; one at or below the
// newest held is a repeat and dropped.
//
// A SNAPSHOT: the server's time (32, ms), how many messages back the snapshot it is a delta from
// was sent (a byte, 0: from nothing), its flags (a byte), the areas the player may see into (a
// byte's count of bytes, at most 32, then them), the player's state as a delta, then entities in
// rising number order, ended by the number kQ3EntityNone. Walking the old snapshot's entities
// beside the message's: an old entity below the next number sent is carried over unchanged; an
// equal number is a delta from the old one (or its removal); a number the old snapshot lacks is
// a delta from that entity's baseline.
//
// WHAT A CLIENT KEEPS (`Q3ServerStream`): the game state, the last 32 snapshots by message
// sequence and their entities in a ring of 2048, the newest server commands. A snapshot is VALID
// when it is whole or its base is still held (the same message, valid itself, its entities not
// yet overwritten); an invalid one is read to keep the stream in step and thrown away. When a
// valid one lands, every snapshot between it and the one before is marked invalid, so a lost
// message is never taken as a base.
//
// A DOWNLOAD block: its number (16); for block 0 the file's size (32; negative: a refusal and its
// reason as a string); the block's length (16) and bytes (a length of 0 ends the file).
//
// ge:summary Quake III Arena's server messages: game state, server commands, snapshots, read and
// ge:summary written; what a client keeps of the stream
// ge:keywords q3 server-message svc gamestate config-string configstring baseline snapshot
// ge:keywords server-command download packet-entities q3serverstream q3_read_server_message
// ge:keywords q3_take_string_command bcs0 bcs2 q3_write_gamestate q3_write_snapshot areamask
// ge:keywords delta-snapshot dm_68 protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_server_message_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/bits.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"
#include "shooters_edge/q3/server/q3_delta.hpp"

namespace shooters_edge::net {

constexpr int kQ3Protocol = 68;
constexpr uint8_t kQ3SvcNop = 1, kQ3SvcGameState = 2, kQ3SvcConfigString = 3, kQ3SvcBaseline = 4,
                  kQ3SvcServerCommand = 5, kQ3SvcDownload = 6, kQ3SvcSnapshot = 7, kQ3SvcEnd = 8;

constexpr int kQ3ConfigStrings = 1024;
constexpr size_t kQ3GameStateChars = 16000;  // every config string with its end, and one byte
constexpr int kQ3SnapshotBackup = 32;        // snapshots held, by message sequence
constexpr int kQ3StreamEntities = 2048;      // the ring the held snapshots' entities live in
constexpr int kQ3ReliableCommands = 64;      // commands held for a repeat
constexpr int kQ3AreaBytes = 32;

// A snapshot's flags.
constexpr uint8_t kQ3SnapRateDelayed = 1;  // held back by the client's rate
constexpr uint8_t kQ3SnapNotActive = 2;    // the client is not in the game yet
constexpr uint8_t kQ3SnapServerCount = 4;  // flips at every restart of the level

// The config strings every game on this protocol has: the server's info and the system's (what a
// client must set: the server's id, the packs it runs).
constexpr int kQ3CsServerInfo = 0, kQ3CsSystemInfo = 1;

struct Q3GameState {
  int32_t command_sequence = 0;
  std::vector<std::string> strings = std::vector<std::string>(kQ3ConfigStrings);
  std::vector<Q3EntityState> baselines = std::vector<Q3EntityState>(kQ3MaxEntities);
  int32_t client = 0;
  int32_t checksum_feed = 0;
};

struct Q3Snapshot {
  bool valid = false;
  int32_t message = 0;           // the sequence of the message that carried it
  int32_t delta_message = -1;    // the message it is a delta from; -1: from nothing
  int32_t server_time = 0;       // ms
  int32_t command_sequence = 0;  // the newest server command that came before it
  uint8_t flags = 0;
  uint8_t area_bytes = 0;
  uint8_t areas[kQ3AreaBytes] = {};
  Q3PlayerState player = {};
  int32_t first_entity = 0;  // in the stream's ring, by its running count
  int32_t entity_count = 0;
};

// One block of a download, as read.
struct Q3DownloadBlock {
  int block = 0;
  int32_t file_size = 0;  // block 0's; negative: refused, `refusal` says why
  std::string refusal;
  std::vector<uint8_t> bytes;
};

// What a client keeps of a server's stream (§ WHAT A CLIENT KEEPS).
struct Q3ServerStream {
  Q3GameState game;
  bool has_game = false;
  std::array<Q3Snapshot, kQ3SnapshotBackup> snapshots = {};
  std::vector<Q3EntityState> entities = std::vector<Q3EntityState>(kQ3StreamEntities);
  int32_t entities_read = 0;         // the ring's running count
  Q3Snapshot newest;                 // the last valid snapshot
  int32_t command_acknowledged = 0;  // the newest client command the server said it took
  int32_t command_sequence = 0;      // the newest server command held
  std::array<std::string, kQ3ReliableCommands> commands;

  // Entity `i` of a held snapshot.
  const Q3EntityState& entity(const Q3Snapshot& s, int i) const {
    return entities[size_t((s.first_entity + i) & (kQ3StreamEntities - 1))];
  }
  // A server command by its sequence, while held.
  const std::string& command(int32_t sequence) const {
    return commands[size_t(sequence & (kQ3ReliableCommands - 1))];
  }
};

// What one message brought.
struct Q3MessageNews {
  bool game_state = false;      // a game state: everything held before it is gone
  bool snapshot = false;        // a snapshot was read...
  bool snapshot_valid = false;  // ...and is `stream.newest` now
  // When it is not: why its base is no good ("" for a valid one).
  std::string_view thrown_why;
  int32_t first_command = 0, last_command = -1;  // new server commands, by sequence (none: empty)
  int32_t first_sent = 0, last_sent = -1;        // every command it carried, the repeats too
  std::vector<Q3DownloadBlock> downloads;
  // Fields its deltas sent as changed that read as what they were (ge::gen3::BitReader): a message
  // with any cannot be written again to the same bytes from what was read.
  uint32_t unchanged_sends = 0;
};

// One message (sequence `sequence`, the channel's or a recording block's) read into `stream`.
// False with `error` for a message that is not this protocol's: an unknown operation, a body past
// the message's end, a number out of range, a game state past its room; the stream is then as the
// damage left it, and the caller drops the connection or stops the recording.
bool q3_read_server_message(Q3ServerStream& stream, int32_t sequence,
                            std::span<const uint8_t> message, Q3MessageNews& news,
                            std::string& error);

// A CONFIG STRING'S CHANGE among the server commands: `cs <index> "<value>"`, or a long one in
// pieces (`bcs0` its start, `bcs1` its middles, `bcs2` the end that makes it whole; `pieces`
// holds them between calls). When `text` completes one it is written into `game`, `text` becomes
// the whole `cs` command and its index is answered; -1 for any other command and for a piece
// that is not the last.
int q3_take_string_command(Q3GameState& game, std::string& pieces, std::string& text);

// WRITING, a server's side and a fixture's. Each writes its operation byte first.
// A game state: every non-empty config string and every baseline whose number is not 0, in
// index order.
void q3_write_game_state(ge::gen3::BitWriter& w, const Q3GameState& game);
void q3_write_server_command(ge::gen3::BitWriter& w, int32_t sequence, std::string_view text);

// A snapshot to write: `entities` in rising number order; `from` its base (null: from nothing),
// sent `frames_back` messages ago.
struct Q3SnapshotOut {
  int32_t server_time = 0;
  uint8_t flags = 0;
  std::span<const uint8_t> areas;
  const Q3PlayerState* player = nullptr;
  std::span<const Q3EntityState> entities;
};
void q3_write_snapshot(ge::gen3::BitWriter& w, const Q3SnapshotOut& to, const Q3SnapshotOut* from,
                       int frames_back, std::span<const Q3EntityState> baselines);

// THE MESSAGE LAST READ, WRITTEN AGAIN by the writers above from what the stream holds after it:
// the acknowledged command, the server commands it carried, its game state or snapshot, the end.
// Fed a message another program wrote, the bytes that come out are that message's own: the check
// that our writer and that program's agree. False for what cannot be written again: a snapshot
// that was thrown away (its base is not held), a download.
bool q3_rewrite_server_message(const Q3ServerStream& stream, const Q3MessageNews& news,
                               ge::gen3::BitWriter& w);

}  // namespace shooters_edge::net
