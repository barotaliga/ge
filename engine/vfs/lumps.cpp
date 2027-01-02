// The lump archives' reader, lookups and fixture writer (lumps.hpp).
//
// ge:summary The lump archives' checked directory, the lookups by place and the fixture writer
// ge:keywords vfs lumps iwad pwad lump marker directory read write refuse bounds folded-name
// ge:skill vfs
// ge:test tests/vfs_lumps_test.cpp
#include "vfs/lumps.hpp"

#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <utility>

#include "vfs/search.hpp"

namespace ge::vfs {
namespace {

constexpr size_t kHeader = 12, kEntry = 16, kName = 8;

uint32_t u32(std::span<const uint8_t> b, size_t at) {
  return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
         uint32_t(b[at + 3]) << 24;
}

void put(std::vector<uint8_t>* out, size_t at, uint32_t v) {
  for (int k = 0; k < 4; ++k) (*out)[at + size_t(k)] = uint8_t(v >> (8 * k));
}

bool refuse(std::string* error, const std::string& what,
            const char* next = "The file is damaged or cut short: copy it again") {
  if (error) *error = what + ". " + next + " (skill: vfs)";
  return false;
}

// A lump's name (8 bytes at most) as one number, folded as `same_name` compares.
uint64_t key_of(std::string_view name) {
  uint64_t key = 0;
  for (size_t k = 0; k < std::min(name.size(), kName); ++k) {
    const char c = name[k] == '\\' ? '/' : name[k];
    key |= uint64_t(uint8_t(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c)) << (8 * k);
  }
  return key;
}

bool one_of(std::string_view name, const std::vector<std::string>& names) {
  return std::any_of(names.begin(), names.end(),
                     [&](const std::string& n) { return same_name(name, n); });
}

// The header's count and directory offset, checked against the file's `size`.
bool read_head(std::span<const uint8_t> head, uint64_t size, LumpDirectory* out, uint32_t* count,
               uint32_t* dir, std::string* error) {
  out->kind = lump_archive_kind(head);
  if (out->kind == LumpArchiveKind::none) {
    return refuse(error, "no IWAD or PWAD in the first 4 bytes",
                  "It is not a lump archive: choose the game's .wad file");
  }
  if (head.size() < kHeader) {
    return refuse(error, std::to_string(size) + " bytes is too short for the 12-byte header");
  }
  *count = u32(head, 4), *dir = u32(head, 8);
  if (*dir > size || *count > (size - *dir) / kEntry) {
    return refuse(error, "the directory (" + std::to_string(*count) + " lumps at byte " +
                             std::to_string(*dir) + ") runs past the file's " +
                             std::to_string(size) + " bytes");
  }
  return true;
}

// Every entry of a directory's bytes, checked against the file's `size`.
bool read_entries(std::span<const uint8_t> entries, uint64_t size, LumpDirectory* out,
                  std::string* error) {
  out->lumps.reserve(entries.size() / kEntry);
  for (size_t at = 0; at < entries.size(); at += kEntry) {
    size_t n = 0;
    while (n < kName && entries[at + 8 + n] != 0) ++n;
    Lump l;
    l.name.assign(reinterpret_cast<const char*>(&entries[at + 8]), n);
    l.offset = u32(entries, at);
    l.size = u32(entries, at + 4);
    if (l.size == 0) {
      l.offset = 0;  // a marker's offset means nothing
    } else if (l.offset > size || l.size > size - l.offset) {
      return refuse(error, "lump " + std::to_string(at / kEntry) + " (" + l.name + ", " +
                               std::to_string(l.size) + " bytes at byte " +
                               std::to_string(l.offset) + ") runs past the file's " +
                               std::to_string(size) + " bytes");
    }
    out->lumps.push_back(std::move(l));
  }
  return true;
}

}  // namespace

LumpArchiveKind lump_archive_kind(std::span<const uint8_t> bytes) {
  if (bytes.size() < 4 || bytes[1] != 'W' || bytes[2] != 'A' || bytes[3] != 'D')
    return LumpArchiveKind::none;
  if (bytes[0] == 'I') return LumpArchiveKind::base;
  return bytes[0] == 'P' ? LumpArchiveKind::patch : LumpArchiveKind::none;
}

bool read_lumps(std::span<const uint8_t> bytes, LumpDirectory* out, std::string* error) {
  *out = {};
  uint32_t count = 0, dir = 0;
  return read_head(bytes, bytes.size(), out, &count, &dir, error) &&
         read_entries(bytes.subspan(dir, count * kEntry), bytes.size(), out, error);
}

bool read_lumps_in(const BytesAt& from, uint64_t size, LumpDirectory* out, std::string* error) {
  *out = {};
  uint8_t head[kHeader] = {};
  const std::span<uint8_t> first(head, size_t(std::min<uint64_t>(size, kHeader)));
  if (!first.empty() && !from(0, first))
    return refuse(error, "its first bytes could not be read", "Check that the file may be opened");
  uint32_t count = 0, dir = 0;
  if (!read_head(first, size, out, &count, &dir, error)) return false;
  std::vector<uint8_t> entries(count * kEntry);
  if (count > 0 && !from(dir, entries))
    return refuse(error, "its directory could not be read", "Check that the file may be opened");
  return read_entries(entries, size, out, error);
}

std::span<const uint8_t> lump_bytes(std::span<const uint8_t> bytes, const Lump& lump) {
  return bytes.subspan(lump.offset, lump.size);
}

bool lumps_between(const SearchPath& sp, const MarkerRange& range, std::vector<FileRef>* out,
                   std::string* error) {
  out->clear();
  bool closed = true;
  std::unordered_map<uint64_t, size_t> places;  // a name's place in `out`, only ever looked up
  for (size_t a = 0; a < sp.sources.size(); ++a) {
    const Source& source = sp.sources[a];
    if (source.kind != SourceKind::lumps || source.shut) continue;
    const std::vector<Lump>& lumps = source.lumps.lumps;
    bool inside = false;
    size_t opened = 0;
    for (size_t i = 0; i < lumps.size(); ++i) {
      const Lump& l = lumps[i];
      if (one_of(l.name, range.starts)) {
        if (!inside) opened = i;
        inside = true;
      } else if (one_of(l.name, range.ends)) {
        inside = false;
      } else if (inside && l.size > 0) {
        const FileRef ref{uint32_t(a), uint32_t(i), l.size};
        const auto [it, fresh] = places.try_emplace(key_of(l.name), out->size());
        if (fresh)
          out->push_back(ref);
        else
          (*out)[it->second] = ref;
      }
    }
    if (inside && closed) {
      closed = refuse(error,
                      "vfs: " + source.path + ": the marker " + lumps[opened].name + " (lump " +
                          std::to_string(opened) + ") is never closed by " +
                          (range.ends.empty() ? std::string("an end marker") : range.ends[0]),
                      "Everything after it was taken: mend the archive in a lump editor");
    }
  }
  return closed;
}

std::vector<std::optional<FileRef>> lump_group(const SearchPath& sp, std::string_view marker,
                                               std::span<const std::string_view> members) {
  for (size_t a = sp.sources.size(); a-- > 0;) {
    const Source& source = sp.sources[a];
    if (source.kind != SourceKind::lumps || source.shut) continue;
    const std::vector<Lump>& lumps = source.lumps.lumps;
    size_t at = lumps.size();
    while (at > 0 && !same_name(lumps[at - 1].name, marker)) --at;  // the last one of the name
    if (at == 0) continue;
    std::vector<std::optional<FileRef>> out(members.size());
    for (size_t i = at; i < lumps.size(); ++i) {
      const auto it = std::find_if(members.begin(), members.end(),
                                   [&](std::string_view m) { return same_name(m, lumps[i].name); });
      if (it == members.end()) break;
      std::optional<FileRef>& slot = out[size_t(it - members.begin())];
      if (slot) break;
      slot = FileRef{uint32_t(a), uint32_t(i), lumps[i].size};
    }
    return out;
  }
  return {};
}

bool write_lumps(LumpArchiveKind kind, const std::vector<LumpSource>& lumps,
                 std::vector<uint8_t>* out, std::string* error) {
  out->assign(kHeader, 0);
  (*out)[0] = kind == LumpArchiveKind::base ? 'I' : 'P';
  (*out)[1] = 'W', (*out)[2] = 'A', (*out)[3] = 'D';
  std::vector<uint32_t> at;
  at.reserve(lumps.size());
  for (const LumpSource& l : lumps) {
    if (l.name.size() > kName) {
      return refuse(error, "the lump name '" + l.name + "' is over 8 bytes", "Shorten it");
    }
    at.push_back(uint32_t(out->size()));
    out->insert(out->end(), l.bytes.begin(), l.bytes.end());
  }
  const size_t dir = out->size();
  put(out, 4, uint32_t(lumps.size()));
  put(out, 8, uint32_t(dir));
  out->resize(dir + lumps.size() * kEntry, 0);
  for (size_t i = 0; i < lumps.size(); ++i) {
    const size_t e = dir + i * kEntry;
    put(out, e, at[i]);
    put(out, e + 4, uint32_t(lumps[i].bytes.size()));
    for (size_t k = 0; k < lumps[i].name.size(); ++k) (*out)[e + 8 + k] = uint8_t(lumps[i].name[k]);
  }
  return true;
}

}  // namespace ge::vfs
