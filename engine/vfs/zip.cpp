// The zip reader: the end-of-central-directory record searched for in the file's last 64 KB
// (its comment may follow it), each central record checked against the file, each local header
// read for where the data really starts.
//
// ge:summary The zip reader and the stored-zip writer for tests
// ge:keywords zip central directory local header eocd deflate crc32 zip-lzma zip-zstd method
// ge:keywords zip-bzip2
// ge:skill vfs
// ge:test tests/vfs_zip_test.cpp
#include "vfs/zip.hpp"

#include <fstream>

#include "core/inflate.hpp"
#include "vfs/bzip2.hpp"
#include "vfs/lzma.hpp"
#include "vfs/zstd.hpp"

namespace ge::vfs {

namespace {

uint16_t u16(std::span<const uint8_t> b, size_t at) { return uint16_t(b[at] | (b[at + 1] << 8)); }
uint32_t u32(std::span<const uint8_t> b, size_t at) {
  return uint32_t(b[at]) | (uint32_t(b[at + 1]) << 8) | (uint32_t(b[at + 2]) << 16) |
         (uint32_t(b[at + 3]) << 24);
}
void put16(std::vector<uint8_t>& o, uint32_t v) {
  o.push_back(uint8_t(v));
  o.push_back(uint8_t(v >> 8));
}
void put32(std::vector<uint8_t>& o, uint32_t v) {
  put16(o, v & 0xffff);
  put16(o, v >> 16);
}

// The methods `zip_unpack` takes, and the end of a refusal of any other.
bool reads_method(uint16_t method) {
  return method == 0 || method == 8 || method == 12 || method == 14 || method == 93;
}
constexpr const char* kMethodsRead =
    "; only stored (0), deflated (8), bzip2 (12), LZMA (14) and zstd (93) are read; next: "
    "repack it with one of those";

char fold(char c) {
  if (c == '\\') return '/';
  return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
}

}  // namespace

bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    if (fold(a[i]) != fold(b[i])) return false;
  }
  return true;
}

size_t appended_zip_at(std::span<const uint8_t> bytes) {
  if (bytes.size() < 22 + 4) return 0;
  const size_t lowest = bytes.size() > 22 + 65535 ? bytes.size() - 22 - 65535 : 0;
  size_t end = bytes.size();
  for (size_t at = bytes.size() - 22;; at--) {
    if (u32(bytes, at) == 0x06054b50) {
      end = at;
      break;
    }
    if (at == lowest) break;
  }
  if (end == bytes.size()) return 0;
  const uint64_t dir_size = u32(bytes, end + 12);
  const uint64_t dir_at = u32(bytes, end + 16);
  if (dir_at == 0xffffffff || dir_size + dir_at >= end) return 0;  // zip64, or a zip from byte 0
  const size_t start = end - size_t(dir_size + dir_at);
  // The directory must lie where that start puts it (or be empty), and the zip must open there.
  if (dir_size != 0 && u32(bytes, end - size_t(dir_size)) != 0x02014b50) return 0;
  if (dir_at != 0 && u32(bytes, start) != 0x04034b50) return 0;
  return start;
}

