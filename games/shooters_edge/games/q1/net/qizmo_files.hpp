// WHAT A `.qwz` NEEDS OF THE PLAYER'S OWN QIZMO. Qizmo's packed recordings (qwz.hpp) are coded
// with numbers and words that are in no recording, only in Qizmo 2.91 itself, and those are its
// authors': the game ships none of them and reads them from the copy the player keeps.
//
//   compress.dat   256 rows of 256 counts (u32, little-endian): how often each byte was met in
//                  each place. Each row becomes the bounds its symbols are coded between.
//   qizmo          the Linux program (a 32-bit ELF file, never run, only read): a list of 631
//                  pieces of text the packed words name by number, and the names of 61 models and
//                  189 sounds. Each is a run of addresses of zero-ended strings, found by what the
//                  strings are. The Windows program keeps the same words scrambled: not read.
//
// THE FOLDER is `qizmo` in the player's Quake folder or in the data folder (`qizmo_look_in` is told
// both), the files' names in any case. They are read once, when the first `.qwz` is opened; a try
// that failed is made again at the next one, so files put there meanwhile are found.
//
// ge:summary Qizmo's model file and word tables read from player's own copy, for .qwz recordings
// ge:keywords qwz qizmo compress-dat model-file word-table elf symbol-bounds player-files
// ge:keywords qizmo_missing qizmo_folder qizmo_take download-qizmo
// ge:keywords read_qizmo_files qizmo_files qizmo_look_in use_qizmo_files
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace shooters_edge::net {

inline constexpr size_t kQizmoRows = 256, kQizmoSymbols = 256;
inline constexpr size_t kQizmoWords = 631, kQizmoModels = 61, kQizmoSounds = 189;

struct QizmoFiles {
  // Each row's symbols end at these bounds, 0 to 2^32 - 1 over the row.
  std::array<std::array<uint32_t, kQizmoSymbols>, kQizmoRows> rows{};
  // The rows read as one with the row after them, 512 symbols: those of texts (`kQizmoPairs`).
  std::array<std::array<uint32_t, 2 * kQizmoSymbols>, 5> pairs{};
  // The row of two symbols: where the first ends.
  std::array<uint32_t, 2> flag{};
  std::vector<std::string> words, models, sounds;
};
// The first row of each of `QizmoFiles::pairs`.
inline constexpr std::array<size_t, 5> kQizmoPairs = {78, 80, 82, 105, 124};
inline constexpr size_t kQizmoFlagRow = 132;

// The two files' bytes read into `out`; false with what is wrong with them.
bool read_qizmo_files(std::span<const uint8_t> compress, std::span<const uint8_t> program,
                      QizmoFiles& out, std::string& error);

// Where the player may keep Qizmo: in `qizmo` or `qw/qizmo` under one of `folders`. The line that
// asks for the files names the first one's `qizmo`.
void qizmo_look_in(std::vector<std::filesystem::path> folders);
// The player's files, read once; null with the line that says what is missing and where it goes.
std::shared_ptr<const QizmoFiles> qizmo_files(std::string& error);
// Whether `qizmo_files` has nothing to give: a download of Qizmo is worth offering.
bool qizmo_missing();
// The `qizmo` folder the player is to put them in by hand, in the last folder told (the data
// folder), made when it was not there; "" when no folder was told.
std::string qizmo_folder();
// The two files out of Qizmo's own archive for Linux (a gzipped tar) into `qizmo` in the last
// folder told, the data folder; `where` names it. Another file there by one of their names is kept
// as `<name>.old`.
bool qizmo_take(std::span<const uint8_t> archive, std::string& where, std::string& error);
// These from now on, whatever the folders hold (a test's); null: the folders' again.
void use_qizmo_files(std::shared_ptr<const QizmoFiles> files);

}  // namespace shooters_edge::net
