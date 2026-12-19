// QUAKE III ARENA'S CLIENT END: the protocol side of a client, with no game in it and no socket.
// Datagrams come in through `q3_client_receive` and go out through the `send` it was started
// with; what the server sent is kept in `stream` (gen3/server_message.hpp) and told as EVENTS.
//
// ITS WAY IN (q3_oob.hpp has the packets), each step repeated every `resend_ms` until answered:
//
//   idle        nothing to do
//   asking      `getchallenge` is out
//   connecting  it has the challenge; `connect` with its info is out
//   connected   the server opened a channel: an empty message a second until the level comes
//   primed      the game state is here; the game loads, and its first move says "ready"
//   active      a snapshot made for a client in the game has come
//
// A MESSAGE OUT (q3_client_message.hpp) names the level's id, the newest server message and
// server command it has, repeats every command of its own the server has not acknowledged, and
// carries the newest moves: every move since the message sent `packet_repeats` messages ago, so
// a lost message loses no move. It asks for deltas only while the newest server message was a
// snapshot it could use.
//
// SERVER COMMANDS are told once each, in order. Two the end acts on itself: `disconnect` (the
// server dropped us) and a config string's change (`cs`, or its pieces `bcs0` `bcs1` `bcs2`),
// which it writes into the game state it holds, the level's id with it.
//
// A STRANGER'S WORD IS NOT TAKEN. Answers to the handshake count only from the host asked, and a
// connectionless `disconnect` only from the server's own address after three seconds of its
// silence (a server that no longer knows us says nothing else).
//
// ge:summary Quake III Arena's client end: the handshake's steps, messages out with moves
// ge:summary repeated, the server's stream in, events
// ge:keywords q3 client-end q3clientend handshake getchallenge connect primed active usercmd
// ge:keywords q3_client_record q3_client_record_stop q3recording record dm_68 mid-match
// ge:keywords packet-repeats reliable client-command server-command config-string disconnect
// ge:keywords q3_client_connect q3_client_receive q3_client_move q3_client_command protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/channel.hpp"
#include "net/address.hpp"
#include "shooters_edge/q3/net/q3_net_server.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"

namespace shooters_edge::net {

constexpr int kQ3MovesHeld = 64;  // a client's newest moves

enum class Q3ClientStage : uint8_t { idle, asking, connecting, connected, primed, active };
const char* q3_client_stage_name(Q3ClientStage s);

struct Q3ClientConfig {
  uint16_t qport = 0;  // names this client's channel to the server
  std::string info;    // `\name\...\rate\...\snaps\...`
  int32_t resend_ms = 3000;
  int32_t timeout_ms = 200000;  // a server's silence that ends the connection
  int max_packets = 30;         // messages a second at most while in the game
  int packet_repeats = 1;       // messages each move rides beside its own (0 to 5)
  bool no_delta = false;        // always ask for whole snapshots
  // The connection watched, in `notes`: each server message read (1: its size; 2: what it
  // carried; 3: its entities too), each message sent.
  int show_net = 0;
  bool show_send = false;
  bool show_drop = false;  // a snapshot thrown away is named there too
  std::string ask;         // a word after the challenge request's own ("": a plain request)
  // The packs this client plays out of (q3_packs.hpp), for a server that checks them; each
  // one `wanted` is named in the proof as read from.
  ge::gen3::PackList packs;
};

struct Q3ClientEvent {
  enum class Kind : uint8_t {
    refused,     // the server answered the handshake with words (`text`); the end keeps asking
    game_state,  // a level's game state is in `stream.game`
    snapshot,    // `stream.newest` is new
    command,     // a server command (`text`, its `sequence`)
    dropped,     // the connection is over; `text` says why
    fetched,     // the file asked for with `q3_client_fetch` is whole in `fetch.bytes`
    unfetched,   // the server will not send it; `text` says why
    printed,     // words from the server past the handshake (`text`): a remote console's answer
  };
  Kind kind = Kind::command;
  std::string text;
  int32_t sequence = 0;
  // A drop this end broke off itself (a message it could not read, its commands overflowing),
  // which the window tells between two rows of stars; a server's own goodbye and a timeout are not.
  bool broken = false;
};

// A RECORDING OF WHAT THE END PLAYS, in the game's own format (`.dm_68`: blocks of a sequence, a
// length and one server message; q3/client/q3_demo_dm68.hpp reads it). It opens with a game
// state: the next one to come when none is held yet, else one written from what the end holds
// now. After a written one the server's snapshots are deltas from messages the file lacks, so
// the end asks for whole snapshots and keeps nothing until the first whole one comes.
struct Q3Recording {
  enum class Stage : uint8_t { off, await_state, await_whole, running };
  Stage stage = Stage::off;
  // Appended to block by block; whoever keeps the file may take what is here and clear it
  // between calls (a block is never left half written).
  std::vector<uint8_t> bytes;
  int64_t blocks = 0;
  // Where in `bytes` the newest game state's block begins (-1: none since the taker last set it
  // so): a level's first byte, for a keeper that lets older levels go.
  int64_t state_at = -1;
};

struct Q3ClientEnd {
  Q3ClientConfig config;
  Q3Send send;
  Q3Recording recording;
  // When set: every server message as it came, unmasked, before it is read (a recording's
  // blocks are these: q3/client/q3_demo_dm68.hpp).
  std::function<void(int32_t sequence, std::span<const uint8_t> message)> on_message;
  Q3ClientStage stage = Q3ClientStage::idle;
  ge::net::Address server;
  int32_t challenge = 0;
  std::string offered;  // the word after the challenge's number ("": none came)
  int32_t step_ms = 0;  // when the handshake's step was last sent
  int tries = 0;
  ge::gen3::Channel channel;

