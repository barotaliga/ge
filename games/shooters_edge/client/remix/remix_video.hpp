// A REMIXED RECORDING TURNED INTO A VIDEO: a demo recorded while classic remix was on names the
// other game's sounds and models (a Quake II co-op with Quake's monsters, weapons and players), so
// its video reads them from the other game's install as the window does while it plays the demo.
//
// - **The remix** is the one the recording's server told (`cr_enabled`, `cr_items`, `cr_player`,
//   `cr_physics`, `cr_sounds`, `cr_monsters` in its server info), read off the file's meta: a
//   replay file's (`.ged`) or a series' (`.geds`) header and first entry. A recording of another
//   format, or one that names no remix, is exported with the played game's files alone.
// - **The files** are opened as the window opens them (remix.hpp's `open_remix_for`): the other
//   game's under the played game's, from the installs the window knows (`fs_basedir_q1`, ...). An
//   install that does not open is said on the status line, and the video goes on without it.
//
// ge:summary A remixed demo's video reads the other game's files, from the remix its server told
// ge:keywords remix demovideo demo-video cr_enabled serverinfo ged geds other-game sounds models
// ge:skill shooter replay
// ge:test tests/shooters_edge_remix_video_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/window/args.hpp"

namespace shooters_edge::client {

// The remix a recording's bytes tell (`remix_told` over the server info in its meta); off when
// they name none or are not a `.ged` or `.geds`.
RemixSettings demo_remix(std::span<const uint8_t> bytes);

// The files `args`' demo (`-demovideo`) is turned into a video with: `files`, or, when it was
// recorded under classic remix, the other game's opened into `r` beneath them from the installs
// `base` knows (`r.files`), and `figure` set to the folder of the figure every player is drawn as
// (`cr_player`; left as it is when none). The console's line about it goes to the status line.
const SearchPath& open_demo_remix(RemixFiles& r, const SearchPath& files, const Args& args,
                                  const BaseGame& base, std::string& figure);

}  // namespace shooters_edge::client
