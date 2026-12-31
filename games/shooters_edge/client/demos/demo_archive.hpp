// A GAME'S OWN ARCHIVE OF RECORDINGS: a container one game's players share recordings in (its
// files packed in its own way, a recording rewritten into a smaller stream), read by that game's
// module and named here so the shared demo player and the TV node's web sources take it without
// knowing the game. A module's row (client_module.hpp's `archive`) points at one; `open_demo`
// asks every row's `is` and writes the recording back with `unpack`, and a web source reads a
// large archive's head, then its directory, then fetches one entry's range alone.
//
// A GAME'S OWN PACKING (`DemoPacking`, a row's `packing`) is one recording alone, stored by its
// fields in less room than a general packer needs (QuakeWorld's `.mvdz`): told by its first bytes,
// read wherever a recording is, and written by the player's tool.
//
// ge:summary A game's own archive of recordings as a module row's hook: test, unpack, list, fetch
// ge:keywords demo-archive archive-entry game-archive packed-recording module-hook web-source
// ge:keywords demo_archive_of demo_archive_by_ending
// ge:keywords demo-packing mvdz demo_packing_of demo_packing_by_ending
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::client {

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

struct DemoPacking {
  const char* word;    // how a recording's wrappings name it ("mvdz")
  const char* ending;  // its file name's ending, lower case, no dot ("mvdz")
  bool (*is)(std::span<const uint8_t> bytes);
  // The recording back byte for byte, and one packed; false with the reason in a player's words.
  bool (*unpack)(std::span<const uint8_t> bytes, std::vector<uint8_t>& out, std::string& error);
  bool (*pack)(std::span<const uint8_t> recording, std::vector<uint8_t>& out, std::string& error);
};

// The built modules' packing that `bytes` are in, and the one whose files end in `ending`; null:
// none.
const DemoPacking* demo_packing_of(std::span<const uint8_t> bytes);
const DemoPacking* demo_packing_by_ending(std::string_view ending);

// The built modules' archive that `bytes` open as; null: none.
const DemoArchive* demo_archive_of(std::span<const uint8_t> bytes);
// The built modules' archive whose files end in `ending` (lower case, no dot); null: none.
const DemoArchive* demo_archive_by_ending(std::string_view ending);

}  // namespace shooters_edge::client
