// The search path (search.hpp): mounting game directories and archives, the folded-name index,
// reading a winner.
//
// ge:summary The search path's mounts, its folded-name hash index and its readers
// ge:keywords vfs search-path mount index hash fold read view list pk3dir
// ge:skill vfs
// ge:test tests/vfs_search_test.cpp
#include "vfs/search.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "core/read_file.hpp"

namespace ge::vfs {
namespace {

namespace fs = std::filesystem;

char fold(char c) {
  if (c == '\\') return '/';
  return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
}

uint64_t hash_of(std::string_view name) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (char c : name) {
    h ^= uint8_t(fold(c));
    h *= 0x100000001b3ull;
  }
  return h;
}

bool folded_equal(std::string_view stored, std::string_view query) {
  if (stored.size() != query.size()) return false;
  for (size_t i = 0; i < stored.size(); ++i) {
    if (stored[i] != fold(query[i])) return false;
  }
  return true;
}

// The slot `name` sits in, or the empty slot it would take.
size_t probe(const SearchPath& sp, std::string_view name, uint64_t h) {
  const size_t mask = sp.slots.size() - 1;
  for (size_t at = size_t(h) & mask;; at = (at + 1) & mask) {
    const SearchPath::Slot& s = sp.slots[at];
    if (!s.used) return at;
    if (s.hash == h && folded_equal({sp.names.data() + s.name_at, s.name_len}, name)) return at;
  }
}

void grow(SearchPath& sp) {
  std::vector<SearchPath::Slot> old = std::move(sp.slots);
  sp.slots.assign(old.empty() ? 64 : old.size() * 2, SearchPath::Slot{});
  for (const SearchPath::Slot& s : old) {
    if (!s.used) continue;
    const std::string_view name{sp.names.data() + s.name_at, s.name_len};
    sp.slots[probe(sp, name, s.hash)] = s;
  }
}

// Files the source `src` holds become the winners of their names.
void index_source(SearchPath& sp, uint32_t src) {
  const Source& s = sp.sources[src];
  const auto add = [&](std::string_view name, uint32_t entry, uint64_t size) {
    if (name.empty()) return;
    if ((sp.files + 1) * 2 > sp.slots.size()) grow(sp);
    const uint64_t h = hash_of(name);
    SearchPath::Slot& slot = sp.slots[probe(sp, name, h)];
    if (!slot.used) {
      slot.used = true;
      slot.hash = h;
      slot.name_at = uint32_t(sp.names.size());
      slot.name_len = uint32_t(name.size());
      for (char c : name) sp.names.push_back(fold(c));
      ++sp.files;
    }
    slot.ref = FileRef{src, entry, size};
  };
  switch (s.kind) {
    case SourceKind::pack:
      for (size_t i = 0; i < s.pak.entries.size(); ++i) {
        add(s.pak.entries[i].path, uint32_t(i), s.pak.entries[i].size);
      }
      break;
    case SourceKind::zip:
      for (size_t i = 0; i < s.zip.entries.size(); ++i) {
        const ZipEntry& e = s.zip.entries[i];
        if (!e.name.empty() && (e.name.back() == '/' || e.name.back() == '\\')) continue;
        add(e.name, uint32_t(i), e.size);
      }
      break;
    case SourceKind::lumps:
      for (size_t i = 0; i < s.lumps.lumps.size(); ++i) {
        add(s.lumps.lumps[i].name, uint32_t(i), s.lumps.lumps[i].size);
      }
      break;
    case SourceKind::directory:
      for (size_t i = 0; i < s.files.size(); ++i) add(s.files[i], uint32_t(i), s.file_sizes[i]);
      break;
  }
}

std::string lower(std::string s) {
  for (char& c : s) c = fold(c);
  return s;
}

bool ends_with(const std::string& s, std::string_view tail) {
  return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

// `pak<digits>.pak`'s number, or -1.
int64_t pak_number(const std::string& folded) {
  if (folded.size() < 8 || folded.size() > 13 || folded.compare(0, 3, "pak") != 0 ||
      !ends_with(folded, ".pak")) {
    return -1;
  }
  int64_t n = 0;
  for (size_t i = 3; i < folded.size() - 4; ++i) {
    if (folded[i] < '0' || folded[i] > '9') return -1;
    n = n * 10 + (folded[i] - '0');
  }
  return n;
}

bool unreadable(const std::string& path, std::string* error) {
  if (error)
    *error = "vfs: " + path + " cannot be read; next: check it exists, is readable and is whole";
  return false;
}

bool read_disk(const std::string& path, std::vector<uint8_t>* out, std::string* error) {
  return core::read_file(path, *out) || unreadable(path, error);
}

// Every file under `dir` ('/' separated, relative) in name order; with `skip_archives`, not the
// game directory's own packs, pk3s and what is inside its pk3dirs.
bool walk(const fs::path& dir, bool skip_archives, std::vector<std::string>* files,
          std::vector<uint64_t>* sizes, std::string* error) {
  std::error_code ec;
  std::vector<std::pair<std::string, uint64_t>> found;
  fs::recursive_directory_iterator it(dir, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    const fs::path rel = it->path().lexically_relative(dir);
    const std::string top = lower(rel.begin()->string());
    if (skip_archives && it->is_directory(ec) && it.depth() == 0 && ends_with(top, ".pk3dir")) {
      it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file(ec)) continue;
    if (skip_archives && it.depth() == 0 && (ends_with(top, ".pak") || ends_with(top, ".pk3"))) {
      continue;
    }
    found.emplace_back(rel.generic_string(), uint64_t(it->file_size(ec)));
  }
  if (ec) {
    if (error)
      *error = "vfs: " + dir.string() + ": " + ec.message() + "; next: check the directory";
    return false;
  }
  std::sort(found.begin(), found.end());
  for (auto& [name, size] : found) {
    files->push_back(std::move(name));
    sizes->push_back(size);
  }
  return true;
}

// An archive's name without its folder and ending when it is one an archive mounts from its own
// top folder (`pak1.pak`, `extras.pk3`, `more.pkz`), folded; empty for any other name, one in a
// folder and one turned off by a leading `_`.
std::string inner_archive_stem(std::string_view name) {
  if (name.empty() || name[0] == '_' || name.find_first_of("/\\") != std::string_view::npos) {
    return {};
  }
  const std::string folded = lower(std::string(name));
  for (const std::string_view ending : {".pak", ".pk3", ".pkz"}) {
    if (folded.size() > ending.size() && ends_with(folded, ending)) {
      return folded.substr(0, folded.size() - ending.size());
    }
  }
  return {};
}

// Whether `sp` holds a file `maps/<stem>.<any ending>`: an archive named for one map and carrying
// it is that map's pack, opened when the map is asked for and never mounted with the rest.
bool holds_own_map(const SearchPath& sp, const std::string& stem) {
  const std::string head = "maps/" + stem + ".";
  for (const SearchPath::Slot& slot : sp.slots) {
    if (!slot.used || slot.name_len <= head.size()) continue;
    if (std::string_view(sp.names).substr(slot.name_at, head.size()) == head) return true;
  }
  return false;
}

bool mount_archive(SearchPath* sp, const std::string& name, core::FileBytes bytes,
                   const std::string& game, std::string* error, int depth);

constexpr int kInnerDepth = 4;  // archives inside archives are followed this deep, no deeper

// Mounts the archives in the top folder of the archive `sp.sources[at]` over it, in the order a
// game directory's are (numbered packs by number, the others by name), each followed in turn. One
// that does not read as an archive stays the plain file it was indexed as.
void mount_inner(SearchPath& sp, uint32_t at, int depth) {
  if (depth >= kInnerDepth) return;
  struct Inner {
    int64_t number;
    std::string stem, name;
    uint32_t entry;
    uint64_t size;
  };
  std::vector<Inner> inner;
  {
    const Source& s = sp.sources[at];
    const auto note = [&](const std::string& name, size_t entry, uint64_t size) {
      std::string stem = inner_archive_stem(name);
      if (stem.empty()) return;
      const int64_t n = pak_number(lower(name));
      inner.push_back({n < 0 ? INT64_MAX : n, std::move(stem), name, uint32_t(entry), size});
    };
    if (s.kind == SourceKind::pack) {
      for (size_t i = 0; i < s.pak.entries.size(); ++i) {
        note(s.pak.entries[i].path, i, s.pak.entries[i].size);
      }
    } else if (s.kind == SourceKind::zip) {
      for (size_t i = 0; i < s.zip.entries.size(); ++i) {
        note(s.zip.entries[i].name, i, s.zip.entries[i].size);
      }
    }
  }
  std::sort(inner.begin(), inner.end(), [](const Inner& a, const Inner& b) {
    return a.number != b.number ? a.number < b.number : lower(a.name) < lower(b.name);
  });
  for (const Inner& in : inner) {
    // One stored as it is needs no copy: it is a run of the outer archive's bytes.
    const FileRef file{at, in.entry, in.size};
    core::FileBytes bytes = sp.sources[at].bytes.part(view(sp, file));
    if (bytes.empty()) {
      std::vector<uint8_t> own;
      if (!read(sp, file, &own, nullptr)) continue;
      bytes = core::FileBytes(std::move(own));
    }
    // Read on its own first: a map's pack is told by what it holds, and a file that is no archive
    // must leave nothing behind.
    SearchPath alone;
    const std::string name = sp.sources[at].path + "/" + in.name;
    if (!mount_archive(&alone, name, std::move(bytes), sp.sources[at].game, nullptr, depth + 1)) {
      continue;
    }
    if (holds_own_map(alone, in.stem)) continue;
    const auto first = uint32_t(sp.sources.size());
    for (Source& s : alone.sources) sp.sources.push_back(std::move(s));
    for (uint32_t i = first; i < sp.sources.size(); ++i) index_source(sp, i);
  }
}

bool mount_archive(SearchPath* sp, const std::string& name, core::FileBytes bytes,
                   const std::string& game, std::string* error, int depth) {
  Source s;
  s.path = name;
  s.game = game;
  s.bytes = std::move(bytes);
  std::string why;
  const bool pack = s.bytes.size() >= 4 && s.bytes[0] == 'P' && s.bytes[1] == 'A' &&
                    s.bytes[2] == 'C' && s.bytes[3] == 'K';
  if (pack) {
    s.kind = SourceKind::pack;
    if (!read_pak(s.bytes, &s.pak, &why)) {
      if (error) *error = "vfs: " + name + ": " + why;
      return false;
    }
  } else if (lump_archive_kind(s.bytes) != LumpArchiveKind::none) {
    s.kind = SourceKind::lumps;
    if (!read_lumps(s.bytes, &s.lumps, &why)) {
      if (error) *error = "vfs: " + name + ": " + why;
      return false;
    }
  } else {
    s.kind = SourceKind::zip;
    if (!read_zip(s.bytes, &s.zip, &why)) {
      if (error) {
        *error = "vfs: " + name + ": not a pack, and as a zip: " + why +
                 "; next: fetch the archive again";
      }
      return false;
    }
  }
  sp->sources.push_back(std::move(s));
  const auto at = uint32_t(sp->sources.size() - 1);
  index_source(*sp, at);
  mount_inner(*sp, at, depth);
  return true;
}

}  // namespace

bool add_archive(SearchPath* sp, const std::string& name, std::vector<uint8_t> bytes,
                 const std::string& game, std::string* error) {
  return mount_archive(sp, name, core::FileBytes(std::move(bytes)), game, error, 0);
}

bool add_archive(SearchPath* sp, const std::string& name, core::FileBytes bytes,
                 const std::string& game, std::string* error) {
  return mount_archive(sp, name, std::move(bytes), game, error, 0);
}

bool add_archive_file(SearchPath* sp, const std::string& at, const std::string& game,
                      std::string* error) {
  core::FileBytes bytes;
  if (!core::share_file(at, bytes)) return unreadable(at, error);
  return mount_archive(sp, at, std::move(bytes), game, error, 0);
}

bool add_archive_from(SearchPath* sp, const std::string& name, BytesAt from, uint64_t size,
                      const std::string& game, std::string* error) {
  Source s;
  s.path = name;
  s.game = game;
  s.from = std::move(from);
  s.from_size = size;
  uint8_t magic[4] = {};
  std::string why = "it is too short or could not be read";
  bool ok = size >= 4 && s.from(0, magic);
  if (ok && magic[0] == 'P' && magic[1] == 'A') {
    s.kind = SourceKind::pack;
    ok = read_pak_in(s.from, size, &s.pak, &why);
  } else if (ok && lump_archive_kind(magic) != LumpArchiveKind::none) {
    s.kind = SourceKind::lumps;
    ok = read_lumps_in(s.from, size, &s.lumps, &why);
  } else if (ok) {
    s.kind = SourceKind::zip;
    ok = list_zip_in(s.from, size, name, &s.zip.entries, &why);
  }
  if (!ok) {
    if (error) *error = "vfs: " + name + ": " + why;
    return false;
  }
  sp->sources.push_back(std::move(s));
  index_source(*sp, uint32_t(sp->sources.size() - 1));
  return true;
}

bool add_directory(SearchPath* sp, const std::string& dir, const std::string& game,
                   std::string* error) {
  Source s;
  s.kind = SourceKind::directory;
  s.path = dir;
  s.game = game;
  if (!walk(fs::path(dir), false, &s.files, &s.file_sizes, error)) return false;
  sp->sources.push_back(std::move(s));
  index_source(*sp, uint32_t(sp->sources.size() - 1));
  return true;
}

bool add_file(SearchPath* sp, const std::string& dir, const std::string& name,
              const std::string& game, std::string* error) {
  std::error_code ec;
  const fs::path at = fs::path(dir) / name;
  const uintmax_t size = fs::file_size(at, ec);
  if (ec || !fs::is_regular_file(at, ec)) {
    if (error) *error = "vfs: " + at.string() + " is not a file";
    return false;
  }
  Source s;
  s.kind = SourceKind::directory;
  s.path = dir;
  s.game = game;
  s.files = {name};
  s.file_sizes = {uint64_t(size)};
  sp->sources.push_back(std::move(s));
  index_source(*sp, uint32_t(sp->sources.size() - 1));
  return true;
}

std::vector<std::string> game_archives(const std::string& root, const std::string& game,
                                       const GameLayout& layout) {
  const fs::path dir = fs::path(root) / game;
  std::vector<std::pair<std::pair<int64_t, std::string>, std::string>> packs;  // (n, folded), name
  std::vector<std::pair<std::string, std::string>> others, top;  // folded name, name on disk
  const auto zip_ending = [&layout](const std::string& folded) {
    for (const std::string& e : layout.zip_endings)
      if (ends_with(folded, e)) return true;
    return false;
  };
  const auto starts_with_any = [](const std::string& folded, const std::vector<std::string>& of) {
    return std::any_of(of.begin(), of.end(),
                       [&folded](const std::string& p) { return folded.starts_with(p); });
  };
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
    const std::string name = e.path().filename().string(), folded = lower(name);
    if (layout.pak_prefix && !folded.empty() && folded[0] == '.') continue;      // hidden: not one
    if (layout.underscore_off && !folded.empty() && folded[0] == '_') continue;  // turned off
    if (starts_with_any(folded, layout.off_prefixes)) continue;  // another program's
    const bool file = e.is_regular_file(ec);
    const bool archive = file && (ends_with(folded, ".pak") || zip_ending(folded));
    const bool mounted =
        archive || (layout.pk3dir && e.is_directory(ec) && ends_with(folded, ".pk3dir"));
    if (mounted && starts_with_any(folded, layout.top_prefixes)) {
      top.emplace_back(folded, name);
    } else if (layout.pak_prefix && archive && folded.size() > 3 &&
               folded.compare(0, 3, "pak") == 0 && folded[3] >= '0' && folded[3] <= '9') {
      int64_t n = 0;
      for (size_t i = 3; i < folded.size() && folded[i] >= '0' && folded[i] <= '9'; ++i)
        n = n * 10 + (folded[i] - '0');
      packs.push_back({{n, folded}, name});
    } else if (!layout.pak_prefix && file && pak_number(folded) >= 0) {
      packs.push_back({{pak_number(folded), folded}, name});
    } else if (mounted) {
      others.emplace_back(folded, name);
    }
  }
  std::sort(packs.begin(), packs.end());
  std::sort(others.begin(), others.end());
  std::sort(top.begin(), top.end());
  std::vector<std::string> out;
  out.reserve(packs.size() + others.size() + top.size());
  for (const auto& p : packs) out.push_back((dir / p.second).string());
  for (const auto& o : others) out.push_back((dir / o.second).string());
  for (const auto& t : top) out.push_back((dir / t.second).string());
  return out;
}

