// A MATCH RECORDED BY THE SERVER, the same bytes a TV node broadcasts (docs/servers.md §
// Recording, docs/tv.md § The server as a source): any game on the server core that fills
// `ServerGame::tv_frame` and `tv_keyframe` is recorded as it runs, whole, not one player's view.
// After each server frame the game's frame bytes go into the stream's `frames` track; every
// `keyframe_seconds` a block opens with the game's whole state on the `keyframe` track and is the
// stream's keyframe, where a TV node starts a late viewer. A block is a second of frames. The
// stream keeps the players' input too, frame by frame on a `commands` track, when the game hands
// its commands over (`ServerGame::tv_commands`) and `sv_demo_inputs` is 1 (the default). The
// stream is a replay file version 2 (engine/replay/stream.hpp) whose new bytes (`record_fresh`)
// feed a TV node
// (`tv_feed`, node.hpp) as the server writes them, and whose whole is the match's file.
//
//   record_begin(src, server, error)   after server_open: the header, the first keyframe
//   every frame: server_frame(server); record_frame(src, server);
//                tv_feed(node, record_fresh(src), now_ms);
//   record_finish(src, server)         the last block and the trailer
//
// A stream that saw a match end closes with its report (the closing summary, docs/accounts.md §
// The match report), so the archive that keeps the file can join it to the hub's match.
//
// EVERY MATCH THAT ENDED while it ran is in the trailer too, under the word `metadata`: the demo
// metadata standard's own JSON (docs/demo-metadata, replay/metadata.hpp), with each match's place
// in the recording, its players and scores, and what the game adds (`ServerGame::demo_match`). The
// header's `start` is the date and time it began, when the server has a clock (`unix_us`).
//
// The header names the game by its binary, with the map, the seed, the server's name and the
// frame's length in microseconds in its meta. Times are the server's clock, so a run over the
// simulated network writes the same bytes every time.
//
// ge:summary A match recorded by the server: its frames and keyframes as a replay stream
// ge:keywords record recording server-record tv server-source broadcast record_begin record_frame
// ge:keywords tv_frame
// ge:keywords tv_keyframe record_fresh record_finish keyframe-seconds tv_commands sv_demo_inputs
// ge:keywords commands-track player-input matches demo-metadata demo_match start date
// ge:skill replay net
// ge:test tests/server_record_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "net/status.hpp"
#include "replay/metadata.hpp"
#include "replay/stream.hpp"
#include "server/server.hpp"

namespace ge::server {

// The commands track (replay/commands.hpp) is in the header only when the stream keeps the players'
// input, so a reader takes a chunk by its track and passes by one it does not know.
inline constexpr uint32_t kRecordKeyframeTrack = 1, kRecordFramesTrack = 2,
                          kRecordCommandsTrack = 3;
// The recording's own description so far, a chunk each time a match ends (replay/metadata_own.hpp).
inline constexpr uint32_t kRecordMetadataTrack = 4;

// Somebody on the server, as the recorder last saw them.
struct Seen {
  std::string raw;                    // the name as the game has it
  int64_t player = 0;                 // their number in `about`
  replay::metadata::Stretch stretch;  // the one that is open (`to_ms` -1: none yet)
};

struct Recording {
  int keyframe_seconds = 10;  // a keyframe block every this many seconds
  replay::StreamWriter writer;
  std::vector<uint8_t> bytes;  // the stream so far
  size_t fresh_at = 0;         // `bytes` already handed out
  int64_t per_block = 1;       // frames a block (a second's)
  int64_t in_block = 0;        // frames in the open block
  bool block_keyframe = false;
  bool commands = false;               // the stream keeps the players' input (the commands track)
  replay::CommandState command_state;  // each player's last command in the open block
  uint64_t command_bytes = 0, command_count = 0;
  bool open = false, finished = false;
  std::vector<uint8_t> scratch;
  uint64_t frame_bytes = 0, keyframe_bytes = 0, keyframes = 0;
  uint64_t reports_before = 0;   // the server's newest report's id when the stream began (0: none)
  uint64_t last_report = 0;      // the newest already in `about`
  int64_t first_ms = 0;          // the server's clock when it began
  replay::metadata::Demo about;  // every match that ended while it ran, where and how
  std::vector<Seen> here;        // who is on the server, for when each came and left
  int64_t looked_at = -1;        // the frame they were last looked for
  net::Status seen;              // ... and what the server said of the match then
  int64_t running_from = -1;     // when the match that is on began, in the recording (-1: none is)
  bool summarised = false;       // the trailer closed with a match report
};

// The header and the first keyframe, at the server's frame now. False with `error` when the game
// has no broadcast (`tv_frame` or `tv_keyframe` null) or none for what it plays now (`tv_keyframe`
// adds no bytes); `src` is then as it was.
bool record_begin(Recording& src, const Server& s, std::string& error);
// The server's last frame added; the block closed after a second's frames, the next one opened
// with a keyframe when one is due.
void record_frame(Recording& src, const Server& s);
// The stream's bytes written since the last call.
std::span<const uint8_t> record_fresh(Recording& src);
// The last block and the trailer (`frames`, `digest`). A match that is still on is told as far as
// it went: who plays and the scores now, the end cut off (docs/demo-metadata § 7). And when the
// game reported a match while the stream ran, the newest as the closing summary: `report` (its
// bytes in hex, net/report.hpp), and the hub's meta words `duration_ms`, `team_score` and `score`
// (hub/archive.hpp).
void record_finish(Recording& src, const Server& s);

}  // namespace ge::server
