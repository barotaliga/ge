// A SERVER END: the protocol side of a server, with no game in it and no socket. Datagrams come
// in through `server_receive`, go out through the `send` it was started with, and what clients
// did comes back as EVENTS the game reads. The game hands it the level (the game state's strings
// and baselines), a snapshot for each client when one is due, and commands.
//
// A CLIENT'S WAY IN (oob.hpp has the packets):
//
//   free       the slot is nobody's
//   connected  its connect was taken: a channel is open, the client knows nothing of the level
//   primed     the game state was sent; the client is loading
//   active     its first move came: it is in the game and gets real snapshots
//   zombie     dropped; kept a short while so its last message can still reach it
//
// A challenge is handed to any address that asks and remembered; a connect is taken only with
// the challenge its address was given, the game's protocol number, and a free slot (or the slot
// the same client held: a reconnect, at most once in `reconnect_ms`). The game may refuse it with
// words (`admit`). Refusals go back as `print` packets. A connect already taken that comes again
// before anything else of that client's has is answered again and changes nothing: the answer
// was lost.
//
// THE GAME STATE goes out when a connected client's message shows it knows another level (its
// server id is not ours), and again whenever a client acknowledges messages past the game state
// yet still names the old id: it lost it. So too when it still names the old id two seconds
// after the game state went out, whatever it acknowledges: on a link losing in runs, the message
// it would acknowledge is as likely lost. A new level (`server_level`) sets every client back to
// connected, so each is sent the new one the same way.
//
// EVERY MESSAGE to a client starts with the last client command taken and repeats every server
// command the client has not acknowledged, so commands arrive once, in order, through any loss;
// 64 unacknowledged is a broken link and drops the client. Clients not active are sent an empty
// snapshot once a second for that alone.
//
// SNAPSHOTS. The game asks `server_snapshot_due` and hands over what the client sees; the end
// sends it as a delta from the snapshot the client last acknowledged with a move that asked for
// deltas, or whole when there is none, when that one is too old to be held, or when the client's
// own store of entities has since been written over. The pace is the client's `snaps` and `rate`.
// A message too long for one datagram goes in pieces, the rest at the rate's pace; nothing else
// is sent on that channel until the last is out. A client on the server's own network is not paced:
// it gets a piece a pass. On a line that swaps packets those come so close that a long game state
// never arrives whole, so one that has to be sent again goes a piece every kPieceGapMs.
//
// SINGLE PLAYER. A server running the game's single-player type (or with
// `single_player_active`) hands a challenge only to this machine (`this_machine`): the person who
// started it plays, nobody else finds or joins it.
//
// A CLIENT'S MESSAGE (client_message.hpp) is unmasked, its commands taken in order (a gap is a
// broken link), its moves read with the key both ends work out, the first move of a primed
// client putting it in the game. Moves already had, by their time, are skipped.
//
// THE GAME comes in as `G` (its contract is above `ServerEnd`); the templates are defined in
// server_end_impl.hpp: a game includes it in one file and instantiates them.
//
// ge:summary A server end: challenges, connects, slots, the game state, commands until
// ge:summary acknowledged, snapshots as deltas, client messages into events, over a game's records
// ge:keywords server-end serverend handshake challenge connect slot zombie primed active
// ge:keywords gamestate snapshot delta-base reliable server-command usercmd events rate snaps
// ge:keywords server_receive server_snapshot server_command server_drop rcon single-player-local
// ge:keywords this_machine on_own_network lan-force-rate private-clients word-pace flood-protect
// ge:keywords leave-line piece-gap packet-swap reorder
// ge:skill gen3 net
// ge:test tests/gen3_server_end_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "gen3/browse.hpp"
#include "gen3/channel.hpp"
#include "gen3/packs.hpp"
#include "gen3/server_message.hpp"
#include "net/address.hpp"

