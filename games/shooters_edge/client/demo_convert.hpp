// A RECORDED GAME CONVERTED FROM ONE DEMO FORMAT TO ANOTHER, AS IT IS READ: a stream that takes
// the source format's bytes in whatever pieces they arrive (a whole file, a growing file, a live
// stream) and gives back the target format's bytes frame by frame, so a broadcast can serve a
// recording in a format its viewers play (the TV's `--demo`) and `demos convert <in> <out>`
// (cli/spec.cpp) writes a file. demo.hpp's formats are the formats here.
//
// THE CALLS: `convert_begin` names the two formats and the options; `convert_feed` hands over the
// next source bytes; `convert_take` appends to `out` the target bytes of every source frame
// completed so far, always whole records or blocks of the target (never half of one), the
// level's signon first; `convert_end` says the source has ended, so the last frame is given and,
// unless `ConvertOptions::no_end`, the target's end (a disconnect). A source that does not read
// stops the stream: `convert_take` returns false with the reason in `error`,
// and what was taken before stays good.
//
// EXACT WHERE THE TARGET HOLDS IT. What both formats carry goes across unchanged: coordinates
// and angles keep their bytes, the lists, the baselines, the statics, the light styles, the
// sounds, the prints, the centre messages, the frags, the names and the colours. What the target
// has no place for is dropped and counted in `ConvertNotes::dropped`, one line a kind of message
// with its count, so the caller can say what was lost; what the target holds in another form is
// rewritten (`ConvertNotes::rewritten`). Which pairs exist: `convert_supported`.
//
// THE PAIRS:
// - SINGLE (`.dem`, protocol 15) TO MULTIVIEW (`.mvd`): demo_convert_single.cpp. The recorder's
//   own player is slot 0 (or his slot in a game of several), the other players are the slots
//   their entities are, every other entity is renumbered past the 32 player slots, a frame a
//   block that carries the server's time.
// - SINGLE TO CLIENT (the client recording, protocol 28 with no extension): the same reading of
//   the source (demo_convert_single.cpp), written by demo_convert_client.hpp for the oldest
//   clients: the recorder's view as the recording's player, whole entity lists of at most 64, a
//   command record a frame with the view's angles. The default for a recording of one view.
// - MULTIVIEW TO CLIENT (one player's view): demo_convert_multiview.cpp, written the same way.
//   The view is `ConvertOptions::pov` or `convert_set_pov`, chosen or changed at any frame: the
//   whole recording is read whether or not anyone watches, so a view starts with a whole signon
//   and a whole frame wherever it starts (a TV converts a view only while someone watches it).
// - CLIENT TO MULTIVIEW: demo_convert_recorded.cpp. A player's own recording in the form every
//   multiview player reads: every player he saw, his view from his commands, his status as his
//   stats, his own messages (a view set, a kick, damage) to him alone.
// - MULTIVIEW OR CLIENT TO SINGLE (`.dem`, one player's view, for the oldest single-player
//   client and current ones): demo_convert_single_out.hpp writes it; a multiview source is read by
//   demo_convert_multiview.cpp (the view as for a client recording), a client recording is made a
//   multiview recording first and read back riding its recorder. Sixteen player slots, a block a
//   frame with the view's angles, every entity in view a delta from its baseline.
// - SINGLE OF THE LARGER LIMITS (protocols 666 and 999) TO SINGLE (protocol 15):
//   demo_convert_single_wide.cpp, message by message; the two pairs above read their source
//   through it, so a 666 or 999 demo converts to a `.mvd` and a client recording too.
// - QUAKE II TO QUAKE II (`.dm2` to `.dm2`): q2_demo_convert.cpp. Any protocol the reader takes
//   (26 to 34) written as protocol 34, which every stock client and the TV's viewers take; a
//   protocol 34 recording comes back byte for byte.
//
// ge:summary Demo formats converted as they are read: a stream of source bytes in, target out
// ge:keywords demo-convert convert conversion transcode dem mvd client-recording dm2
// ge:keywords stream on-the-fly tv
// ge:keywords convert_begin convert_feed convert_take convert_end convert-notes dropped
// ge:keywords single-to-multiview multiview-to-client convert_set_pov pov format-name
// ge:keywords mvd-to-dem client-to-dem multiview-to-single
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_convert_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/q2/server/q2_wire.hpp"

