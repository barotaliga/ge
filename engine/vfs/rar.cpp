// RAR archives through libarchive's RAR 4 and RAR 5 readers, from memory; and the stored RAR 5
// writer. This file is the only one that includes libarchive.
//
// ge:summary RAR archives read from memory through libarchive's readers; the stored RAR 5 writer
// ge:keywords rar rar4 rar5 libarchive solid volume encrypted rar5-writer vint
// ge:skill vfs
// ge:test tests/vfs_rar_test.cpp
#include "vfs/rar.hpp"

// On Windows archive_entry.h brings in windows.h, whose min and max macros would break std::min.
#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif
#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <cstring>
#include <memory>

#include "core/inflate.hpp"
#include "core/size.hpp"

// libarchive's temporary-file names draw random bytes through this; reading from memory never
// makes one, so it refuses (ARCHIVE_FATAL) rather than pull in a source of randomness.
extern "C" int archive_random(void* /*buf*/, size_t /*n*/) { return ARCHIVE_FATAL; }

namespace ge::vfs {
namespace {

constexpr uint8_t kRar4[] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x00};
constexpr uint8_t kRar5[] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x01, 0x00};

constexpr const char* kNextWhole =
    "; next: download it again, or unpack it with a RAR tool and name the file inside";

// One volume of a set, and whether it is the set's first, read off the main header (RAR 4: its
// flags' volume and first-volume bits; RAR 5: the archive flags' volume bit and the volume
// number, which only a later volume carries).
struct Volume {
  bool part = false;
  bool first = true;
};

bool get_vint(std::span<const uint8_t> b, size_t& at, uint64_t& v) {
  v = 0;
  for (int shift = 0; shift < 64 && at < b.size(); shift += 7) {
    const uint8_t c = b[at++];
    v |= uint64_t{c & 0x7Fu} << shift;
    if ((c & 0x80) == 0) return true;
  }
  return false;
}

Volume volume_of(std::span<const uint8_t> b) {
  Volume v;
  if (b.size() >= sizeof kRar5 && std::memcmp(b.data(), kRar5, sizeof kRar5) == 0) {
    size_t at = sizeof kRar5 + 4;  // the header's CRC-32
    uint64_t size = 0, type = 0, flags = 0, skip = 0, archive = 0;
    if (!get_vint(b, at, size) || !get_vint(b, at, type) || type != 1) return v;
    if (!get_vint(b, at, flags)) return v;
    if ((flags & 1) != 0 && !get_vint(b, at, skip)) return v;  // the extra area's size
    if ((flags & 2) != 0 && !get_vint(b, at, skip)) return v;  // the data area's size
    if (!get_vint(b, at, archive)) return v;
    v.part = (archive & 1) != 0;
    v.first = (archive & 2) == 0;
  } else if (b.size() >= sizeof kRar4 + 5 && b[sizeof kRar4 + 2] == 0x73) {
    const unsigned flags = b[sizeof kRar4 + 3] | (unsigned{b[sizeof kRar4 + 4]} << 8);
    v.part = (flags & 0x0001) != 0;
    v.first = !v.part || (flags & 0x0100) != 0;
  }
  return v;
}

// The CRC-32 each RAR 5 file header records, in the order the reader numbers the entries (0 where
// a header keeps none, as a directory's). The reader holds a compressed file to its checksum but
// not a stored one, so every file is held to it here. Empty when the headers cannot be walked (an
// encrypted header block, a cut or RAR 4 archive).
std::vector<uint32_t> rar5_crcs(std::span<const uint8_t> b) {
  std::vector<uint32_t> crcs;
  if (b.size() < sizeof kRar5 || std::memcmp(b.data(), kRar5, sizeof kRar5) != 0) return crcs;
  size_t at = sizeof kRar5;
  while (at + 4 < b.size()) {
    size_t p = at + 4;  // past the header's own CRC-32
    uint64_t size = 0, type = 0, flags = 0, extra = 0, data = 0;
    if (!get_vint(b, p, size)) return {};
    const size_t body = p;
    if (size > b.size() - body) return {};
    if (!get_vint(b, p, type) || !get_vint(b, p, flags)) return {};
    if ((flags & 1) != 0 && !get_vint(b, p, extra)) return {};
    if ((flags & 2) != 0 && !get_vint(b, p, data)) return {};
    if (type == 4) return {};  // the headers are encrypted
    if (type == 5) break;      // the end of the archive
    if (type == 2) {
      uint64_t file_flags = 0, unpacked = 0, attributes = 0;
      if (!get_vint(b, p, file_flags) || !get_vint(b, p, unpacked) || !get_vint(b, p, attributes)) {
        return {};
      }
      if ((file_flags & 2) != 0) p += 4;  // the modification time
      uint32_t crc = 0;
      if ((file_flags & 4) != 0) {
        if (p + 4 > body + size) return {};
        crc = b[p] | (uint32_t{b[p + 1]} << 8) | (uint32_t{b[p + 2]} << 16) |
              (uint32_t{b[p + 3]} << 24);
      }
      crcs.push_back(crc);
    }
    if (data > b.size() - body - size) return {};
    at = core::to_size(body + size + data);
  }
  return crcs;
}