bool add_game(SearchPath* sp, const std::string& root, const std::string& game, std::string* error,
              const GameLayout& layout) {
  const fs::path dir = fs::path(root) / game;
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) {
    if (error) {
      *error = "vfs: the game directory " + dir.string() +
               " is not there; next: check the root and the game's name";
    }
    return false;
  }
  const auto mount_loose = [&] {
    Source loose;
    loose.kind = SourceKind::directory;
    loose.path = dir.string();
    loose.game = game;
    if (!walk(dir, true, &loose.files, &loose.file_sizes, error)) return false;
    sp->sources.push_back(std::move(loose));
    index_source(*sp, uint32_t(sp->sources.size() - 1));
    return true;
  };
  if (layout.archives_over_loose && !mount_loose()) return false;
  for (const std::string& at : game_archives(root, game, layout)) {
    if (fs::is_directory(at, ec)) {
      if (!add_directory(sp, at, game, error)) return false;
      continue;
    }
    if (!add_archive_file(sp, at, game, error)) return false;
  }
  return layout.archives_over_loose || mount_loose();
}

bool read_from_pack(const std::string& pack, std::string_view path, std::vector<uint8_t>* out,
                    std::string* error) {
  constexpr size_t kHeader = 12, kEntry = 64, kPath = 56;
  std::ifstream f(pack, std::ios::binary);
  const auto refuse = [&](const std::string& why) {
    if (error) *error = "vfs: " + pack + ": " + why;
    return false;
  };
  uint8_t head[kHeader];
  if (!f || !f.read(reinterpret_cast<char*>(head), kHeader) || head[0] != 'P')
    return refuse("not a pack or a zip");
  if (head[1] == 'K') {
    std::string why;
    if (read_zip_file(pack, path, out, &why)) return true;
    if (error) *error = "vfs: " + why;
    return false;
  }
  if (head[1] != 'A' || head[2] != 'C' || head[3] != 'K') return refuse("not a pack or a zip");
  const auto u32 = [](const uint8_t* b) {
    return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
  };
  const uint32_t dir = u32(head + 4), len = u32(head + 8);
  if (len % kEntry != 0) return refuse("its directory is not whole entries");
  std::vector<uint8_t> entries(len);
  f.seekg(dir);
  if (!f.read(reinterpret_cast<char*>(entries.data()), std::streamsize(len)))
    return refuse("its directory runs past its end");
  for (size_t at = 0; at < len; at += kEntry) {
    size_t n = 0;
    while (n < kPath && entries[at + n] != 0) ++n;
    bool same = n == path.size();
    for (size_t i = 0; same && i < n; ++i) same = fold(char(entries[at + i])) == fold(path[i]);
    if (!same) continue;
    if (out == nullptr) return true;  // only asked whether it holds the file
    const uint32_t offset = u32(&entries[at + kPath]), size = u32(&entries[at + kPath + 4]);
    out->resize(size);
    f.seekg(offset);
    if (!f.read(reinterpret_cast<char*>(out->data()), std::streamsize(size)))
      return refuse(std::string(path) + " runs past its end");
    return true;
  }
  return refuse("holds no " + std::string(path));
}

