// THE LIBRARY'S INDEX ON DISK: what was read of every recording, so the next launch shows them all
// at once and reads only what is new. One file for a game, replaced whole.
//
// The bytes: a mark and a version; the text naming the reader that filled it; each recording's
// path, size and time and what was read of it; a checksum of all that. Little-endian, texts and
// whole numbers by varint. Ten thousand recordings are read in well under a tenth of a second
// (`labs recordings`). A file that is damaged, or of another version or reader, is no index: the
// recordings are read again.
//
// ge:summary The recordings library's index file: every recording's facts, kept between launches
// ge:keywords recordings demo index cache disk bytes checksum version read-index write-index
// ge:skill replay
// ge:test tests/replay_library_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"

namespace ge::replay {

inline constexpr uint32_t kLibraryIndexVersion = 3;
// Still read: 1, without `beside`; 2, without the event and the folder.

// A recording read, and the file's own time as the disk has it: the file is the same while its
// size and this are, and `beside`, the number of what lies beside it
// (RecordingLibrary::set_beside).
struct KeptRecording {
  RecordingFacts facts;
  int64_t stamp = 0;
  uint64_t beside = 0;
};

std::vector<uint8_t> write_library_index(std::string_view reader,
                                         std::span<const KeptRecording* const> kept);
// False with `kept` empty.
bool read_library_index(std::span<const uint8_t> bytes, std::string_view reader,
                        std::vector<KeptRecording>& kept);

}  // namespace ge::replay
