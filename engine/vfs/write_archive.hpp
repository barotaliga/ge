// FILES WRITTEN AS ONE ARCHIVE the search path mounts (search.hpp), whatever their paths' length: a
// pack (pak.hpp) when every path fits its directory, to the bit what `write_pak` gives, else a
// stored zip (zip.hpp). A reader tells the two apart by their first bytes, as `add_archive` does.
//
// ge:summary Writes named files as one mountable archive: a pack, or a zip when a path is too long
// ge:keywords vfs write_archive archive pack zip long-path long-name write
// ge:skill vfs
// ge:test tests/vfs_write_archive_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ge::vfs {

// `files` (path, bytes) as one archive. False with the reason: an empty path, 4 GB passed, or, as
// a zip, more than 65535 files or a path past 65535 bytes.
bool write_archive(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files,
                   std::vector<uint8_t>* out, std::string* error);

}  // namespace ge::vfs
