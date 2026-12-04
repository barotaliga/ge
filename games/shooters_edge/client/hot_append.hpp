// A SERVER THAT LEARNS ITS MAPS: with `sv_hotspots 1` every match the server records
// (`sv_autorecord`) is read into the map's hot spots when it ends, so the file grows with each
// game played there. The file is the server's own, `hotspots/<map>.hot` in the game's folder on
// disk beside `demos/`, never part of a pack: what its bots know of a map is what was played on
// that server (and whatever the owner put there with `secli hotspots build`).
//
// - THE RULE (`kHotRules`): `sv_hotspots`, a game's rule beside its others; the rules never see it.
// - THE APPEND (`append_hotspots`): one recording read (demo_hotspots.hpp) and added to each of
//   its maps' files in a folder; a recording the file already names adds nothing, so the same
//   match may be handed over twice.
// - THE SERVER'S HOOK (`hot_recorded`): what a game's `ServerGame::recorded` calls with the
//   finished recording; the reading runs on a worker thread, off the server's frame.
//
// ge:summary sv_hotspots: a server's finished recording appended to its map's hot spot file
// ge:keywords hotspots hot-spots sv_hotspots append_hotspots hot_recorded server-learns autorecord
// ge:keywords match-end recording waypoints train-bots hot-file hotspots-folder
// ge:skill shooterbots
// ge:test tests/shooters_edge_hot_append_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "server/server.hpp"

namespace shooters_edge::client {

inline constexpr char kHotFolder[] = "hotspots";  // in the game's folder, beside demos/

inline constexpr ge::server::GameRule kHotRules[] = {
    {"sv_hotspots",
     "Whether each match the server records is added to its map's hot spots when it ends: where "
     "players hit, die and rocket jump, which the server's bots read.",
     nullptr,
     "0: off (the default); 1: each finished recording into hotspots/<map>.hot in the game's "
     "folder (needs sv_autorecord)",
     false, "sv_autorecord"},
};

// Whether `rule` is one of `kHotRules`' (the server reads it, the game's rules never see it).
bool is_hot_rule(std::string_view rule);

struct HotAppend {
  int maps = 0;       // maps the recording played
  int added = 0;      // of them, files that grew
  int events = 0;     // events added
  std::string files;  // the files written, split by ", "
};

// The recording at `recording` read into `<dir>/<map>.hot` for each map it played (the folder
// made when missing). False with `error` when the recording or a file there does not read, or a
// file cannot be written.
bool append_hotspots(const std::filesystem::path& recording, const std::filesystem::path& dir,
                     HotAppend& out, std::string& error);

// The same for a recording's bytes, called `name` in each file's sources.
bool append_hotspots(std::vector<uint8_t> bytes, const std::string& name,
                     const std::filesystem::path& dir, HotAppend& out, std::string& error);

// `ServerGame::recorded` for a game whose folder under the server's root is `folder`: with
// `sv_hotspots` on, `path`'s bytes are taken at once and appended to `<root>/<folder>/hotspots/`
// BY A WORKER THREAD, so the server's frame pays for reading the file from disk and nothing else
// (reading a 20 minute 4on4 through takes about 0.22 s in a release build, a 10 minute duel
// 0.08 s: many frames of a server). The worker prints what it did on
// the server's console when it is done, takes one recording at a time and finishes its last
// before the process ends. The answer is a line only when the recording cannot be read.
std::string hot_recorded(const ge::server::ServerConfig& config, std::string_view folder,
                         const std::string& path);
// Blocks until the worker has nothing left, and gives the lines it said since the last call.
std::vector<std::string> hot_wait();

}  // namespace shooters_edge::client
