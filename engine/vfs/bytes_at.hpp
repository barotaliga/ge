// AN ARCHIVE READ BY PLACE: the bytes of one that is not in memory (a file on disk, a site's, a
// file a visitor's browser keeps), asked for a run at a time. pak.hpp, zip.hpp and search.hpp
// read an archive's directory and single files through it, so a pack of any size costs what is
// read of it.
//
// ge:summary An archive's bytes by place: how one that is not in memory is read a run at a time
// ge:keywords vfs bytes-at slices random-access archive remote-archive
// ge:skill vfs
#pragma once

#include <cstdint>
#include <functional>
#include <span>

namespace ge::vfs {

// The bytes of a file from `at` on, as many as `out` holds; false when they are not there.
using BytesAt = std::function<bool(uint64_t at, std::span<uint8_t> out)>;

}  // namespace ge::vfs
