// SERVER MESSAGES: what a server sends a client in band, and so what each block of a recording
// holds. A message is a bit stream (bits.hpp): the sequence of the last client command the server
// took (32 bits), then operations, each a byte and its body, up to the END byte.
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
// rising number order, ended by the game's "no entity" number. Walking the old snapshot's
// entities beside the message's: an old entity below the next number sent is carried over
// unchanged; an equal number is a delta from the old one (or its removal); a number the old
// snapshot lacks is a delta from that entity's baseline.
//
// WHAT A CLIENT KEEPS (`ServerStream`): the game state, the last 32 snapshots by message
// sequence and their entities in a ring of 2048, the newest server commands. A snapshot is VALID
// when it is whole or its base is still held (the same message, valid itself, its entities not
// yet overwritten); an invalid one is read to keep the stream in step and thrown away. When a
// valid one lands, every snapshot between it and the one before is marked invalid, so a lost
// message is never taken as a base.
//
// A DOWNLOAD block: its number (16); for block 0 the file's size (32; negative: a refusal and its
// reason as a string); the block's length (16) and bytes (a length of 0 ends the file).
//
// THE RECORDS are the game's: its entity and player state and their delta codecs (over
// delta.hpp) come in as `Records`, a struct of two types, the entity number's width and four
// static functions:
//
//   using Entity = ...;  using Player = ...;     Entity has `int number`
//   static constexpr int kEntityBits;            numbers are 0 .. 2^bits - 2; the top one ends
//   write_entity(BitWriter&, const Entity& from, const Entity* to, bool force)   null to: removal
//   read_entity(BitReader&, const Entity& from, Entity& to, int number) -> bool  false: removed
//   write_player(BitWriter&, const Player* from, const Player& to)              null from: zeros
//   read_player(BitReader&, const Player* from, Player& to)
//
// The templates below are defined in server_message_impl.hpp: a game includes it in one file and
// instantiates them for its records; everyone else includes this header alone.
//
// ge:summary Server messages: game state, server commands, snapshots and downloads, read and
// ge:summary written over the game's records; what a client keeps of the stream
// ge:keywords server-message svc gamestate config-string configstring baseline snapshot
// ge:keywords server-command download packet-entities serverstream read_server_message
// ge:keywords take_string_command bcs0 bcs2 write_game_state write_snapshot areamask
// ge:keywords delta-snapshot records rewrite_server_message
// ge:skill gen3 net
// ge:test tests/gen3_server_message_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/bits.hpp"

namespace ge::gen3 {

constexpr uint8_t kSvcNop = 1, kSvcGameState = 2, kSvcConfigString = 3, kSvcBaseline = 4,
                  kSvcServerCommand = 5, kSvcDownload = 6, kSvcSnapshot = 7, kSvcEnd = 8;
// BEHIND THE END, where a stock client no longer reads: the commands of the player a spectator
// follows, to a client whose user info asked (`watch_commands 1`): a short length and a packet of
// replay/watched_wire.hpp.
constexpr uint8_t kSvcWatched = 112;

constexpr int kConfigStrings = 1024;
constexpr size_t kGameStateChars = 16000;  // every config string with its end, and one byte
constexpr int kSnapshotBackup = 32;        // snapshots held, by message sequence
constexpr int kStreamEntities = 2048;      // the ring the held snapshots' entities live in
constexpr int kReliableCommands = 64;      // commands held for a repeat
constexpr int kAreaBytes = 32;

// THE WIRE'S LIMITS: the defaults above, or a game's own when its records name them (a later game
// keeps more config strings, more commands held and longer messages): `static constexpr
// WireLimits kLimits = {...};` in its `Records`.
struct WireLimits {
  int config_strings = kConfigStrings;
  int reliable_commands = kReliableCommands;  // a power of two
  size_t message_bytes = kMaxMessage;         // the longest message, and recording block
};
template <class Records>
constexpr WireLimits limits_of() {
  if constexpr (requires { Records::kLimits; })
    return Records::kLimits;
  else
    return WireLimits{};
}
template <class Records>
constexpr int kReliableCommandsOf = limits_of<Records>().reliable_commands;
template <class Records>
constexpr size_t kMessageBytesOf = limits_of<Records>().message_bytes;
template <class Records>
constexpr int kConfigStringsOf = limits_of<Records>().config_strings;

// A snapshot's flags.
constexpr uint8_t kSnapRateDelayed = 1;  // held back by the client's rate
constexpr uint8_t kSnapNotActive = 2;    // the client is not in the game yet
constexpr uint8_t kSnapServerCount = 4;  // flips at every restart of the level

// The config strings every game on this wire has: the server's info and the system's (what a
// client must set: the server's id, the packs it runs).
constexpr int kCsServerInfo = 0, kCsSystemInfo = 1;

// The entity numbers a game's records give: how many, and the one that ends a list.
template <class Records>
constexpr int kMaxEntitiesOf = 1 << Records::kEntityBits;
template <class Records>
constexpr int kEntityNoneOf = kMaxEntitiesOf<Records> - 1;

template <class Records>
struct GameState {
  int32_t command_sequence = 0;
  std::vector<std::string> strings =
      std::vector<std::string>(size_t(limits_of<Records>().config_strings));
  std::vector<typename Records::Entity> baselines =
      std::vector<typename Records::Entity>(size_t(kMaxEntitiesOf<Records>));
  int32_t client = 0;
  int32_t checksum_feed = 0;
};

template <class Records>
struct Snapshot {
  bool valid = false;
  int32_t message = 0;           // the sequence of the message that carried it
  int32_t delta_message = -1;    // the message it is a delta from; -1: from nothing
  int32_t server_time = 0;       // ms
  int32_t command_sequence = 0;  // the newest server command that came before it
  uint8_t flags = 0;
  uint8_t area_bytes = 0;
  uint8_t areas[kAreaBytes] = {};
  typename Records::Player player = {};
  int32_t first_entity = 0;  // in the stream's ring, by its running count
  int32_t entity_count = 0;
};

// One block of a download, as read.
struct DownloadBlock {
  int block = 0;
  int32_t file_size = 0;  // block 0's; negative: refused, `refusal` says why
  std::string refusal;
  std::vector<uint8_t> bytes;
};

// What a client keeps of a server's stream (§ WHAT A CLIENT KEEPS).
template <class Records>
struct ServerStream {
  using Entity = typename Records::Entity;
  GameState<Records> game;
  bool has_game = false;
  std::array<Snapshot<Records>, kSnapshotBackup> snapshots = {};
  std::vector<Entity> entities = std::vector<Entity>(kStreamEntities);
  int32_t entities_read = 0;         // the ring's running count
  Snapshot<Records> newest;          // the last valid snapshot
  int32_t command_acknowledged = 0;  // the newest client command the server said it took
  int32_t command_sequence = 0;      // the newest server command held
  std::array<std::string, kReliableCommandsOf<Records>> commands;