bool read_zip(std::span<const uint8_t> bytes, Zip* out, std::string* error) {
  out->entries.clear();
  if (bytes.size() < 22) {
    *error = "zip: " + std::to_string(bytes.size()) + " bytes is too short for an end record";
    return false;
  }
  size_t end = bytes.size();
  const size_t lowest = bytes.size() > 22 + 65535 ? bytes.size() - 22 - 65535 : 0;
  for (size_t at = bytes.size() - 22;; at--) {
    if (u32(bytes, at) == 0x06054b50) {
      end = at;
      break;
    }
    if (at == lowest) break;
  }
  if (end == bytes.size()) {
    *error = "zip: no end-of-central-directory record in the last 64 KB; not a zip archive";
    return false;
  }
  if (u16(bytes, end + 4) != 0 || u16(bytes, end + 6) != 0) {
    *error = "zip: a spanned (multi-disk) archive; join its parts first";
    return false;
  }
  const uint32_t count = u16(bytes, end + 10);
  const uint32_t dir_size = u32(bytes, end + 12);
  const uint32_t dir_at = u32(bytes, end + 16);
  if (count == 0xffff || dir_at == 0xffffffff) {
    *error = "zip: a zip64 archive, which this reader does not take";
    return false;
  }
  if (uint64_t(dir_at) + dir_size > end) {
    *error = "zip: the central directory (offset " + std::to_string(dir_at) + ", " +
             std::to_string(dir_size) + " bytes) runs past the end record";
    return false;
  }
  size_t at = dir_at;
  for (uint32_t i = 0; i < count; i++) {
    const std::string where =
        "zip: central record " + std::to_string(i) + " at byte " + std::to_string(at);
    if (at + 46 > end || u32(bytes, at) != 0x02014b50) {
      *error = where + " is not a central record";
      return false;
    }
    ZipEntry e;
    const uint16_t flags = u16(bytes, at + 8);
    e.method = u16(bytes, at + 10);
    e.crc = u32(bytes, at + 16);
    e.packed = u32(bytes, at + 20);
    e.size = u32(bytes, at + 24);
    const size_t name_len = u16(bytes, at + 28);
    const size_t extra_len = u16(bytes, at + 30);
    const size_t comment_len = u16(bytes, at + 32);
    const uint32_t local = u32(bytes, at + 42);
    if (at + 46 + name_len + extra_len + comment_len > end) {
      *error = where + " has a name or extra field past the directory";
      return false;
    }
    e.name.assign(reinterpret_cast<const char*>(bytes.data() + at + 46), name_len);
    if ((flags & 1) != 0) {
      *error = where + " ('" + e.name + "') is encrypted";
      return false;
    }
    if (!reads_method(e.method)) {
      *error = where + " ('" + e.name + "') uses method " + std::to_string(e.method) + kMethodsRead;
      return false;
    }
    if (uint64_t(local) + 30 > bytes.size() || u32(bytes, local) != 0x04034b50) {
      *error = where + " ('" + e.name + "') points at byte " + std::to_string(local) +
               ", which is not a local header";
      return false;
    }
    const uint64_t data = uint64_t(local) + 30 + u16(bytes, local + 26) + u16(bytes, local + 28);
    if (data + e.packed > dir_at) {
      *error = where + " ('" + e.name + "') has data running into the central directory";
      return false;
    }
    e.data = uint32_t(data);
    out->entries.push_back(std::move(e));
    at += 46 + name_len + extra_len + comment_len;
  }
  return true;
}

