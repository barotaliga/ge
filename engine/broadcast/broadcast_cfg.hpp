// A STREAM'S SETTINGS (docs/replays.md § Broadcasting to a video service), the same in every game:
// which service, the picture and how much of the player's upload it may take. A game registers
// them, reads its key from the key store (key_store.hpp) and starts a capture with what
// `stream_plan` makes of them.
//
// THE KEY IS NO SETTING. A setting is echoed, saved in the config and read back by anyone the
// config is shown to, so there is no `stream_key` and no command that takes one: a game asks for it
// in a form of its own that shows dots. A key pasted into `stream_server` with the address is taken
// out of the setting at once and left in `pasted` for the game to keep.
//
// ge:summary The stream settings every game shares, and the capture and stream they make
// ge:keywords broadcast-cfg stream_service stream_server stream_size stream_fps stream_bitrate
// ge:keywords stream settings cvars twitch youtube
// ge:skill replay console
// ge:test tests/broadcast_live_test.cpp
#pragma once

#include <string>

#include "broadcast/live_stream.hpp"
#include "broadcast/stream_key.hpp"
#include "capture/live.hpp"
#include "console/console.hpp"

namespace ge::broadcast {

struct StreamSettings {
  std::string service = "twitch";  // stream_service
  std::string server;              // stream_server
  std::string size = "720p";       // stream_size
  double fps = 30;                 // stream_fps
  double bitrate = 4500;           // stream_bitrate, kilobits a second
  StreamKey pasted;                // a key that came with `stream_server`; the game takes it
};

// Registers the stream_ cvars over `*out` (it must outlive `con`).
void add_stream_cvars(console::Console& con, StreamSettings* out);

// The word a key is kept under for these settings: the service's, or the server's host.
std::string stream_key_name(const StreamSettings& s);

struct StreamPlan {
  LiveStreamOptions stream;
  capture::LiveOptions live;  // `sink` and `file` are the caller's to set
};
// What the settings ask for, with `key`; false with a sentence for the player when they name no
// service or ask for what this system cannot make.
bool stream_plan(const StreamSettings& s, const StreamKey& key, StreamPlan& out,
                 std::string& error);

}  // namespace ge::broadcast