namespace {

// The file `path` ('/' separated) under `dir`, each part matched in any letter case.
bool loose_has(const fs::path& dir, std::string_view path) {
  fs::path at = dir;
  std::error_code ec;
  while (!path.empty()) {
    const size_t cut = path.find('/');
    const std::string_view part = path.substr(0, cut);
    path = cut == std::string_view::npos ? std::string_view() : path.substr(cut + 1);
    if (part.empty()) continue;
    if (fs::exists(at / std::string(part), ec)) {
      at /= std::string(part);
      continue;
    }
    bool found = false;
    for (const fs::directory_entry& e : fs::directory_iterator(at, ec)) {
      const std::string name = e.path().filename().string();
      bool same = name.size() == part.size();
      for (size_t i = 0; same && i < name.size(); ++i) same = fold(name[i]) == fold(part[i]);
      if (same) {
        at = e.path();
        found = true;
        break;
      }
    }
    if (!found) return false;
  }
  return fs::is_regular_file(at, ec);
}

}  // namespace

bool archive_has(const std::string& at, std::string_view path) {
  std::error_code ec;
  if (fs::is_directory(at, ec)) return loose_has(at, path);
  std::ifstream f(at, std::ios::binary);
  char magic[4] = {};
  if (!f || !f.read(magic, 4)) return false;
  if (magic[0] == 'P' && magic[1] == 'A' && magic[2] == 'C' && magic[3] == 'K') {
    std::string why;
    return read_from_pack(at, path, nullptr, &why);
  }
  // A zip: mounted, then asked, so an archive inside it answers too.
  std::string why;
  SearchPath one;
  return add_archive_file(&one, at, "", &why) && find(one, path) != nullptr;
}

