// The map pack's names, its mount as a search path of its own, and its writer.
//
// ge:summary Map packs: the names, the pack mounted on its own, the pack built and written
// ge:keywords map-pack map_pack open_map_pack build_map_pack write_map_pack atomic-write
// ge:skill vfs
// ge:test tests/vfs_map_pack_test.cpp
#include "vfs/map_pack.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <system_error>

#include "vfs/lha.hpp"
#include "vfs/lzma.hpp"
#include "vfs/pak.hpp"
#include "vfs/rar.hpp"
#include "vfs/tar.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace ge::vfs {
namespace {

namespace fs = std::filesystem;

std::string folded(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// "vfs: maps/keep.7z: <why>".
std::string named(const std::string& name, const std::string& why) {
  std::string out = "vfs: ";
  out.append(name).append(": ").append(why);
  return out;
}

bool fail(std::string* error, std::string why) {
  if (error != nullptr) *error = std::move(why);
  return false;
}

}  // namespace

std::string map_pack_name(std::string_view map_file, std::string_view ending) {
  const size_t dot = map_file.rfind('.');
  const size_t slash = map_file.find_last_of("/\\");
  if (dot == std::string_view::npos || dot == 0 ||
      (slash != std::string_view::npos && dot <= slash + 1))
    return {};
  std::string out(map_file.substr(0, dot));
  out += ending;
  return out;
}

std::string_view map_pack_stem(std::string_view file) {
  for (const std::string_view ending : kMapPackEndings) {
    if (file.size() <= ending.size()) continue;
    const std::string_view tail = file.substr(file.size() - ending.size());
    if (same_name(tail, ending)) return file.substr(0, file.size() - ending.size());
  }
  return {};
}

bool open_appended_map_pack(const std::string& name, std::span<const uint8_t> bytes,
                            SearchPath* out) {
  *out = SearchPath{};
  const size_t at = appended_zip_at(bytes);
  if (at == 0) return false;
  std::vector<uint8_t> zip(bytes.begin() + ptrdiff_t(at), bytes.end());
  if (add_archive(out, name, std::move(zip), "", nullptr)) return true;
  *out = SearchPath{};
  return false;
}

bool open_map_pack(const std::string& name, std::vector<uint8_t> bytes, std::string_view map_file,
                   SearchPath* out, std::string* error) {
  *out = SearchPath{};
  std::string why;
  // Packing layers off first (at most four, as anywhere a file is unpacked).
  bool peeled = false;
  for (int layer = 0; layer < 4; ++layer) {
    const Wrapping w = wrapping_of(bytes);
    if (w != Wrapping::gzip && w != Wrapping::zstd && w != Wrapping::xz && w != Wrapping::bzip2)
      break;
    std::vector<uint8_t> under;
    if (!unpack_layer(bytes, under, why)) return fail(error, named(name, why));
    bytes = std::move(under);
    peeled = true;
  }
  const Wrapping w = wrapping_of(bytes);
  const bool pack =
      bytes.size() >= 4 && bytes[0] == 'P' && bytes[1] == 'A' && bytes[2] == 'C' && bytes[3] == 'K';
  if (!pack && w != Wrapping::zip) {
    // Unpacked whole and mounted as a zip of stored entries.
    NamedFiles files;
    if (w == Wrapping::tar) {
      std::vector<TarEntry> entries;
      if (!read_tar(bytes, entries, why)) return fail(error, named(name, why));
      for (const TarEntry& e : entries)
        files.emplace_back(e.name,
                           std::vector<uint8_t>(bytes.begin() + ptrdiff_t(e.data),
                                                bytes.begin() + ptrdiff_t(e.data + e.size)));
    } else if (w == Wrapping::seven) {
      std::vector<SevenEntry> entries;
      if (!read_7z(bytes, entries, why)) return fail(error, named(name, why));
      for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].dir) continue;
        std::vector<uint8_t> file;
        if (!seven_unpack(bytes, i, file, why)) return fail(error, named(name, why));
        files.emplace_back(entries[i].name, std::move(file));
      }
    } else if (w == Wrapping::rar) {
      std::vector<RarEntry> entries;
      if (!read_rar(bytes, entries, why)) return fail(error, named(name, why));
      for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].dir) continue;
        std::vector<uint8_t> file;
        if (!rar_unpack(bytes, i, file, why)) return fail(error, named(name, why));
        files.emplace_back(entries[i].name, std::move(file));
      }
    } else if (w == Wrapping::lha) {
      std::vector<LhaEntry> entries;
      if (!read_lha(bytes, &entries, &why)) return fail(error, named(name, why));
      for (const LhaEntry& e : entries) {
        if (e.method == 'd') continue;
        std::vector<uint8_t> file;
        if (!lha_unpack(bytes, e, &file, &why)) return fail(error, named(name, why));
        files.emplace_back(e.name, std::move(file));
      }
    } else if (peeled && w == Wrapping::none) {
      files.emplace_back(std::string(map_file), std::move(bytes));  // the map alone, packed
    } else {
      return fail(error,
                  "vfs: " + name +
                      " is no archive a map pack can be (a pack, a zip, a 7z, RAR, LHA or tar, "
                      "packed or not); next: build it again");
    }
    bytes = write_stored_zip(files);
  }
  if (!add_archive(out, name, std::move(bytes), "", error)) return false;
  if (find(*out, map_file) == nullptr) {
    *out = SearchPath{};
    return fail(error, "vfs: " + name + " holds no " + std::string(map_file) +
                           ", so it is not that map's pack; next: build it with the map inside");
  }
  return true;
}

