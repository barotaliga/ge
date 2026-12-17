// QUAKE III ARENA'S RECORDING (`.dm_68`, and `.dm_66` and `.dm_67`, the same bytes) READ: a
// client's recording of the server messages it received, which the window plays; our client end
// writes one of what it plays (q3/net/q3_net_client.hpp § A RECORDING OF WHAT THE END PLAYS).
//
// THE FILE is blocks: an i32 message sequence, an i32 length, and that many bytes of one server
// message (q3/server/q3_server_message.hpp) from its acknowledged-command word on. A length of -1
// ends it (the sequence before it -1 too); so does the file's end at a block's edge. A file that
// stops inside a block was CUT (a crash while recording): everything before the cut plays, and the
// reader says so. The first block holds the game state as the recording client knew it; the
// snapshots follow, the first one whole, the rest deltas by message sequence exactly as they came
// over the network, lost messages and all.
//
// ge:summary Quake III Arena's recording format read: blocks of server messages into a stream
// ge:keywords q3 demo dm_68 dm_66 dm_67 recording is_q3_demo q3_demo_next q3demoreader block
// ge:keywords truncated cut game-state snapshots q3_demo_append q3_demo_end fixture
// ge:keywords q3_demo_facts q3demofacts digest mapname
// ge:skill shooter replay net
// ge:test tests/shooters_edge_q3_demo_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/q3/server/q3_server_message.hpp"

namespace shooters_edge::client {

// Whether `bytes` opens as one: a first block of a sane length whose message leads to a game
// state (the rest may still be on its way).
bool is_q3_demo(std::span<const uint8_t> bytes);

// A recording being read: `file` is the caller's and outlives the reader.
struct Q3DemoReader {
  std::span<const uint8_t> file;
  size_t at = 0;
  net::Q3ServerStream stream;
  net::Q3MessageNews news;   // what the last message brought
  int32_t sequence = 0;      // the last message's
  size_t message_bytes = 0;  // and its length
  int32_t blocks = 0;        // messages read so far
  bool cut = false;          // the file stopped inside a block
  bool marked = false;       // the recording's end mark was read (not just the bytes run out)
};

enum class Q3DemoRead : uint8_t { message, end, error };
// The next block read into `d.stream` (`d.news` says what it brought); `end` at the end mark, the
// file's end or a cut; `error` with what is wrong and where for a block that is not a message.
Q3DemoRead q3_demo_next(Q3DemoReader& d, std::string& error);

// A recording's facts, from reading it whole.
struct Q3DemoFacts {
  std::string map;     // the server info's `mapname`
  int32_t client = 0;  // the recording player's number
  int32_t messages = 0;
  int32_t game_states = 0;
  int32_t snapshots = 0;  // the valid ones
  int32_t unusable = 0;   // snapshots whose base was not held (a message was lost before them)
  int32_t commands = 0;   // server commands
  int32_t first_time = 0, last_time = 0;  // the first and last valid snapshot's server time, ms
  int32_t most_entities = 0;              // in one snapshot
  int64_t entities = 0;                   // over every valid snapshot
  bool cut = false;
  // Of every valid snapshot (its time, flags, areas, player state and entities) and every server
  // command, in the order read: FNV-1a, 64 bits.
  uint64_t digest = 0;
};
bool q3_demo_facts(std::span<const uint8_t> file, Q3DemoFacts& out, std::string& error);

// A recording built block by block: the tests' fixtures and the labs'. `q3_demo_end` writes the
// end mark.
void q3_demo_append(std::vector<uint8_t>& file, int32_t sequence, std::span<const uint8_t> message);
void q3_demo_end(std::vector<uint8_t>& file);

}  // namespace shooters_edge::client
