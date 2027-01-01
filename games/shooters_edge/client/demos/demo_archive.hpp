// A GAME'S OWN ARCHIVE OF RECORDINGS: a container one game's players share recordings in (its
// files packed in its own way, a recording rewritten into a smaller stream), read by that game's
// module and named here so the shared demo player and the TV node's web sources take it without
// knowing the game. A module's row (client_module.hpp's `archive`) points at one; `open_demo`
// asks every row's `is` and writes the recording back with `unpack`, and a web source reads a
// large archive's head, then its directory, then fetches one entry's range alone.
//
// A GAME'S OWN PACKINGS (`DemoPacking`, a row's `packings`) are one recording alone, stored by its
// fields in less room than a general packer needs (QuakeWorld's `.mvdz` and `.qwz`): told by its
// first bytes, read wherever a recording is, and written by the player's tool when it has a
// `pack`. One that needs files of the player's own is told where they may be
// (`demo_packings_look_in`, whenever the games' folders are settled).
//
// ge:summary A game's own archive of recordings as a module row's hook: test, unpack, list, fetch
// ge:keywords demo-archive archive-entry game-archive packed-recording module-hook web-source
// ge:keywords demo_archive_of demo_archive_by_ending
// ge:keywords demo-packing mvdz qwz demo_packing_of demo_packing_by_ending demo_packings_look_in
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::client {

struct BaseGame;  // installs.hpp

// One file of an archive, as its directory says. `kind`, `middle` and `check` are the game's own
// numbers, handed back to `entry` unchanged.
struct ArchiveEntry {
  std::string name;                         // '/' separated
  bool file = true;                         // false: a folder, nothing to fetch
  uint32_t data = 0, packed = 0, size = 0;  // where its bytes are, their stored and original sizes
  uint32_t kind = 0, middle = 0, check = 0;
};

struct DemoArchive {
  const char* word;    // how a recording's wrappings name it ("dzip")
  const char* ending;  // its file name's ending, lower case, no dot ("dz")
  // Whether `bytes` open as this archive.
  bool (*is)(std::span<const uint8_t> bytes);
  // The one file `pick` accepts (every file without one), written back; false with the reason.
  bool (*unpack)(std::span<const uint8_t> bytes, std::vector<uint8_t>& out, std::string& name,
                 std::string& error, const std::function<bool(std::string_view)>& pick);
  // From its first `head_bytes`: where its directory starts and how many entries it holds.
  size_t head_bytes;
  bool (*head)(std::span<const uint8_t> head, uint32_t& dir, uint32_t& count, std::string& error);
  // The directory alone (its bytes to the archive's end) of an archive of `archive_bytes`.
  bool (*directory)(std::span<const uint8_t> dir, uint32_t count, uint64_t archive_bytes,
                    std::vector<ArchiveEntry>& out, std::string& error);
  // One entry's stored bytes alone written back to the file, checked.
  bool (*entry)(std::span<const uint8_t> stored, const ArchiveEntry& e, std::vector<uint8_t>& out,
                std::string& error);
};

// The files a packing needs of another program, which the game ships none of: fetched from where
// that program is still kept, once the player says so (packing_fetch.hpp).
struct PackingFiles {
  const char* what;     // the program, as a player knows it ("Qizmo")
  const char* setting;  // the setting that holds `sources`
  // Web addresses of its archive, a space between: each is the stand-in of the one before it.
  const char* sources;
  const char* sha256;       // the archive's, hex: another file is never taken
  const char* files;        // what is needed of it, for a player who finds it himself
  const char* version;      // ... and of which version ("Qizmo 2.91 for Linux")
  std::string (*folder)();  // where they go, made when it was not there; "" with no such place
  bool (*missing)();        // no folder looked in has all it needs
  // The files out of the archive into the folder they are looked for in, which `where` names.
  bool (*take)(std::span<const uint8_t> archive, std::string& where, std::string& error);
};

struct DemoPacking {
  const char* word;    // how a recording's wrappings name it ("mvdz")
  const char* ending;  // its file name's ending, lower case, no dot ("mvdz")
  bool (*is)(std::span<const uint8_t> bytes);
  // The recording back; false with the reason in a player's words. True with a reason: what was
  // whole of it, and why the rest is not there.
  bool (*unpack)(std::span<const uint8_t> bytes, std::vector<uint8_t>& out, std::string& error);
  // One packed; null: it is only read.
  bool (*pack)(std::span<const uint8_t> recording, std::vector<uint8_t>& out,
               std::string& error) = nullptr;
  // Where the files it needs may be, the best place first; null: it needs none.
  void (*look_in)(std::vector<std::filesystem::path> folders) = nullptr;
  // ... and where the game can fetch them; null: it can't.
  const PackingFiles* files = nullptr;
};

// The built modules' packing that `bytes` are in, and the one whose files end in `ending`; null:
// none.
const DemoPacking* demo_packing_of(std::span<const uint8_t> bytes);
const DemoPacking* demo_packing_by_ending(std::string_view ending);
// Every packing told its game's install in `base` and the data folder `data`.
void demo_packings_look_in(const BaseGame& base, const std::string& data);

// The built modules' archive that `bytes` open as; null: none.
const DemoArchive* demo_archive_of(std::span<const uint8_t> bytes);
// The built modules' archive whose files end in `ending` (lower case, no dot); null: none.
const DemoArchive* demo_archive_by_ending(std::string_view ending);

}  // namespace shooters_edge::client
