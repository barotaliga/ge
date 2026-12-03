// A REPLAY FILE EXPORTED AS SINGLE-VIEW DEMOS (`ge replay export`; docs/replays.md § Export to a
// game's own demos): a replay file (`.ged`, stream.hpp) or a demo series (`.geds`, series.hpp)
// holds a whole match, every player's side of it; a game's own demo format holds one player's
// eye of one level. This is the general cut between the two, written once for every game:
//
//   the file      a replay file, or a series (each entry a replay file, exported in play order)
//   its levels    a replay file may hold several levels one after another; the game says where
//                 each begins, and each level is its own set of demos
//   its players   the game says whose eye a level holds; the caller picks one (by name or id) or
//                 takes every one
//   the demos     one a level a chosen player, written by the game and named here
//                 (`export_name`): the stem, the entry's place in a series, the level's place
//                 in a file that holds several, the map, the player, the game's extension
//
// THE GAME'S HALF is a `DemoFormat`: a few functions over a replay file's bytes. The engine never
// reads a track's contents (they are the game's own words); the game never names a file or
// walks a series. A demo's format may lack what the replay file keeps, or need what it does not
// keep; the writer says what it approximated, a line a thing, and the export passes those lines on.
//
// ge:summary Replay export: a .ged or .geds cut into single-view demos in a game's own format
// ge:keywords replay-export export demo single-view pov player level map-change series geds ged
// ge:keywords demo_format export_demos export_name export_ask exported_demo approximated cut
// ge:skill replay
// ge:test tests/replay_export_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::replay {

// A level of a replay file.
struct ExportLevel {
  std::string map;
  int64_t start_ms = 0;  // where it begins, on the game's own clock (some restart at each level)
};

// A player whose eye a level holds.
struct ExportPlayer {
  int32_t id = 0;          // the game's number for the player (a slot)
  std::string name;        // may be empty
  bool spectator = false;  // a watcher's own view, where a game can write one
};

// One demo as the game wrote it.
struct ExportedDemo {
  std::vector<uint8_t> bytes;
  std::vector<std::string> approximated;  // what the format needed and the file did not keep
};

// A game's half. Each function reads the replay file `ged` whole; those that can fail answer
// false with the reason in `error` (a track it needs is absent, damage). A level is named by its
// place in `levels`' answer, from 0.
struct DemoFormat {
  // Whether this game writes demos for the file. Asked of the bytes, since a classic recording
  // packed as a replay file may not carry its game's name; the formats are tried in order.
  bool (*mine)(std::span<const uint8_t> ged) = nullptr;
  // The demo formats the file can be written as, by extension without the dot ("dm_68"), the
  // default first.
  bool (*extensions)(std::span<const uint8_t> ged, std::vector<std::string>& out,
                     std::string& error) = nullptr;
  // The file's levels in play order; a file of one level answers one.
  bool (*levels)(std::span<const uint8_t> ged, std::vector<ExportLevel>& out,
                 std::string& error) = nullptr;
  // The players whose eye of `level` can be written, in the game's order.
  bool (*players)(std::span<const uint8_t> ged, int level, std::vector<ExportPlayer>& out,
                  std::string& error) = nullptr;
  // The player `player`'s eye of `level` as one demo of the format `extension`.
  bool (*write)(std::span<const uint8_t> ged, int level, int32_t player, std::string_view extension,
                ExportedDemo& out, std::string& error) = nullptr;
};

struct ExportAsk {
  std::string stem = "demo";  // the files' names begin with it
  std::string player;         // "": every player; else a player's name (any case) or id
  std::string extension;      // "": each file's default; else one of the game's (no dot)
  bool plan = false;          // name the files and write no demo (`bytes` stay empty)
};

// One demo of the export.
struct ExportFile {
  std::string name;   // the file's name with its extension (no directory)
  std::string entry;  // the series' entry it came from ("" for a lone replay file)
  std::string map;
  int level = 0;  // its place in the entry's levels, from 0
  ExportPlayer player;
  std::vector<uint8_t> bytes;
  std::vector<std::string> approximated;
};

struct ExportResult {
  std::vector<ExportFile> files;     // in play order, a level's players in the game's order
  std::vector<std::string> skipped;  // an entry, a level or a view left out, and why
  int levels = 0;                    // the levels found, over every entry
};

// A file name's part from a game's text (a map, a player's name): lower-case letters and digits
// kept, a run of anything else one `_`, none at the ends; "" when nothing is left.
std::string export_word(std::string_view text);

// The file's name: `<stem>[-<entry>][-<level>]-<map>-<player>[.<extension>]`. `entry` is the
// 1-based place in a series (0: a lone file), `level` the 1-based place in a file of several
// levels (0: the file holds one). A player with no usable name is `player<id>`, a level with no
// map `level`.
std::string export_name(std::string_view stem, int entry, int level, std::string_view map,
                        const ExportPlayer& player, std::string_view extension);

// `file` (a replay file or a series) exported for `ask` by the first of `formats` that says an
// entry is its own. False with the reason in `error` when nothing can be exported at all: the
// bytes are neither, no format takes them, or the player asked for is in no level (the error
// names the players there are). An entry, a level or a view that fails alone is a line of
// `out.skipped` and the rest still exports. Two files never share a name: a second takes `-2`
// before its extension.
bool export_demos(std::span<const uint8_t> file, const ExportAsk& ask,
                  std::span<const DemoFormat> formats, ExportResult& out, std::string& error);

}  // namespace ge::replay
