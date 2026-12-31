// A ZIP ARCHIVE read from memory, the second container of the virtual file system beside the pack
// (pak.hpp; a content zip renamed .pk3 is the same thing): the end record found from the back,
// the central directory checked whole before anything is read (every entry's local header and
// data inside the file, every method one this reader takes), then an entry's bytes unpacked
// (stored, deflated through core/inflate.hpp, bzip2 through bzip2.hpp, LZMA through lzma.hpp, zstd
// through zstd.hpp) with its CRC-32 checked. No zip64, no encryption, no spanning; each is refused
// naming the entry. Entry names are only matched, never used as paths on disk.
//
// ge:summary Reads a zip archive from memory: the checked directory and stored or deflated entries
// ge:keywords zip archive central directory deflate stored crc32 entry unpack refuse lzma zstd
// ge:keywords bzip2 zip-listing list_zip_in read_zip_in remote-zip read_zip_file one-file
// ge:skill vfs
// ge:test tests/vfs_zip_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "vfs/bytes_at.hpp"

namespace ge::vfs {

struct ZipEntry {
  std::string name;     // as stored ('/' or '\\' separators, case kept)
  uint16_t method = 0;  // 0 stored, 8 deflated, 12 bzip2, 14 LZMA, 93 zstd
  uint32_t crc = 0, packed = 0, size = 0;
  uint32_t data = 0;       // offset of the entry's packed bytes in the archive
  bool encrypted = false;  // refused as it is read, naming it
};

struct Zip {
  std::vector<ZipEntry> entries;
};

// The directory of the zip in `bytes`; false with the reason in `*error`.
bool read_zip(std::span<const uint8_t> bytes, Zip* out, std::string* error);
// Where a zip APPENDED to another file starts in `bytes` (a map with its own files zipped onto its
// end): the end record is found, and the directory it names lies that far before it. 0 when the
// bytes end in no zip, or are a zip from their first byte.
size_t appended_zip_at(std::span<const uint8_t> bytes);
// The names and sizes of the zip at `path`, read from its end record and central directory alone
// (a few seeks, never the whole file): enough to tell what a large archive holds before reading
// it. `data` is where the entry's local header is (`read_zip_entry_in` takes it so) and nothing is
// checked past the directory; false with the reason.
bool list_zip_file(const std::string& path, std::vector<ZipEntry>* out, std::string* error);
// The file `name` (compared as `zip_find` does) out of the zip on disk at `path`, reading its
// directory and that entry only, unpacked and checked against its CRC-32; false with the reason.
// With `out` null only the directory is read: whether the zip holds the file.
bool read_zip_file(const std::string& path, std::string_view name, std::vector<uint8_t>* out,
                   std::string* error);
// The same two of a zip of `size` bytes that is anywhere else (a site's, read in pieces); `named`
// in a refusal.
bool list_zip_in(const BytesAt& from, uint64_t size, const std::string& named,
                 std::vector<ZipEntry>* out, std::string* error);
bool read_zip_in(const BytesAt& from, uint64_t size, const std::string& named,
                 std::string_view name, std::vector<uint8_t>* out, std::string* error);
// An entry one of the list calls gave, unpacked and checked, without the directory read again.
bool read_zip_entry_in(const BytesAt& from, uint64_t size, const std::string& named,
                       const ZipEntry& entry, std::vector<uint8_t>* out, std::string* error);
// The entry whose name equals `name` ignoring ASCII case and treating '\\' as '/', or nullptr.
const ZipEntry* zip_find(const Zip& zip, std::string_view name);
// An entry's bytes, unpacked and checked against its CRC-32; false with the reason.
bool zip_unpack(std::span<const uint8_t> bytes, const ZipEntry& entry, std::vector<uint8_t>* out,
                std::string* error);

// The CRC-32 a zip entry is checked by.
uint32_t crc32_of(std::span<const uint8_t> bytes);
// A zip of stored entries (name, bytes), for tests and fixtures.
std::vector<uint8_t> write_stored_zip(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files);

// Names compare the way the archives' own systems did: ASCII case folded, '\\' as '/'.
bool same_name(std::string_view a, std::string_view b);

}  // namespace ge::vfs