bool game_has_file(const std::string& root, const std::string& game, std::string_view path,
                   const GameLayout& layout) {
  const fs::path dir = fs::path(root) / game;
  if (loose_has(dir, path)) return true;
  for (const std::string& at : game_archives(root, game, layout))
    if (archive_has(at, path)) return true;
  return false;
}

bool shut_sources(SearchPath* sp, const std::vector<bool>& shut) {
  bool changed = false;
  for (size_t i = 0; i < sp->sources.size(); ++i) {
    const bool now = i < shut.size() && shut[i];
    changed = changed || sp->sources[i].shut != now;
    sp->sources[i].shut = now;
  }
  if (!changed) return false;
  sp->slots.clear();
  sp->names.clear();
  sp->files = 0;
  for (uint32_t i = 0; i < sp->sources.size(); ++i)
    if (!sp->sources[i].shut) index_source(*sp, i);
  return true;
}

const FileRef* find(const SearchPath& sp, std::string_view path) {
  if (sp.slots.empty() || path.empty()) return nullptr;
  const SearchPath::Slot& s = sp.slots[probe(sp, path, hash_of(path))];
  return s.used ? &s.ref : nullptr;
}

int find_any(const SearchPath& sp, std::span<const std::string> paths, const FileRef** out) {
  int best = -1;
  const FileRef* file = nullptr;
  for (size_t i = 0; i < paths.size(); i++)
    if (const FileRef* f = find(sp, paths[i]); f && (!file || f->source > file->source))
      file = f, best = static_cast<int>(i);
  if (out) *out = file;
  return best;
}

