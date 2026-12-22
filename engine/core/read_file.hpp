// A whole file read into memory in one call. A stream iterator takes a file a byte at a time,
// which on a folder of pictures was a quarter of a map's load (docs/perf.md).
//
// ge:summary A whole file's bytes read in one call
// ge:keywords read_file whole file bytes load ifstream size
// ge:skill write-code
// ge:test tests/core_read_file_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace ge::core {

// The bytes of the file at `path` in `out`; false, and `out` empty, where it cannot be opened or
// read to its end.
bool read_file(const std::filesystem::path& path, std::vector<uint8_t>& out);

}  // namespace ge::core