struct Closer {
  void operator()(archive* a) const { archive_read_free(a); }
};
using Reader = std::unique_ptr<archive, Closer>;

std::string why(archive* a) {
  const char* s = archive_error_string(a);
  return s != nullptr && *s != 0 ? s : "the reader gave no reason";
}

// The archive opened from memory; null with the reason in `error`.
Reader open_archive(std::span<const uint8_t> bytes, std::string& error) {
  const Volume vol = volume_of(bytes);
  if (vol.part && !vol.first) {
    error =
        "rar: this is a later volume of a set, not a whole archive; next: unpack the set's "
        "first volume with a RAR tool and name the file inside";
    return nullptr;
  }
  Reader a(archive_read_new());
  if (!a) {
    error = "rar: no reader could be made (out of memory); next: free memory and try again";
    return nullptr;
  }
  archive_read_support_format_rar(a.get());
  archive_read_support_format_rar5(a.get());
  if (archive_read_open_memory(a.get(), bytes.data(), bytes.size()) != ARCHIVE_OK) {
    error = "rar: the archive does not open: " + why(a.get()) + kNextWhole;
    return nullptr;
  }
  return a;
}

// The next entry, or false at the end (`done`) or on a fault (the reason in `error`, an
// encrypted entry named as one).
bool next_entry(archive* a, archive_entry*& e, std::string& name, bool& done, std::string& error,
                size_t listed) {
  done = false;
  const int r = archive_read_next_header(a, &e);
  if (r == ARCHIVE_EOF) {
    done = true;
    return false;
  }
  if (r < ARCHIVE_WARN) {
    if (archive_read_has_encrypted_entries(a) > 0) {
      error =
          "rar: the archive is encrypted, and no password can be given; next: unpack it with "
          "a RAR tool and name the file";
    } else {
      error = "rar: the archive's list stops after " + std::to_string(listed) +
              " entries: " + why(a) + kNextWhole;
    }
    return false;
  }
  const char* n = archive_entry_pathname_utf8(e);
  if (n == nullptr) n = archive_entry_pathname(e);
  name = n != nullptr ? n : "";
  for (char& c : name) c = c == '\\' ? '/' : c;
  while (!name.empty() && name.back() == '/') name.pop_back();
  if (archive_entry_is_encrypted(e) != 0) {
    error = "rar: '" + name + "' is encrypted, and no password can be given; next: unpack it " +
            "with a RAR tool and name the file";
    return false;
  }
  return true;
}

void put_vint(std::vector<uint8_t>& o, uint64_t v) {
  while (v >= 0x80) {
    o.push_back(static_cast<uint8_t>(v | 0x80));
    v >>= 7;
  }
  o.push_back(static_cast<uint8_t>(v));
}

void put_u32(std::vector<uint8_t>& o, uint32_t v) {
  for (int i = 0; i < 4; i++) o.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// One header: its CRC-32, its size, then `body` (the type onward).
void put_header(std::vector<uint8_t>& o, const std::vector<uint8_t>& body) {
  std::vector<uint8_t> h;
  put_vint(h, body.size());
  h.insert(h.end(), body.begin(), body.end());
  put_u32(o, core::crc32(h.data(), h.size()));
  o.insert(o.end(), h.begin(), h.end());
}

}  // namespace

bool is_rar(std::span<const uint8_t> b) {
  return (b.size() >= sizeof kRar5 && std::memcmp(b.data(), kRar5, sizeof kRar5) == 0) ||
         (b.size() >= sizeof kRar4 && std::memcmp(b.data(), kRar4, sizeof kRar4) == 0);
}

