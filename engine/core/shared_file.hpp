// A FILE'S BYTES, HELD ONCE: every holder of the same unchanged file on disk shares one read-only
// copy, however many ask for it and from whichever thread. For big files that several parts of a
// program each want whole (a game's archives, mounted by every search path that plays from them).
//
//   core::FileBytes bytes;
//   if (!core::share_file(path, bytes)) say("cannot be read");
//   use(std::span<const uint8_t>(bytes));  // good while `bytes`, or any copy of it, lives
//
// Where the system lets a mapped file be replaced under its readers (Linux, the Apple systems,
// Android) the file is MAPPED: only the pages that are touched are read from disk, and they are the
// system's own file cache, given back when memory is short. Windows refuses to replace or remove a
// file while it is mapped, which a finished download does to the archive it takes the place of, so
// there (and where a mapping is refused) the file is read whole, still once for all its holders.
//
// THE SAME FILE is the same size, last written at the same moment, and the same file to the
// system: one replaced or grown since is a new file to the next who asks, and those who hold the
// old one keep it. The last holder gone, the bytes go too. A mapped file must not be cut short in
// place while it is held (its lost pages can no longer be read): replace it by a rename instead
// (core/replace_file.hpp), as everything here does.
//
// ge:summary One read-only copy of a file's bytes shared by every holder, mapped where it can be
// ge:keywords shared-file file-bytes share_file mmap memory-map mapped-file read-only
// ge:keywords one-copy cache resident-memory
// ge:skill write-code
// ge:test tests/core_shared_file_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace ge::core {

// Read-only bytes and what keeps them alive. A copy shares them; no copy ever moves them.
class FileBytes {
 public:
  FileBytes() = default;
  // Bytes of our own, taken over.
  explicit FileBytes(std::vector<uint8_t> own);
  // Bytes `keep` holds.
  FileBytes(std::shared_ptr<const void> keep, std::span<const uint8_t> bytes)
      : keep_(std::move(keep)), bytes_(bytes) {}

  // A run of these bytes, sharing what keeps them.
  FileBytes part(std::span<const uint8_t> of) const { return {keep_, of}; }

  const uint8_t* data() const { return bytes_.data(); }
  size_t size() const { return bytes_.size(); }
  bool empty() const { return bytes_.empty(); }
  const uint8_t& operator[](size_t i) const { return bytes_[i]; }
  const uint8_t* begin() const { return bytes_.data(); }
  const uint8_t* end() const { return bytes_.data() + bytes_.size(); }

 private:
  std::shared_ptr<const void> keep_;
  std::span<const uint8_t> bytes_;
};

// The bytes of the file at `path`, shared with everyone who holds the same file; false, and `out`
// empty, where it cannot be read.
bool share_file(const std::filesystem::path& path, FileBytes& out);

}  // namespace ge::core