  Q3ServerStream stream;       // what the server sent
  int32_t server_id = 0;       // the level's id, off its system info
  int32_t server_message = 0;  // the newest server message read
  int32_t last_packet_ms = 0;

  // Our commands, by sequence; the server's acknowledgement is `stream.command_acknowledged`.
  std::array<std::string, ge::gen3::kReliableCommands> commands;
  int32_t command_sequence = 0;
  std::array<Q3Command, kQ3MovesHeld> moves = {};
  int32_t move_number = 0;
  struct Sent {
    int32_t move_number = 0;
    int32_t ms = 0;
  };
  std::array<Sent, ge::gen3::kSnapshotBackup> sent = {};  // by our message's sequence
  int32_t last_send_ms = 0;
  // The round trip as this end measures it: from the newest of our messages whose moves the
  // newest snapshot's player has run, to that snapshot's arrival. 999 when none of the kept
  // ones fits.
  int32_t ping_ms = 999;
  std::string long_string;  // a long config string's pieces so far

  std::vector<Q3ClientEvent> events;
  // Lines for the player's console the owner takes: packets that came out of turn and were
  // ignored, snapshots thrown away, and what `show_net` and `show_send` ask for.
  std::vector<std::string> notes;
  uint64_t messages_in = 0, messages_out = 0, moves_out = 0, snapshots = 0, snapshots_delta = 0,
           snapshots_thrown = 0, game_states = 0, bytes_in = 0, bytes_out = 0;
  // A file coming down the connection (`q3_client_fetch`).
  struct Fetch {
    std::string name;  // empty: none
    std::vector<uint8_t> bytes;
    int32_t size = -1;  // the file's, once block 0 came
    int32_t block = 0;  // the next block awaited
  } fetch;
  uint64_t command_sends = 0;  // our commands written into messages, every repeat counted
};

void q3_client_start(Q3ClientEnd& end, const Q3ClientConfig& config, Q3Send send);
// Start the way in to `server`.
void q3_client_connect(Q3ClientEnd& end, const ge::net::Address& server, int32_t now_ms);
void q3_client_receive(Q3ClientEnd& end, const ge::net::Address& from,
                       std::span<const uint8_t> datagram, int32_t now_ms);
// Once a client frame: the handshake's step sent again when due, the idle message of a client
// connected but without a level, the server's silence timed.
void q3_client_frame(Q3ClientEnd& end, int32_t now_ms);
// One frame's move, once primed: kept, and sent with the next message the pace allows.
void q3_client_move(Q3ClientEnd& end, const Q3Command& move, int32_t now_ms);
// A message with no new move (the menu's stand): the moves not yet answered and the commands
// still owed ride again, at most cl_maxpackets a second, so the server hears the window.
void q3_client_idle(Q3ClientEnd& end, int32_t now_ms);
// A command to the server, sent with the next message and repeated until acknowledged.
void q3_client_command(Q3ClientEnd& end, std::string_view text);
// Ask the server for the pack `name` ("baseq3/arena.pk3", from `q3_packs_missing`): its
// blocks are acknowledged as they come, and an event says when it is whole or refused. One at
// a time; once every pack is in, the command "donedl" asks for the level again.
void q3_client_fetch(Q3ClientEnd& end, std::string_view name);
// Recording starts (again from nothing when one runs), and stops: the end mark is appended and
// `recording.bytes` holds what is left to keep.
void q3_client_record(Q3ClientEnd& end);
void q3_client_record_stop(Q3ClientEnd& end);

// New info: kept for the next connect, and told to the server when connected.
void q3_client_set_info(Q3ClientEnd& end, std::string_view info);
// Leave: the server is told three times over, and the end is idle.
void q3_client_disconnect(Q3ClientEnd& end, int32_t now_ms);

}  // namespace shooters_edge::net