namespace ge::gen3 {

constexpr int kChallenges = 1024;       // addresses remembered between a challenge and a connect
constexpr int kSnapshotEntities = 256;  // the most entities one snapshot holds

enum class SlotState : uint8_t { free, zombie, connected, primed, active };
const char* slot_state_name(SlotState s);

// THE PACE OF TYPED WORDS (`flood_protect`): after a command of an active client's, the next is
// left out until `gap_ms` have passed. The words the end answers itself (its info, its packs'
// proof, leaving) are never left out, and start the wait. A game hands in the words of its own
// that are never left out either (`free`, a command's first word, any case).
struct WordPace {
  int32_t gap_ms = 1000;
  std::vector<std::string> free;
  bool free_starts_wait = true;  // a free word starts the wait for the next, as any other
};

struct ServerConfig {
  int max_clients = 8;          // 1 to the game's most
  uint32_t seed = 1;            // the challenges' stream: a host seeds it from what none can guess
  int32_t reconnect_ms = 3000;  // the least time between two connects of one client
  int32_t zombie_ms = 2000;     // how long a dropped client's slot is kept
  int32_t timeout_ms = 200000;  // silence that drops a client
  int32_t max_rate = 0;         // bytes a second at most, whatever a client asks (0: its own)
  // The ceiling while a client is sent a pack, in place of `max_rate`; its messages then go as fast
  // as that allows, whatever pace of snapshots it asks for. 0: no other ceiling, the usual pace.
  int32_t download_rate = 0;
  // The handshake's round trip (challenge out, connect in) a client must be within to be let
  // in, in milliseconds; 0: no limit. One on the server's own network is never held to them.
  int32_t min_ping = 0, max_ping = 0;
  bool flood_protect = true;  // an active client's commands for the game wait by `words`
  WordPace words;             // the game's to hand in
  // A client on the server's own network (a private or loopback address) is sent a snapshot
  // every frame, whatever rate and pace it asks for.
  bool lan_force_rate = true;
  // RESERVED SLOTS: the first `private_clients` slots are for clients whose info carries
  // `private_password` as its password; everyone else is seated after them, and a browser is told
  // the seats without them.
  int private_clients = 0;
  std::string private_password;
  // The channel watched: every datagram of a client's channel, in or out, noted in `channel_notes`
  // (show_packets); every gap and every datagram out of its order noted there (show_drop).
  bool show_packets = false, show_drop = false;
  // Each line every client is sent kept in `told_all` too, for the console of a server nobody
  // plays at; the host takes them.
  bool keep_told_all = false;
  int32_t pad_packets = 0;    // operations that do nothing added to every snapshot, to test rates
  std::string rcon_password;  // the remote console's; empty: none is offered
  int32_t rcon_gap_ms = 500;  // the least time between two remote console lines, whoever asks
  // The menu's single-player ladder is on: no challenge and no info ask is answered, as while
  // the server info's `g_gametype` is the single-player game (`getstatus` is held by that alone).
  bool single_player_active = false;
  // The game's own pairs in the short answer to a browser (`BrowseFacts::more`).
  std::vector<std::pair<std::string, std::string>> info_more;
};

// A remote console line that passed the password, for the host to run and answer
// (`server_rcon_answer`).
struct RconAsk {
  ge::net::Address from;
  std::string line;
};

// What a client did, for the game to read and clear.
enum class EventKind : uint8_t {
  connected,     // a slot was taken; `text` is the client's info
  info_changed,  // the client sent new info (`text`)
  began,         // its first move came: it is in the game (`move`)
  move,          // one move to run
  command,       // a command for the game (`text`)
  dropped,       // it left or was dropped; `text` says why
  tail,          // what an active client of ours said behind a message's end (`text`, tail.hpp)
};

template <class G>
struct ServerEvent {
  using Kind = EventKind;
  Kind kind = Kind::command;
  int slot = 0;
  std::string text;
  typename G::Command move = {};
};

// What one sent message's snapshot held: a later delta's base.
template <class Records>
struct SentFrame {
  int32_t message = -1;  // the message's sequence
  typename Records::Player player = {};
  uint8_t area_bytes = 0;
  uint8_t areas[kAreaBytes] = {};
  std::vector<typename Records::Entity> entities;
  int64_t entities_before = 0;  // entities sent to this client before these
  int32_t sent_ms = 0;
  int32_t acknowledged_ms = -1;  // when a move acknowledged it (the client's ping), or -1
  int32_t bytes = 0;
};

template <class G>
struct ServerSlot {
  SlotState state = SlotState::free;
  ge::net::Address address;
  Channel channel = channel_with(kMessageBytesOf<typename G::Records>);
  int32_t challenge = 0;
  int32_t mask =
      0;  // the number its messages are masked with: the challenge, or a front's (oob.hpp)
  std::string info;  // the client's info string
  std::string name;
  int32_t rate = 3000;        // bytes a second
  int32_t snapshot_ms = 50;   // the least time between its snapshots
  bool rate_delayed = false;  // its last message was held back by its rate
  // His score and ping as the game last said them, for a browser's status ask (a bot's slot,
  // free to the channel, holds its name, score and ping here too).
  int32_t score = 0, ping = 999;
  // On a pure server: whether it has answered this game state with its packs' proof, and
  // whether the proof held. A pack going down to it.
  bool pure_claimed = false, pure_proved = false;
  int32_t unproved_ms = -1;  // since when it moves on this game state without the proof; -1: not
  Sending sending;
  // Let go before it was ever in the level: what is still sent to it is marked as in the game all
  // the same (`server_drop`).
  bool dropped_early = false;