namespace {

// The end record and the central directory of the zip `from` reads (`path` names it in a refusal).
bool list_open_zip(const BytesAt& from, uint64_t size, const std::string& path,
                   std::vector<ZipEntry>* out, std::string* error) {
  out->clear();
  const uint64_t tail_at = size > 22 + 65535 ? size - 22 - 65535 : 0;
  std::vector<uint8_t> tail(size_t(size - tail_at));
  if (tail.size() < 22 || !from(tail_at, tail)) {
    *error = "zip: " + path + " is too short for an end record";
    return false;
  }
  size_t end = tail.size();
  for (size_t at = tail.size() - 22;; at--) {
    if (u32(tail, at) == 0x06054b50) {
      end = at;
      break;
    }
    if (at == 0) break;
  }
  if (end == tail.size()) {
    *error = "zip: no end-of-central-directory record in the last 64 KB of " + path;
    return false;
  }
  const uint32_t count = u16(tail, end + 10), dir_size = u32(tail, end + 12),
                 dir_at = u32(tail, end + 16);
  if (count == 0xffff || dir_at == 0xffffffff) {
    *error = "zip: " + path + " is a zip64 archive, which this reader does not take";
    return false;
  }
  if (uint64_t(dir_at) + dir_size > tail_at + end) {
    *error = "zip: the central directory of " + path + " runs past its end record";
    return false;
  }
  std::vector<uint8_t> dir(dir_size);
  if (!dir.empty() && !from(dir_at, dir)) {
    *error = "zip: the central directory of " + path + " could not be read";
    return false;
  }
  out->reserve(count);
  size_t at = 0;
  for (uint32_t i = 0; i < count; i++) {
    if (at + 46 > dir.size() || u32(dir, at) != 0x02014b50) {
      *error = "zip: central record " + std::to_string(i) + " of " + path + " is damaged";
      return false;
    }
    ZipEntry e;
    e.encrypted = (u16(dir, at + 8) & 1) != 0;
    e.method = u16(dir, at + 10);
    e.crc = u32(dir, at + 16);
    e.packed = u32(dir, at + 20);
    e.size = u32(dir, at + 24);
    const size_t name_len = u16(dir, at + 28),
                 rest = name_len + u16(dir, at + 30) + u16(dir, at + 32);
    if (at + 46 + rest > dir.size()) {
      *error = "zip: central record " + std::to_string(i) + " of " + path + " runs past it";
      return false;
    }
    e.name.assign(reinterpret_cast<const char*>(dir.data() + at + 46), name_len);
    e.data = u32(dir, at + 42);  // its local header, which says where its bytes start
    out->push_back(std::move(e));
    at += 46 + rest;
  }
  return true;
}

// The file open in `f`, read by place; `size` its bytes. False with the reason when it did not
// open.
bool open_file(std::ifstream& f, const std::string& path, uint64_t& size, std::string* error) {
  f.open(path, std::ios::binary);
  if (!f) {
    *error = "zip: cannot open " + path;
    return false;
  }
  f.seekg(0, std::ios::end);
  size = uint64_t(f.tellg());
  return true;
}
BytesAt from_file(std::ifstream& f) {
  return [&f](uint64_t at, std::span<uint8_t> out) {
    f.seekg(std::streamoff(at));
    return bool(f.read(reinterpret_cast<char*>(out.data()), std::streamsize(out.size())));
  };
}

}  // namespace

bool list_zip_in(const BytesAt& from, uint64_t size, const std::string& named,
                 std::vector<ZipEntry>* out, std::string* error) {
  return list_open_zip(from, size, named, out, error);
}

bool list_zip_file(const std::string& path, std::vector<ZipEntry>* out, std::string* error) {
  std::ifstream f;
  uint64_t size = 0;
  return open_file(f, path, size, error) && list_zip_in(from_file(f), size, path, out, error);
}

bool read_zip_file(const std::string& path, std::string_view name, std::vector<uint8_t>* out,
                   std::string* error) {
  std::ifstream f;
  uint64_t size = 0;
  return open_file(f, path, size, error) && read_zip_in(from_file(f), size, path, name, out, error);
}

bool read_zip_in(const BytesAt& from, uint64_t file_size, const std::string& path,
                 std::string_view name, std::vector<uint8_t>* out, std::string* error) {
  std::vector<ZipEntry> entries;
  if (!list_open_zip(from, file_size, path, &entries, error)) return false;
  size_t i = 0;
  while (i < entries.size() && !same_name(entries[i].name, name)) ++i;
  if (i == entries.size()) {
    *error = "zip: " + path + " holds no " + std::string(name);
    return false;
  }
  if (out == nullptr) return true;  // only asked whether it holds the file
  return read_zip_entry_in(from, file_size, path, entries[i], out, error);
}

bool read_zip_entry_in(const BytesAt& from, uint64_t file_size, const std::string& path,
                       const ZipEntry& listed, std::vector<uint8_t>* out, std::string* error) {
  ZipEntry e = listed;
  const std::string entry = "zip: entry '" + e.name + "' of " + path;
  if (!reads_method(e.method)) {
    *error = entry + " uses method " + std::to_string(e.method) + kMethodsRead;
    return false;
  }
  std::vector<uint8_t> head(30);
  if (!from(e.data, head) || u32(head, 0) != 0x04034b50) {
    *error = entry + " points at byte " + std::to_string(e.data) +
             ", which is not a local header; the archive is damaged: fetch it again";
    return false;
  }
  if (e.encrypted || (u16(head, 6) & 1) != 0) {
    *error = entry + " is encrypted";
    return false;
  }
  const uint64_t data = uint64_t(e.data) + 30 + u16(head, 26) + u16(head, 28);
  if (data + e.packed > file_size) {
    *error = entry + " runs past the end of the file; the archive is damaged: fetch it again";
    return false;
  }
  std::vector<uint8_t> packed(e.packed);
  if (!packed.empty() && !from(data, packed)) {
    *error = entry + " could not be read";
    return false;
  }
  e.data = 0;  // `packed` starts at the entry's own bytes
  return zip_unpack(packed, e, out, error);
}