bool build_map_pack(const NamedFiles& files, std::string_view map_file, std::vector<uint8_t>* out,
                    bool* zip, std::string* error) {
  // The map first, the rest by folded name, each name once.
  std::vector<std::pair<std::string, const std::vector<uint8_t>*>> rest;
  const std::vector<uint8_t>* map = nullptr;
  std::string map_name;
  std::set<std::string> seen;
  for (const auto& [name, bytes] : files) {
    std::string key = folded(name);
    if (!seen.insert(key).second) continue;
    if (same_name(name, map_file)) {
      map = &bytes;
      map_name = key;
    } else {
      rest.emplace_back(std::move(key), &bytes);
    }
  }
  if (map == nullptr)
    return fail(error, "vfs: a map pack of " + std::string(map_file) +
                           " needs that file among its files; next: add the map");
  std::sort(rest.begin(), rest.end(),
            [](const auto& a, const auto& b) { return a.first < b.first; });
  NamedFiles ordered;
  ordered.reserve(rest.size() + 1);
  ordered.emplace_back(map_name, *map);
  bool fits = map_name.size() <= 55;
  for (const auto& [name, bytes] : rest) {
    fits = fits && name.size() <= 55;
    ordered.emplace_back(name, *bytes);
  }
  if (zip != nullptr) *zip = !fits;
  if (!fits) {
    *out = write_stored_zip(ordered);
    return true;
  }
  return write_pak(ordered, out, error);
}

bool write_map_pack(const std::string& dir, const NamedFiles& files, std::string_view map_file,
                    MapPackWritten* out, std::string* error) {
  std::vector<uint8_t> bytes;
  bool zip = false;
  if (!build_map_pack(files, map_file, &bytes, &zip, error)) return false;
  const std::string name = map_pack_name(folded(map_file), zip ? ".pk3" : ".pak");
  if (name.empty())
    return fail(error, "vfs: " + std::string(map_file) +
                           " has no ending to name a map pack by; next: pass the map's file");
  const fs::path at = fs::path(dir) / name;
  std::error_code ec;
  fs::create_directories(at.parent_path(), ec);
  fs::path tmp = at;
  tmp += ".tmp";
  {
    std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    file.close();  // a full disk may show only here
    if (!file)
      return fail(error,
                  "vfs: could not write " + tmp.string() + "; next: check the folder is writable");
  }
  fs::rename(tmp, at, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return fail(error, "vfs: could not rename onto " + at.string() +
                           "; next: check the folder is writable");
  }
  // One pack a map: the other kind's file of the same name goes (a pack grown past a pack
  // archive's paths became a zip, or the other way).
  fs::remove(fs::path(dir) / map_pack_name(folded(map_file), zip ? ".pak" : ".pk3"), ec);
  if (out != nullptr) {
    out->on_disk = at.string();
    out->zip = zip;
    out->bytes = bytes.size();
    std::set<std::string> names;
    for (const auto& f : files) names.insert(folded(f.first));
    out->files = uint32_t(names.size());
  }
  return true;
}

}  // namespace ge::vfs