  // Entity `i` of a held snapshot.
  const Entity& entity(const Snapshot<Records>& s, int i) const {
    return entities[size_t((s.first_entity + i) & (kStreamEntities - 1))];
  }
  // A server command by its sequence, while held.
  const std::string& command(int32_t sequence) const {
    return commands[size_t(sequence & (kReliableCommandsOf<Records> - 1))];
  }
};

// What one message brought.
struct MessageNews {
  bool game_state = false;      // a game state: everything held before it is gone
  bool snapshot = false;        // a snapshot was read...
  bool snapshot_valid = false;  // ...and is `stream.newest` now
  // When it is not: why its base is no good ("" for a valid one).
  std::string_view thrown_why;
  int32_t first_command = 0, last_command = -1;  // new server commands, by sequence (none: empty)
  int32_t first_sent = 0, last_sent = -1;        // every command it carried, the repeats too
  std::vector<DownloadBlock> downloads;
  // What a server of ours said behind the message's end (tail.hpp's parts); empty for any other.
  std::vector<uint8_t> tail;
  // Fields its deltas sent as changed that read as what they were (BitReader): a message with any
  // cannot be written again to the same bytes from what was read.
  uint32_t unchanged_sends = 0;
  std::vector<uint8_t> watched;  // what `kSvcWatched` brought; empty: nothing
};

// One message (sequence `sequence`, the channel's or a recording block's) read into `stream`.
// False with `error` for a message that is not this wire's: an unknown operation, a body past
// the message's end, a number out of range, a game state past its room; the stream is then as the
// damage left it, and the caller drops the connection or stops the recording.
template <class Records>
bool read_server_message(ServerStream<Records>& stream, int32_t sequence,
                         std::span<const uint8_t> message, MessageNews& news, std::string& error);

// A CONFIG STRING'S CHANGE among the server commands: `cs <index> "<value>"`, or a long one in
// pieces (`bcs0` its start, `bcs1` its middles, `bcs2` the end that makes it whole; `pieces`
// holds them between calls). When `text` completes one it is written into `strings` (a game
// state's), `text` becomes the whole `cs` command and its index is answered; -1 for any other
// command and for a piece that is not the last.
int take_string_command(std::vector<std::string>& strings, std::string& pieces, std::string& text);

// WRITING, a server's side and a fixture's. Each writes its operation byte first.
// A game state: every non-empty config string and every baseline whose number is not 0, in
// index order.
template <class Records>
void write_game_state(BitWriter& w, const GameState<Records>& game);
void write_server_command(BitWriter& w, int32_t sequence, std::string_view text);

// A snapshot to write: `entities` in rising number order; `from` its base (null: from nothing),
// sent `frames_back` messages ago.
template <class Records>
struct SnapshotOut {
  int32_t server_time = 0;
  uint8_t flags = 0;
  std::span<const uint8_t> areas;
  const typename Records::Player* player = nullptr;
  std::span<const typename Records::Entity> entities;
  std::span<const uint8_t> watched = {};  // sent behind the message's end (`kSvcWatched`)
};
template <class Records>
void write_snapshot(BitWriter& w, const SnapshotOut<Records>& to, const SnapshotOut<Records>* from,
                    int frames_back, std::span<const typename Records::Entity> baselines);

// THE MESSAGE LAST READ, WRITTEN AGAIN by the writers above from what the stream holds after it:
// the acknowledged command, the server commands it carried, its game state or snapshot, the end.
// Fed a message another program wrote, the bytes that come out are that message's own: the check
// that our writer and that program's agree. False for what cannot be written again: a snapshot
// that was thrown away (its base is not held), a download.
template <class Records>
bool rewrite_server_message(const ServerStream<Records>& stream, const MessageNews& news,
                            BitWriter& w);

// The parts of a message that hold no record, shared by every game's instantiation.
namespace server_message_detail {
bool fail(std::string& error, std::string what);
// `commands` holds a power of two of them; a config string's index stops at `strings`' size.
void read_command(int32_t& command_sequence, std::span<std::string> commands, BitReader& r,
                  MessageNews& news);
bool read_config_string(std::vector<std::string>& strings, size_t& chars, BitReader& r,
                        std::string& error);
bool read_download(BitReader& r, MessageNews& news, std::string& error);
}  // namespace server_message_detail

}  // namespace ge::gen3