  // Server commands to it, by sequence.
  std::array<std::string, kReliableCommandsOf<typename G::Records>> commands;
  int32_t command_sequence = 0;      // the newest
  int32_t command_acknowledged = 0;  // the newest the client has
  // Its commands to us.
  int32_t client_command = 0;  // the last taken
  std::string client_command_text;
  int32_t next_command_ms = 0;  // flood protection

  int32_t message_acknowledged = 0;  // the newest of our messages it has
  int32_t delta_message = -1;        // the message its next snapshot may be a delta from; -1: none
  int32_t game_state_message = -1;   // the message that carried its game state
  int32_t game_state_ms = 0;         // when that went out (spaced: its last piece so far)
  int32_t game_state_level = 0;      // the server id it was for
  bool swaps_pieces = false;         // not paced, and a game state was lost: the next is spaced
  int32_t next_snapshot_ms = 0;
  // The game's time in the last snapshot the game filled for it, and when that went out: a
  // snapshot with nothing in it (to a client let go) goes on from there, never back.
  int32_t game_time_sent = 0, game_time_sent_ms = 0;
  bool game_time_known = false;
  int32_t next_piece_ms = 0;  // when the next piece of a message still going out may go
  int32_t last_packet_ms = 0;
  int32_t connected_ms = 0;
  typename G::Command last_move = {};
  std::array<SentFrame<typename G::Records>, kSnapshotBackup> frames;
  int64_t entities_sent = 0;
  // Parts that go behind its next snapshot (tail.hpp): its owner's to fill, for a client that said
  // it reads them.
  std::vector<uint8_t> tail;
  std::deque<std::vector<uint8_t>> waiting;  // messages behind one still going out in pieces

