// RECORDING A MULTIPLAYER GAME, WITH ITS VOICES: the two recordings the QuakeWorld protocol's demos
// are (client/demos/demo.hpp reads them back), written by our own client and our own server, each
// either plain or in its voice format (`.qwdv`, `.mvdv`: the voice header, then the base format
// with the voice messages kept).
//
// THE CLIENT'S RECORDING (`ClientRecorder`, on a QwClientEnd's `record`): every packet as the
// client received it (the channel's 8-byte header, then its messages), stamped with the network's
// time, and every command the client sent (the command struct and the view's angles, which a
// reader's eye takes). So it holds what this player was sent and nothing more: in voice format,
// the voices the server routed to him (his team's: qw_server.hpp's `voice_route`), and his
// own, which the server never sends back, spliced in as he spoke (a voice message with his own slot
// in the next packet's record). A plain recording leaves every voice message out, so a player that
// knows only the plain format reads it.
//
// THE SERVER'S MULTIVIEW RECORDING (`MultiviewRecorder`, on a QwServer's `mvd`): the game as a
// client that sees everything would get it. The signon once (the server data with the server's time
// where a client's would have its slot, the model and sound lists, the baselines, the statics and
// static sounds), then a frame a server frame: the milliseconds since the last frame (at least 1,
// at most 255), every playing player in the recorder's own player form (all his fields, every
// frame), the whole entity list (no deltas: a recording is read from its start), each player's
// stats that changed as a stats record of his, and the frame's events: what the mod sent to
// everyone as an `all` record, to some as a `multiple` record with their mask, to one as a
// `single`. In voice format, every voice message the server relayed, whoever it was routed to, as
// an `all` record: a multiview recording hears every team. `mvd_stop` ends it with a disconnect.
//
// PACKED (a zstd level over 0 at the start; record_cvars.hpp's `demo_pack` and `demo_pack_level`
// give it): the same bytes, given as they are written to a zstd stream (engine/vfs/zstd.hpp), so
// `bytes` holds only what the next record call has not yet fed and `pack.out` the packed file so
// far; the stream is flushed every `kPackFlushBytes` of recording, so a file saved from `pack.out`
// mid-match (or left by a crash) plays to the last flush. `record_stop` and `mvd_stop` end the
// stream and leave the whole packed file in `bytes`, which unpacks to exactly the plain recording's
// bytes (client/demos/demo.hpp's `packed_extension` names it: `.qwdz`, `.mvdz`, `.qwdvz`,
// `.mvdvz`).
//
// Nothing reads a clock but the server's and the network's, so a session over the simulated
// network records the same bytes every run.
//
// ge:summary Our client's and server's recordings, plain or with voice (.qwdv, .mvdv)
// ge:keywords record recorder client-recording multiview mvd mvdv qwdv voice-format demo-record
// ge:keywords own-voice team-voice signon packet command stats events mvd_frame mvd_stop
// ge:keywords packed zstd qwdz mvdz qwdvz mvdvz record_stop flush live-stream mvd_print
// ge:keywords mvd_player_view player-view
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_record_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::net {

struct QwServer;

// A packed recording's stream is flushed after this many plain bytes (about half a minute of a
// four-player match).
inline constexpr int64_t kPackFlushBytes = int64_t{1} << 20;

// A packet received at `time`: its channel header and its messages, each a span of the payload.
// Voice messages are dropped from a plain recording (kept when `live`); own voice is appended to a
// voice one. The game's own named effects are dropped unless `live`.
struct ClientRecorder;
void record_packet(ClientRecorder& r, double time, std::span<const uint8_t> header,
                   std::span<const uint8_t> payload,
                   std::span<const std::pair<size_t, size_t>> messages);
// A command sent at `time`.
void record_command(ClientRecorder& r, double time, const sh::MoveCmd& cmd);
// The recorder's own voice, as the server would have sent it: `slot` the recorder's.
void record_own_voice(ClientRecorder& r, int slot, const ClcMsg& m);

// What a client records through: the calls below, kept on the recorder so the client
// (qw_client.hpp) calls them through it and links no recording code of its own: a program that
// never records (the standalone bots) links none.
struct ClientRecorder {
  void (*on_packet)(ClientRecorder& r, double time, std::span<const uint8_t> header,
                    std::span<const uint8_t> payload,
                    std::span<const std::pair<size_t, size_t>> messages) = &record_packet;
  void (*on_command)(ClientRecorder& r, double time, const sh::MoveCmd& cmd) = &record_command;
  void (*on_own_voice)(ClientRecorder& r, int slot, const ClcMsg& m) = &record_own_voice;
  bool voice = false;  // the voice format: the header, voice kept, own voice spliced in
  // A recording our own reader reads at once (the remote view's), never a file: the game's own
  // named effects (svc ge_point, ge_trail) and the voices relayed kept, with no voice header and
  // the recorder's own voice left out (the player does not hear himself).
  bool live = false;
  bool packed = false;  // the packed form (above)
  std::vector<uint8_t>
      bytes;                 // the file so far (packed: the bytes not yet fed; whole once stopped)
  ge::vfs::ZstdStream pack;  // packed: the stream and its output
  int64_t plain = 0, flushed_at = 0;  // packed: plain bytes fed, and at the last flush
  std::vector<uint8_t> own;           // own voice messages for the next packet's record
  // When the recording began (classic/recorded_start.hpp), for the next packet with room for it.
  std::string start_line;
  int64_t packets = 0, commands = 0, voice_messages = 0, own_messages = 0, stripped = 0;
};

// A recording begun (the voice header written when `voice`), packed as it goes at zstd level
// `pack_level` (0: plain; record_cvars.hpp's `record_pack_level` reads the cvars).
void record_start(ClientRecorder& r, bool voice, int pack_level = 0);
// The recording ended: a packed one's stream ended, its whole file in `bytes`.
void record_stop(ClientRecorder& r);

struct MultiviewRecorder {
  bool voice = false;   // the voice format: the header and every voice relayed
  bool packed = false;  // the packed form (above)
  // A live stream to a relay (qw_qtv.hpp): the signon also stuffs the full server info and
  // the `skins` line a relay waits for before it feeds its viewers, and is cut into records under
  // the 8000 bytes a relay takes.
  bool stream = false;
  std::vector<uint8_t> bytes;         // the file so far (packed: as ClientRecorder's)
  ge::vfs::ZstdStream pack;           // packed: the stream and its output
  int64_t plain = 0, flushed_at = 0;  // packed: plain bytes fed, and at the last flush
  int spawncount = -1;                // the level the signon was written for (-1: none yet)
  // The extensions the level is recorded under: none, so the oldest viewer plays it, but for a
  // level of more than 255 models or 512 entities, whose numbers need the wide forms.
  Ext ext;
  int64_t written_ms = 0;              // the milliseconds the records' clock has summed
  double start_time = 0;               // the server's time at the signon
  int statics = 0, static_sounds = 0;  // written so far
  int32_t stats[32][kStats] = {};
  bool stats_known[32][kStats] = {};
  int frags[32] = {};  // each player's frags as last written (the scoreboard a viewer reads)
  bool frags_known[32] = {};
  std::string info[32];     // each slot's public user info as last written (name, team, colours)
  double team_told = -1e9;  // the server's time the team's lines were last written (a team game)
  struct Held {
    int kind = 6;  // all, multiple or single
    int target = 0;
    uint32_t mask = 0;
    std::vector<uint8_t> msg;
  };
  std::vector<Held> held;  // this frame's events, written after its players and entities
  int64_t frames = 0, events = 0, voice_messages = 0, dropped = 0;
};

// A recording begun (the voice header written when `voice`), packed as it goes at zstd level
// `pack_level` (0: plain); the signon follows at the next frame.
void mvd_start(MultiviewRecorder& r, bool voice, int pack_level = 0);
// The frame's events, read before the server routes them (qw_frame.cpp's route_events).
void mvd_events(QwServer& s, MultiviewRecorder& r);
// A voice message the server relayed (`m.ints`: the slot, the generation, the sequence).
void mvd_voice(MultiviewRecorder& r, const SvcMsg& m);
// A line printed to everyone, written with this frame's events (a relay's chat).
void mvd_print(MultiviewRecorder& r, int level, const std::string& text);
// The server frame just run: the signon when the level is new, then the frame.
void mvd_frame(QwServer& s, MultiviewRecorder& r);
// A player's view off the live server, the bytes a recording's viewer writes for the same slot
// at the same frame (qw_mv_state.hpp's `mv_view`): 0 for a slot nobody plays.
void mvd_player_view(const QwServer& s, int slot, std::vector<uint8_t>& out);
// The recording ended with a disconnect (a packed one's stream ended, its whole file in `bytes`).
void mvd_stop(MultiviewRecorder& r);

}  // namespace shooters_edge::net
