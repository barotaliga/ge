// The archive's writer (write_archive.hpp).
//
// ge:summary Files as a pack, or as a stored zip when a path is past a pack's directory entry
// ge:keywords vfs write_archive archive pack zip long-path
// ge:skill vfs
// ge:test tests/vfs_write_archive_test.cpp
#include "vfs/write_archive.hpp"

#include <algorithm>
#include <cstddef>

#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace ge::vfs {

bool write_archive(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files,
                   std::vector<uint8_t>* out, std::string* error) {
  if (write_pak(files, out, error)) return true;   // it refuses before it copies a byte
  constexpr size_t kMost = 0xffff, kHeaders = 76;  // a zip entry's two headers without its name
  size_t longest = 0;
  uint64_t total = 0;
  for (const auto& [name, data] : files) {
    if (name.empty()) return false;
    longest = std::max(longest, name.size());
    total += data.size() + 2 * name.size() + kHeaders;
  }
  if (files.size() > kMost || longest > kMost || total > 0xffffff00u) {
    if (error)
      *error = "zip: " + std::to_string(files.size()) + " files of " + std::to_string(total) +
               " bytes, the longest path " + std::to_string(longest) +
               " bytes, are past what a zip holds (65535 files, 4 GB, 65535 bytes a path); next: "
               "split them over two archives";
    return false;
  }
  if (error) error->clear();
  *out = write_stored_zip(files);
  return true;
}

}  // namespace ge::vfs