namespace shooters_edge::client {

struct ConvertOptions {
  // The game folder the target's server data names (the multiplayer formats'): the folder a
  // player's client opens the recording's files from.
  std::string game = "id1";
  // Leave out the target's end (its disconnect): a broadcast that loops a recording starts it
  // again rather than ending it.
  bool no_end = false;
  // The view a conversion to one player's view rides (a multiview source's): a slot, -1 the
  // lowest slot playing, -2 none yet (nothing is written until `convert_set_pov` names one).
  int pov = -1;
  // A Quake II multiview source's view for the demo player only: after each frame, every player's
  // state the demo's scan and autotrack read (the game's own message, q2_demo_mvd2.hpp), which a
  // stock client could not play.
  bool player_stats = false;
  // A Quake II view's player state touched before it is written (a relay's view: its viewer's
  // layout bit, the frozen move that keeps a stock client from predicting): the type, the move's
  // flags and the 32 stats.
  std::function<void(int pov, uint8_t& type, uint16_t& flags, int16_t* stats)> touch_player;
  // A Quake II multiview view's player state touched from the recording's own observer's (the
  // recorder's spectator, slot `observer`) before `touch_player`, when the recording has one in
  // the game (a relay's `tv_statshack` and the frozen observer of an intermission).
  std::function<void(int pov, int observer, const server::Q2PlayerState& seen,
                     server::Q2PlayerState& p)>
      touch_observer;
  // A Quake II view's broadcast print touched before it is written (a relay's
  // `tv_filterversion`): its level and text.
  std::function<void(int level, std::string& text)> touch_print;
};

// What a conversion changed: each kind of message the target has no place for, with how many
// were dropped, and each rewritten into another form.
struct ConvertNotes {
  std::map<std::string, int64_t> dropped, rewritten;
  int64_t frames = 0;  // source frames converted
  int64_t levels = 0;  // levels started
};

struct DemoConvert;

// One pair's state (demo_convert_*.cpp): `step` reads what `c.in` holds of whole source frames
// (consuming them) and appends the target's bytes to `out`; at `c.ended` it gives the rest and the
// end. False with the reason and the next step in `error`.
struct ConvertStream {
  virtual ~ConvertStream() = default;
  virtual bool step(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) = 0;
  // A copy at the point it has read to; null when the pair cannot be copied.
  virtual std::unique_ptr<ConvertStream> clone() const { return nullptr; }
};

struct DemoConvert {
  DemoFormat from = DemoFormat::single, to = DemoFormat::multiview;
  ConvertOptions options;
  ConvertNotes notes;
  std::vector<uint8_t> in;  // source bytes fed and not yet read
  int recorder = -1;        // a source of one view: the slot it was recorded from, once read
  bool ended = false;       // convert_end was called
  bool failed = false;
  std::string error;
  std::unique_ptr<ConvertStream> stream;
};

// Whether `from` converts to `to`.
bool convert_supported(DemoFormat from, DemoFormat to);

// A stream from `from` to `to`. False with the reason when the pair is not one there is.
bool convert_begin(DemoConvert& c, DemoFormat from, DemoFormat to, const ConvertOptions& options,
                   std::string& error);
// The source's next bytes, any length.
void convert_feed(DemoConvert& c, std::span<const uint8_t> bytes);
// The source has ended: the next take gives the last frame and the target's end.
void convert_end(DemoConvert& c);
// The target's bytes of every source frame completed since the last take, appended to `out`.
// False with the reason in `error` when the source does not read.
bool convert_take(DemoConvert& c, std::vector<uint8_t>& out, std::string& error);
// The view a conversion to one player's view rides from the next frame on (`ConvertOptions::pov`):
// a view chosen or changed partway starts with a whole signon and a whole frame.
void convert_set_pov(DemoConvert& c, int slot);
// A second conversion `to` that has read what `from` has, so it goes on from the same frame (a
// relay's view of another player forked off the channel's reader). False when the pair cannot be
// copied (only the multiview recording's view to protocol 34 can).
bool convert_fork(const DemoConvert& from, DemoConvert& to);

// A whole recording converted at once: the source detected (open_demo's formats; packed and
// archived files unpacked first), then converted to `to`. False with the reason.
bool convert_demo(std::vector<uint8_t> bytes, DemoFormat to, const ConvertOptions& options,
                  std::vector<uint8_t>& out, ConvertNotes& notes, std::string& error);

// The format a file's name asks for (`.dem` single, the client recording's, `.mvd` multiview,
// `.dm2` Quake II; a packed name's `z` and a `.gz` taken off first). False when it names none.
bool format_of_name(const std::string& path, DemoFormat& out);
// The format's name for a player: "single-player demo (.dem)", ...
std::string format_words(DemoFormat f);

// --- the pairs (demo_convert_*.cpp) ---
std::unique_ptr<ConvertStream> single_to_multiview_stream();
std::unique_ptr<ConvertStream> single_to_client_stream();
// A single-player demo's levels of the larger limits (666, 999) rewritten as protocol 15, a level
// already in 15 as it is (demo_convert_single_wide.cpp); the single converters read through it.
std::unique_ptr<ConvertStream> single_to_15_stream();
std::unique_ptr<ConvertStream> q2_to_34_stream();
// One block of an extended Quake II recording (3434 to 3436), its messages `spans` already read
// into `d`, rewritten as protocol 34's blocks (q2_demo_convert_ext.cpp). False with the reason.
bool extended_block_to_34(const Demo& d, std::span<const uint8_t> body,
                          const std::vector<DemoSpan>& spans, ConvertNotes& notes,
                          std::vector<std::vector<uint8_t>>& blocks, std::string& error);
std::unique_ptr<ConvertStream> multiview_to_client_stream();
// Quake II's multiview recording (.mvd2) as one player's view, protocol 34 (q2_demo_mvd2.cpp).
std::unique_ptr<ConvertStream> mvd2_to_q2_stream();
// A Quake II recording of one view to a multiview recording (.mvd2), its source made protocol 34
// first (q2_demo_convert_mvd2.cpp).
std::unique_ptr<ConvertStream> q2_to_mvd2_stream();
std::unique_ptr<ConvertStream> client_to_multiview_stream();
std::unique_ptr<ConvertStream> multiview_to_single_stream();
// A client recording to a single-player demo: made a multiview recording first, then read back
// riding the recorder (demo_convert.cpp).
std::unique_ptr<ConvertStream> client_to_single_stream();

}  // namespace shooters_edge::client