std::optional<FileRef> find_below(const SearchPath& sp, std::string_view path, size_t sources) {
  if (path.empty()) return std::nullopt;
  std::string folded(path);
  for (char& c : folded) c = fold(c);
  for (size_t i = std::min(sources, sp.sources.size()); i-- > 0;) {
    const Source& s = sp.sources[i];
    if (s.shut) continue;
    const auto src = static_cast<uint32_t>(i);
    switch (s.kind) {
      case SourceKind::pack:
        for (size_t k = 0; k < s.pak.entries.size(); ++k)
          if (folded_equal(folded, s.pak.entries[k].path))
            return FileRef{src, uint32_t(k), s.pak.entries[k].size};
        break;
      case SourceKind::zip:
        for (size_t k = 0; k < s.zip.entries.size(); ++k)
          if (folded_equal(folded, s.zip.entries[k].name))
            return FileRef{src, uint32_t(k), s.zip.entries[k].size};
        break;
      case SourceKind::lumps:
        for (size_t k = s.lumps.lumps.size(); k-- > 0;)  // the last of a name, as the index has it
          if (folded_equal(folded, s.lumps.lumps[k].name))
            return FileRef{src, uint32_t(k), s.lumps.lumps[k].size};
        break;
      case SourceKind::directory:
        for (size_t k = 0; k < s.files.size(); ++k)
          if (folded_equal(folded, s.files[k])) return FileRef{src, uint32_t(k), s.file_sizes[k]};
        break;
    }
  }
  return std::nullopt;
}

