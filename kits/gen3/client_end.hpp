// A CLIENT END: the protocol side of a client, with no game in it and no socket. Datagrams come
// in through `client_receive` and go out through the `send` it was started with; what the server
// sent is kept in `stream` (server_message.hpp) and told as EVENTS.
//
// ITS WAY IN (oob.hpp has the packets), each step repeated every `resend_ms` until answered:
//
//   idle        nothing to do
//   asking      `getchallenge` is out
//   connecting  it has the challenge; `connect` with its info is out
//   connected   the server opened a channel: an empty message a second until the level comes
//   primed      the game state is here; the game loads, and its first move says "ready"
//   active      a snapshot made for a client in the game has come
//
// A MESSAGE OUT (client_message.hpp) names the level's id, the newest server message and server
// command it has, repeats every command of its own the server has not acknowledged, and carries
// the newest moves: every move since the message sent `packet_repeats` messages ago, so a lost
// message loses no move. A new game state starts the moves afresh: those made before it are
// forgotten and never sent again, since the level's clock may have gone back. It asks for deltas
// only while the newest server message was a snapshot it could use.
//
// SERVER COMMANDS are told once each, in order. Two the end acts on itself: `disconnect` (the
// server dropped us) and a config string's change (`cs`, or its pieces `bcs0` `bcs1` `bcs2`),
// which it writes into the game state it holds, the level's id with it.
//
// A STRANGER'S WORD IS NOT TAKEN. Answers to the handshake count only from the host asked, and a
// connectionless `disconnect` only from the server's own address after three seconds of its
// silence (a server that no longer knows us says nothing else).
//
// THE GAME comes in as `G`, as for the server end (server_end.hpp): its `Records` (the player's
// with `int32_t command_time`, the newest move it has run), its `Command` (with `int32_t
// server_time`), `kProtocol` and `write_command_keyed(BitWriter&, uint32_t key,
// const Command& from, const Command& to)`, and optionally `kConnectPacked` (false: its connect
// goes as plain text; absent: packed). The templates are defined in client_end_impl.hpp: a
// game includes it in one file and instantiates them.
//
// ge:summary A client end: the handshake's steps, messages out with moves repeated, the server's
// ge:summary stream in, events, a recording of what it plays, over a game's records and move
// ge:keywords client-end clientend handshake getchallenge connect primed active usercmd
// ge:keywords client_record client_record_stop recording mid-match packet-repeats reliable
// ge:keywords client-command server-command config-string disconnect client_connect
// ge:keywords client_receive client_move client_command client_fetch
// ge:skill gen3 net
// ge:test tests/gen3_client_end_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/channel.hpp"
#include "gen3/packs.hpp"
#include "gen3/server_end.hpp"
#include "gen3/server_message.hpp"
#include "net/address.hpp"

namespace ge::gen3 {

inline constexpr int kMovesHeld = 64;  // a client's newest moves

enum class ClientStage : uint8_t { idle, asking, connecting, connected, primed, active };
const char* client_stage_name(ClientStage s);

struct ClientConfig {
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
  // The packs this client plays out of (packs.hpp), for a server that checks them; each
  // one `wanted` is named in the proof as read from.
  PackList packs;
  // The packs for the game folder the level's system info names (a server's mod, known only once
  // its game state is here), put in `packs` before the proof is written; none: `packs` stands.
  std::function<void(std::string_view system_info, PackList& packs)> packs_for;
  // The proof a server that checks packs waits for is sent by `client_prove` alone, not as the
  // level is told: an owner that may fetch packs first would be put out for the ones it lacks.
  bool prove_later = false;
};

struct ClientEvent {
  enum class Kind : uint8_t {
    refused,     // the server answered the handshake with words (`text`); the end keeps asking
    game_state,  // a level's game state is in `stream.game`
    snapshot,    // `stream.newest` is new
    command,     // a server command (`text`, its `sequence`)
    dropped,     // the connection is over; `text` says why
    fetched,     // the file asked for with `client_fetch` is whole in `fetch.bytes`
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

// A RECORDING OF WHAT THE END PLAYS, in the generation's own format (blocks of a sequence, a length
// and one server message; a game's recording reader reads it). It opens with a game
// state: the next one to come when none is held yet, else one written from what the end holds
// now. After a written one the server's snapshots are deltas from messages the file lacks, so
// the end asks for whole snapshots and keeps nothing until the first whole one comes.
struct ClientRecording {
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

template <class G>
struct ClientEnd {
  ClientConfig config;
  Send send;
  ClientRecording recording;
  // When set: every server message as it came, unmasked, before it is read (a recording's
  // blocks are these).
  std::function<void(int32_t sequence, std::span<const uint8_t> message)> on_message;
  ClientStage stage = ClientStage::idle;
  ge::net::Address server;
  int32_t challenge = 0;
  std::string offered;  // the word after the challenge's number ("": none came)
  int32_t step_ms = 0;  // when the handshake's step was last sent
  int tries = 0;
  Channel channel = channel_with(kMessageBytesOf<typename G::Records>);