bool read_rar(std::span<const uint8_t> bytes, std::vector<RarEntry>& out, std::string& error) {
  out.clear();
  Reader a = open_archive(bytes, error);
  if (!a) return false;
  archive_entry* e = nullptr;
  bool done = false;
  RarEntry entry;
  while (next_entry(a.get(), e, entry.name, done, error, out.size())) {
    entry.dir = archive_entry_filetype(e) == AE_IFDIR;
    entry.size = entry.dir || archive_entry_size_is_set(e) == 0
                     ? 0
                     : static_cast<uint64_t>(archive_entry_size(e));
    out.push_back(entry);
  }
  if (!done) out.clear();
  return done;
}

bool rar_unpack(std::span<const uint8_t> bytes, size_t index, std::vector<uint8_t>& out,
                std::string& error, size_t limit) {
  out.clear();
  Reader a = open_archive(bytes, error);
  if (!a) return false;
  archive_entry* e = nullptr;
  bool done = false;
  std::string name;
  // Each earlier entry is passed over by the next header: in a solid archive, whose files share
  // one stream, the reader unpacks it to nowhere so the stream reaches this one.
  for (size_t i = 0; i <= index; i++) {
    if (next_entry(a.get(), e, name, done, error, i)) continue;
    if (done) {
      error = "rar: entry " + std::to_string(index) + " is not in the archive (it holds " +
              std::to_string(i) + "); next: list the archive and name a file in it";
    }
    return false;
  }
  if (archive_entry_size_is_set(e) != 0 && archive_entry_size(e) > 0 &&
      static_cast<uint64_t>(archive_entry_size(e)) > limit) {
    error = "rar: '" + name + "' unpacks to more than " + std::to_string(limit) +
            " bytes; next: unpack it with a RAR tool and name the file inside";
    return false;
  }
  if (archive_entry_size_is_set(e) != 0 && archive_entry_size(e) > 0) {
    // The header's word for it: a damaged one is not worth its memory up front.
    out.reserve(std::min(static_cast<size_t>(archive_entry_size(e)), bytes.size() * 16));
  }
  uint8_t chunk[1 << 16];
  for (;;) {
    const la_ssize_t n = archive_read_data(a.get(), chunk, sizeof chunk);
    if (n == 0) {
      const std::vector<uint32_t> crcs = rar5_crcs(bytes);
      if (index < crcs.size() && crcs[index] != 0 &&
          core::crc32(out.data(), out.size()) != crcs[index]) {
        out.clear();
        error = "rar: '" + name + "' does not unpack: its data is damaged (the CRC-32 fails)" +
                kNextWhole;
        return false;
      }
      return true;
    }
    if (n < 0) {
      out.clear();
      const Volume vol = volume_of(bytes);
      error = "rar: '" + name + "' does not unpack: " + why(a.get()) +
              (vol.part ? "; it may go on in the set's next volume; next: unpack the whole set "
                          "with a RAR tool and name the file"
                        : kNextWhole);
      return false;
    }
    if (out.size() + static_cast<size_t>(n) > limit) {
      out.clear();
      error = "rar: '" + name + "' unpacks to more than " + std::to_string(limit) +
              " bytes; next: unpack it with a RAR tool and name the file inside";
      return false;
    }
    out.insert(out.end(), chunk, chunk + n);
  }
}

std::vector<uint8_t> write_rar(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> o(std::begin(kRar5), std::end(kRar5));
  put_header(o, {1, 0, 0});  // the main header: type 1, no flags, no archive flags
  for (const auto& [name, data] : files) {
    const bool dir = !name.empty() && name.back() == '/';
    const std::string stored = dir ? name.substr(0, name.size() - 1) : name;
    std::vector<uint8_t> h;
    put_vint(h, 2);  // a file header
    put_vint(h, 2);  // a data area follows (an empty one for a directory)
    put_vint(h, dir ? 0 : data.size());
    put_vint(h, dir ? 1 : 4);  // a directory, or a file with its CRC-32
    put_vint(h, dir ? 0 : data.size());
    put_vint(h, dir ? 0x10 : 0x20);  // attributes: a directory or an archived file
    if (!dir) put_u32(h, core::crc32(data.data(), data.size()));
    put_vint(h, 0);  // version 0, not solid, method 0: stored
    put_vint(h, 0);  // made on Windows (the attributes above are its kind)
    put_vint(h, stored.size());
    h.insert(h.end(), stored.begin(), stored.end());
    put_header(o, h);
    if (!dir) o.insert(o.end(), data.begin(), data.end());
  }
  put_header(o, {5, 0, 0});  // the end of the archive: type 5, no flags, the last volume
  return o;
}

}  // namespace ge::vfs