std::span<const uint8_t> view(const SearchPath& sp, const FileRef& file) {
  const Source& s = sp.sources[file.source];
  if (s.from) return {};  // not in memory
  if (s.kind == SourceKind::pack) return pak_file(s.bytes, s.pak.entries[file.entry]);
  if (s.kind == SourceKind::lumps) return lump_bytes(s.bytes, s.lumps.lumps[file.entry]);
  if (s.kind == SourceKind::zip) {
    const ZipEntry& e = s.zip.entries[file.entry];
    // The reader checked the packed bytes lie inside the archive; a stored entry whose two sizes
    // disagree is damaged, and `read` refuses it on its checksum.
    if (e.method == 0 && e.packed == e.size) {
      return std::span<const uint8_t>(s.bytes).subspan(e.data, e.packed);
    }
  }
  return {};
}

bool read(const SearchPath& sp, const FileRef& file, std::vector<uint8_t>* out,
          std::string* error) {
  const Source& s = sp.sources[file.source];
  switch (s.kind) {
    case SourceKind::pack: {
      if (s.from) {
        const PakEntry& e = s.pak.entries[file.entry];
        out->resize(e.size);
        if (e.size == 0 || s.from(e.offset, *out)) return true;
        if (error) *error = "vfs: " + s.path + ": " + e.path + " could not be read";
        return false;
      }
      const std::span<const uint8_t> b = view(sp, file);
      out->assign(b.begin(), b.end());
      return true;
    }
    case SourceKind::lumps: {
      const Lump& l = s.lumps.lumps[file.entry];
      if (s.from) {
        out->resize(l.size);
        if (l.size == 0 || s.from(l.offset, *out)) return true;
        if (error) *error = "vfs: " + s.path + ": " + l.name + " could not be read";
        return false;
      }
      const std::span<const uint8_t> b = view(sp, file);
      out->assign(b.begin(), b.end());
      return true;
    }
    case SourceKind::zip: {
      std::string why;
      const ZipEntry& e = s.zip.entries[file.entry];
      if (!(s.from ? read_zip_entry_in(s.from, s.from_size, s.path, e, out, &why)
                   : zip_unpack(s.bytes, e, out, &why))) {
        if (error) *error = "vfs: " + s.path + ": " + why;
        return false;
      }
      return true;
    }
    case SourceKind::directory:
      return read_disk((fs::path(s.path) / s.files[file.entry]).string(), out, error);
  }
  return false;
}