  ServerStream<typename G::Records> stream;  // what the server sent
  int32_t server_id = 0;                     // the level's id, off its system info
  bool proof_owed = false;                   // the level told waits for `client_prove`
  int32_t server_message = 0;                // the newest server message read
  int32_t last_packet_ms = 0;
  int32_t piece_ms = 0;  // when a piece of a message still short of its end last came

  // Our commands, by sequence; the server's acknowledgement is `stream.command_acknowledged`.
  std::array<std::string, kReliableCommandsOf<typename G::Records>> commands;
  int32_t command_sequence = 0;
  std::array<typename G::Command, kMovesHeld> moves = {};
  int32_t move_number = 0;
  int32_t moves_before = 0;  // the last move made before this game state: none so far goes again
  struct Sent {
    int32_t move_number = 0;
    int32_t ms = 0;
  };
  std::array<Sent, kSnapshotBackup> sent = {};  // by our message's sequence
  int32_t last_send_ms = 0;
  // The round trip as this end measures it: from the newest of our messages whose moves the
  // newest snapshot's player has run, to that snapshot's arrival. 999 when none of the kept
  // ones fits.
  int32_t ping_ms = 999;
  std::string long_string;  // a long config string's pieces so far

  std::vector<ClientEvent> events;
  // Lines for the player's console the owner takes: packets that came out of turn and were
  // ignored, snapshots thrown away, and what `show_net` and `show_send` ask for.
  std::vector<std::string> notes;
  uint64_t messages_in = 0, messages_out = 0, moves_out = 0, snapshots = 0, snapshots_delta = 0,
           snapshots_thrown = 0, game_states = 0, bytes_in = 0, bytes_out = 0;
  // A file coming down the connection (`client_fetch`).
  struct Fetch {
    std::string name;  // empty: none
    std::vector<uint8_t> bytes;
    int32_t size = -1;  // the file's, once block 0 came
    int32_t block = 0;  // the next block awaited
  } fetch;
  // Parts behind this end's next message (tail.hpp), for a server that said it reads them; and what
  // the recording keeps behind the next server message (what its maker said himself).
  std::vector<uint8_t> tail, kept_tail;
  uint64_t command_sends = 0;  // our commands written into messages, every repeat counted
};

template <class G>
void client_start(ClientEnd<G>& end, const ClientConfig& config, Send send);
// Start the way in to `server`.
template <class G>
void client_connect(ClientEnd<G>& end, const ge::net::Address& server, int32_t now_ms);
template <class G>
void client_receive(ClientEnd<G>& end, const ge::net::Address& from,
                    std::span<const uint8_t> datagram, int32_t now_ms);
// Once a client frame: the handshake's step sent again when due, the idle message of a client
// connected but without a level, the server's silence timed.
template <class G>
void client_frame(ClientEnd<G>& end, int32_t now_ms);
// One frame's move, once primed: kept, and sent with the next message the pace allows.
template <class G>
void client_move(ClientEnd<G>& end, const typename G::Command& move, int32_t now_ms);
// A message with no new move (the menu's stand): the moves not yet answered and the commands
// still owed ride again, at most cl_maxpackets a second, so the server hears the window.
template <class G>
void client_idle(ClientEnd<G>& end, int32_t now_ms);
// A command to the server, sent with the next message and repeated until acknowledged.
template <class G>
void client_command(ClientEnd<G>& end, std::string_view text);
// The proof owed for the level told (`ClientConfig::prove_later`), made of the packs held now.
// Nothing when none is owed. No move may go before it: the server would put the player out.
template <class G>
void client_prove(ClientEnd<G>& end) {
  if (!end.proof_owed) return;
  end.proof_owed = false;
  const std::string& system = end.stream.game.strings[size_t(kCsSystemInfo)];
  if (end.config.packs_for) end.config.packs_for(system, end.config.packs);
  client_command(end, pure_claim(packs_listed(end.config.packs, system),
                                 end.stream.game.checksum_feed, end.server_id));
}
// Ask the server for the pack `name` ("baseq3/arena.pk3", from `q3_packs_missing`): its
// blocks are acknowledged as they come, and an event says when it is whole or refused. One at
// a time; once every pack is in, the command "donedl" asks for the level again.
template <class G>
void client_fetch(ClientEnd<G>& end, std::string_view name);
// ClientRecording starts (again from nothing when one runs), and stops: the end mark is appended
// and `recording.bytes` holds what is left to keep.
template <class G>
void client_record(ClientEnd<G>& end);
template <class G>
void client_record_stop(ClientEnd<G>& end);

// New info: kept for the next connect, and told to the server when connected.
template <class G>
void client_set_info(ClientEnd<G>& end, std::string_view info);
// Leave: the server is told three times over, and the end is idle.
template <class G>
void client_disconnect(ClientEnd<G>& end, int32_t now_ms);

}  // namespace ge::gen3