  uint64_t messages_in = 0, moves_in = 0, snapshots_whole = 0, snapshots_delta = 0, game_states = 0,
           bytes_out = 0, bytes_in = 0;
  uint64_t command_sends = 0;  // commands written into messages, every repeat counted
};

using Send = std::function<void(const ge::net::Address& to, std::span<const uint8_t> datagram)>;

// THE GAME comes in as `G`: its records (server_message.hpp) and what else the end must know:
//
//   using Records = ...;                         the entity and player records and their codecs
//   using Command = ...;                         a move; has `int32_t server_time`
//   static constexpr int kProtocol;              the number a connect must name
//   static constexpr int kMaxClients;            the most seats
//   static constexpr int kSinglePlayerGame;      the server info's `g_gametype` of single player
//   static bool stock_pack(std::string_view);    a pack of the game itself, never sent
//   static void read_command_keyed(BitReader&, uint32_t key, const Command& from, Command& to);
//   static constexpr bool kConnectPacked;        optional: false when its connect comes as plain
//                                                text, never unpacked (absent: packed)
//
// A challenge handed to an address, remembered until its connect.
struct ServerChallenge {
  ge::net::Address address;
  int32_t challenge = 0;
  int32_t ms = -1;  // when it was handed out; -1: never
  bool connected = false;
};

template <class G>
struct ServerEnd {
  ServerConfig config;
  Send send;
  // May this client take `slot`? Words to refuse it with, or nothing. Unset: everyone may.
  std::function<std::string(int slot, const std::string& info)> admit;
  // Words to add after a challenge's number for the client at `from`, which asked with `asked`
  // after its request's own word ("" for a client that asks plainly). Unset: none.
  std::function<std::string(const ge::net::Address& from, std::string_view asked)> offer;
  // Is this address known to be its sender's own, so a first connect is taken with a challenge the
  // server did not give (one in front of it did)? Unset: never.
  std::function<bool(const ge::net::Address& from)> vouched;
  // A player on this machine finds every open seat a bot's: the bot in `slot` (the last seat) let
  // go so the player takes it; true when it went. Unset: the player is turned away.
  std::function<bool(int slot)> make_room;
  // The line everyone reads when a client leaves or is dropped, in the game's words, its newline
  // with it. Unset: `<name>^7 <reason>`.
  std::function<std::string(std::string_view name, std::string_view reason)> leave_line;

  // The level: config strings and baselines (the game writes them; `server_set_string` once
  // clients are in), its id and what flips at each restart.
  GameState<typename G::Records> game;
  int32_t server_id = 1;  // never 0: a client that knows no level says 0
  int32_t restarted_server_id = 1;
  uint8_t snapshot_bit = 0;  // kSnapServerCount or 0

  std::vector<ServerSlot<G>> slots;
  uint64_t bots = 0;  // a bit a slot a bot of the server's own holds: never given to a client
  using Challenge = ServerChallenge;
  std::vector<Challenge> challenges;
  ge::core::Rng rng{1};
  std::vector<ServerEvent<G>> events;
  // Every message to a client as it goes on the channel, before it is masked (its sequence, its
  // bytes), and a client's connection ended: every player's own recording (a game's own
  // recordings). Unset: none. Set after `server_start`, which clears them.
  std::function<void(int slot, int32_t sequence, std::span<const uint8_t> message)> on_sent;
  std::function<void(int slot)> on_gone;

  // A browser's asks (browse.hpp): what is not in the server info, and the answers' bucket.
  std::string game_folder;
  bool pure = false;
  BrowseBucket browse;

  // The packs clients are told (packs.hpp; the host fills them before a level and writes
  // `packs_tell` into the system info), and the bytes of the pack a client names
  // ("baseq3/arena.pk3"), empty for one we do not hold. Unset: nothing is sent.
  PackList packs;
  std::function<std::span<const uint8_t>(std::string_view name)> pack_bytes;
  int32_t proof_level_id = 0;  // the id the level began under: a proof for one before is stale
  uint64_t packs_sent = 0, unpure = 0;

  // THE REMOTE CONSOLE: `rcon <password> <line>` out of band, from anyone. At most one is read
  // every `rcon_gap_ms`, the rest dropped unanswered; with no password set or a wrong one the
  // sender is told so in a `print`; a line that passed waits in `rcon_asked` for the host. Each
  // is noted for the server's own console in `rcon_notes` (the sender and the line, never the
  // password).
  std::vector<RconAsk> rcon_asked;
  std::vector<std::string> rcon_notes;
  int32_t rcon_ms = 0;     // when the last one was read
  bool rcon_read = false;  // one was
  uint64_t rcon_runs = 0, rcon_refused = 0;

  std::vector<std::string> told_all;       // config.keep_told_all; the host takes them
  std::vector<std::string> channel_notes;  // config.show_packets and show_drop; the host takes them
  // What the server's own console is told of its clients: each connect with the handshake's
  // round trip, a client that connects again, a pack's sending begun, finished or refused.
  std::vector<std::string> notes;
  int32_t now_ms = 0;  // the clock of the last frame