bool deflated(const SearchPath& sp, const FileRef& file, std::span<const uint8_t>* out) {
  if (file.source >= sp.sources.size()) return false;
  const Source& s = sp.sources[file.source];
  if (s.kind != SourceKind::zip || file.entry >= s.zip.entries.size()) return false;
  const ZipEntry& e = s.zip.entries[file.entry];
  if (e.method != 8 || uint64_t(e.data) + e.packed > s.bytes.size()) return false;
  *out = std::span<const uint8_t>(s.bytes).subspan(e.data, e.packed);
  return true;
}

std::string_view stored_name(const SearchPath& sp, const FileRef& file) {
  const Source& s = sp.sources[file.source];
  switch (s.kind) {
    case SourceKind::pack:
      return s.pak.entries[file.entry].path;
    case SourceKind::zip:
      return s.zip.entries[file.entry].name;
    case SourceKind::lumps:
      return s.lumps.lumps[file.entry].name;
    case SourceKind::directory:
      return s.files[file.entry];
  }
  return {};
}

std::vector<Listed> list(const SearchPath& sp) {
  std::vector<Listed> out;
  out.reserve(sp.files);
  for (const SearchPath::Slot& s : sp.slots) {
    if (s.used) out.push_back({{sp.names.data() + s.name_at, s.name_len}, s.ref});
  }
  std::sort(out.begin(), out.end(),
            [](const Listed& a, const Listed& b) { return a.name < b.name; });
  return out;
}

}  // namespace ge::vfs