const ZipEntry* zip_find(const Zip& zip, std::string_view name) {
  for (const ZipEntry& e : zip.entries) {
    if (same_name(e.name, name)) return &e;
  }
  return nullptr;
}

bool zip_unpack(std::span<const uint8_t> bytes, const ZipEntry& entry, std::vector<uint8_t>* out,
                std::string* error) {
  const std::span<const uint8_t> packed = bytes.subspan(entry.data, entry.packed);
  if (entry.method == 0) {
    if (entry.packed != entry.size) {
      *error = "zip: stored entry '" + entry.name + "' has different packed and unpacked sizes";
      return false;
    }
    out->assign(packed.begin(), packed.end());
  } else if (entry.method == 93 || entry.method == 14 || entry.method == 12) {
    bool truncated = false;
    std::string why;
    const bool ok = entry.method == 93   ? zstd_unpack(packed, *out, truncated, why, entry.size)
                    : entry.method == 12 ? bzip2_unpack(packed, *out, why, entry.size)
                                         : zip_lzma_unpack(packed, entry.size, *out, why);
    if (!ok || truncated || out->size() != entry.size) {
      *error = "zip: entry '" + entry.name + "' does not unpack to its " +
               std::to_string(entry.size) + " bytes (" + (ok ? "cut short" : why) +
               "); the archive is damaged: fetch it again";
      return false;
    }
  } else {
    auto bytes_out = core::inflate_raw(packed, entry.size);
    if (!bytes_out) {
      *error = "zip: entry '" + entry.name + "' does not inflate to its " +
               std::to_string(entry.size) + " bytes; the archive is damaged: fetch it again";
      return false;
    }
    *out = std::move(*bytes_out);
  }
  if (core::crc32(out->data(), out->size()) != entry.crc) {
    *error =
        "zip: entry '" + entry.name + "' fails its CRC-32; the archive is damaged: fetch it again";
    return false;
  }
  return true;
}

uint32_t crc32_of(std::span<const uint8_t> bytes) {
  return core::crc32(bytes.data(), bytes.size());
}

std::vector<uint8_t> write_stored_zip(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> o;
  std::vector<uint32_t> locals;
  for (const auto& [name, data] : files) {
    locals.push_back(uint32_t(o.size()));
    put32(o, 0x04034b50);
    put16(o, 10);
    put16(o, 0);
    put16(o, 0);
    put32(o, 0);
    put32(o, core::crc32(data.data(), data.size()));
    put32(o, uint32_t(data.size()));
    put32(o, uint32_t(data.size()));
    put16(o, uint32_t(name.size()));
    put16(o, 0);
    o.insert(o.end(), name.begin(), name.end());
    o.insert(o.end(), data.begin(), data.end());
  }
  const uint32_t dir_at = uint32_t(o.size());
  for (size_t i = 0; i < files.size(); i++) {
    const auto& [name, data] = files[i];
    put32(o, 0x02014b50);
    put16(o, 20);
    put16(o, 10);
    put16(o, 0);
    put16(o, 0);
    put32(o, 0);
    put32(o, core::crc32(data.data(), data.size()));
    put32(o, uint32_t(data.size()));
    put32(o, uint32_t(data.size()));
    put16(o, uint32_t(name.size()));
    put16(o, 0);
    put16(o, 0);
    put16(o, 0);
    put16(o, 0);
    put32(o, 0);
    put32(o, locals[i]);
    o.insert(o.end(), name.begin(), name.end());
  }
  const uint32_t dir_size = uint32_t(o.size()) - dir_at;
  put32(o, 0x06054b50);
  put16(o, 0);
  put16(o, 0);
  put16(o, uint32_t(files.size()));
  put16(o, uint32_t(files.size()));
  put32(o, dir_size);
  put32(o, dir_at);
  put16(o, 0);
  return o;
}

}  // namespace ge::vfs