  uint64_t challenges_sent = 0, connects = 0, refused = 0, strangers = 0, damaged = 0;
};

// What a remote console line printed, back to its sender: `print` packets of at most
// kRconPacket bytes of text, whole lines where they fit; an empty answer still sends one.
inline constexpr size_t kRconPacket = 1000;
template <class G>
void server_rcon_answer(ServerEnd<G>& end, const ge::net::Address& to, std::string_view text);

template <class G>
void server_start(ServerEnd<G>& end, const ServerConfig& config, Send send);
// The seats changed while the end runs: fewer only while no client holds a slot past them (false
// with `error`, the slots as they were), more as free slots after the last.
template <class G>
bool server_set_seats(ServerEnd<G>& end, int seats, std::string& error);

// A new level under `server_id` (not 0, not the last one): `end.game` holds its strings and
// baselines already; every client in is set back to connected and will be sent it.
template <class G>
void server_level(ServerEnd<G>& end, int32_t server_id);
// The same level started over under a new id: clients stay in, and messages they wrote for the
// old id are ignored rather than answered with a game state. The caller then sets the system
// info's string to carry the new id.
template <class G>
void server_restart(ServerEnd<G>& end, int32_t server_id);

// What the end tells a browser of itself now (browse.hpp): off the server info, the slots
// and each client's (and each bot's) score and ping as the game last wrote them.
template <class G>
BrowseFacts server_browse_facts(const ServerEnd<G>& end);

// Whether `a` is this machine itself (127.0.0.0/8, or ::1).
bool this_machine(const ge::net::Address& a);
// Whether `a` is on the server's own network: a private, link-local or loopback address.
bool on_own_network(const ge::net::Address& a);

// The bytes a second `slot` is served at: what it asked for, held to `max_rate`; on the server's
// own network with `lan_force_rate`, kUnpacedRate, the figure that stands for no limit.
inline constexpr int32_t kUnpacedRate = 99999;
template <class G>
int32_t served_rate(const ServerEnd<G>& end, const ServerSlot<G>& slot) {
  if (end.config.lan_force_rate && on_own_network(slot.address)) return kUnpacedRate;
  const int32_t most = end.config.max_rate;
  return most > 0 ? std::min(slot.rate, std::max(1000, most)) : slot.rate;
}

// One datagram from `from` at the server's clock `now_ms`.
template <class G>
void server_receive(ServerEnd<G>& end, const ge::net::Address& from,
                    std::span<const uint8_t> datagram, int32_t now_ms);
// Once a server frame: pieces still to go out, the empty snapshots of clients not active, slots
// timed out or freed.
template <class G>
void server_frame(ServerEnd<G>& end, int32_t now_ms);

// Whether an active client is due a snapshot now.
template <class G>
bool server_snapshot_due(const ServerEnd<G>& end, int slot, int32_t now_ms);
// What `slot` sees, sent now: `snap.entities` in rising number order, at most
// kSnapshotEntities (more are left out); the end sets the flags.
template <class G>
void server_snapshot(ServerEnd<G>& end, int slot, const SnapshotOut<typename G::Records>& snap,
                     int32_t now_ms);

// A command to `slot`, or to every client primed or active for -1. It is sent with the client's
// next message and repeated until acknowledged.
template <class G>
void server_command(ServerEnd<G>& end, int slot, std::string_view text);
// A config string changed: kept for game states to come, and told to every client primed or
// active (in pieces when long) but the slots whose bits `not_to` holds.
template <class G>
void server_set_string(ServerEnd<G>& end, int index, std::string_view value, uint64_t not_to = 0);
// `slot` dropped with `reason`: everyone is told, it is told, and it stays a zombie a while. A
// client reads no command before its first snapshot of the level, and passes over one marked as not
// in the game yet: one let go before that is sent snapshots marked as in it, with nothing in them,
// so the reason carried with them is read.
template <class G>
void server_drop(ServerEnd<G>& end, int slot, std::string_view reason);

}  // namespace ge::gen3
