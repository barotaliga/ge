// What an import reads from (import.hpp): a folder, a zip, a disc image or a 7z opened as one
// tree, the game it holds found by its packs, and its packs listed.
//
// ge:summary An import's source opened as a tree, its game found, its packs listed
// ge:keywords import open_tree find_game find_packs zip disc-image 7z installers
// ge:skill classic vfs shooter
// ge:test tests/classic_content_import_test.cpp
#include "shooters_edge/classic/content/import.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <span>
#include <string>

#include "assets/sha256.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "vfs/disc.hpp"
#include "vfs/lha.hpp"
#include "vfs/pak.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

using namespace detail::content_import;

namespace {

size_t depth(std::string_view p) { return size_t(std::count(p.begin(), p.end(), '/')); }

// A file's size and last write time, as a disc image's or an archive's stamp.
std::string stamp_of(const std::string& path) {
  std::error_code ec;
  return std::to_string(static_cast<unsigned long long>(fs::file_size(path, ec))) + " " +
         std::to_string(
             static_cast<long long>(fs::last_write_time(path, ec).time_since_epoch().count()));
}

// The largest release archive read whole into memory: past any game's zip or 7z of its disc.
constexpr uint64_t kArchiveLimit = uint64_t(1) << 31;

// An installer's LHA archives in the tree, their files joined to it under the archive's folder.
void open_installers(Tree* t) {
  std::vector<TreeFile> added;
  for (const TreeFile& f : t->files) {
    const std::string n = lower(last_part(f.path));
    const bool named = n.rfind("resource.", 0) == 0 || n.ends_with(".lha") || n.ends_with(".lzh");
    if (!named || f.size > (uint64_t(400) << 20)) continue;
    auto bytes = std::make_shared<std::vector<uint8_t>>();
    std::string error;
    std::vector<vfs::LhaEntry> entries;
    if (!f.read(bytes.get(), &error) || !vfs::read_lha(*bytes, &entries, &error)) continue;
    const std::string at = parent_of(f.path);
    for (const vfs::LhaEntry& e : entries) {
      if (e.method == 'd') continue;
      std::string name = e.name;
      std::replace(name.begin(), name.end(), '\\', '/');
      added.push_back({at.empty() ? name : std::string(at).append("/").append(name), e.size, 0,
                       // A reader that throws (out of memory) ends the import.
                       // NOLINTNEXTLINE(bugprone-exception-escape)
                       [bytes, e](std::vector<uint8_t>* out, std::string* err, const BytesTold&) {
                         return vfs::lha_unpack(*bytes, e, out, err);
                       }});
    }
  }
  t->files.insert(t->files.end(), added.begin(), added.end());
}

// A release zip listed: its entries read out of it on demand, the archive held in memory.
bool open_zip(const std::string& path, Tree* out, std::string* error) {
  std::error_code ec;
  if (fs::file_size(path, ec) > kArchiveLimit) {
    *error = path + " is larger than a zip this reads whole (2 GiB); unpack it and give its folder";
    return false;
  }
  auto bytes = std::make_shared<std::vector<uint8_t>>();
  if (!read_whole(path, bytes.get(), error)) return false;
  vfs::Zip zip;
  std::string why;
  if (!vfs::read_zip(*bytes, &zip, &why)) {
    *error = path + " is not a zip this reads (" + why + "); unpack it and give its folder";
    return false;
  }
  for (const vfs::ZipEntry& e : zip.entries) {
    std::string name = e.name;
    std::replace(name.begin(), name.end(), '\\', '/');
    if (name.empty() || name.back() == '/') continue;
    // A reader that throws (out of memory) ends the import.
    // NOLINTNEXTLINE(bugprone-exception-escape)
    out->files.push_back(
        {name, e.size, 0, [bytes, e](std::vector<uint8_t>* b, std::string* err, const BytesTold&) {
           return vfs::zip_unpack(*bytes, e, b, err);
         }});
  }
  out->image_stamp = stamp_of(path);
  return true;
}

// A disc's file, a run of sectors at a time so a large one is told as it comes.
bool read_disc_file(const vfs::Disc& disc, const vfs::DiscFile& f, std::vector<uint8_t>* out,
                    std::string* error, const BytesTold& told) {
  constexpr uint32_t kSector = 2048;
  static_assert(kToldEvery % kSector == 0);
  out->clear();
  out->reserve(f.size);
  std::vector<uint8_t> piece;
  vfs::DiscFile run = f;
  while (out->size() < f.size) {
    run.extent = f.extent + static_cast<uint32_t>(out->size() / kSector);
    run.size = static_cast<uint32_t>(std::min<uint64_t>(kToldEvery, f.size - out->size()));
    if (!disc.read_file(run, &piece, error)) return false;
    out->insert(out->end(), piece.begin(), piece.end());
    if (told && out->size() < f.size) told(out->size());
  }
  return true;
}

// A disc image read from the tree at `path`.
bool open_image(const std::string& path, Tree* out, std::string* error) {
  auto disc = std::make_shared<vfs::Disc>();
  if (!vfs::open_disc(path, disc.get(), error)) return false;
  for (const vfs::DiscFile& f : disc->files) {
    // A reader that throws (out of memory) ends the import.
    // NOLINTNEXTLINE(bugprone-exception-escape)
    out->files.push_back(
        {f.path, f.size, 0,
         [disc, f](std::vector<uint8_t>* b, std::string* e, const BytesTold& told) {
           return read_disc_file(*disc, f, b, e, told);
         }});
  }
  out->disc = disc;
  return true;
}

// The one disc image a 7z holds, unpacked into `scratch` and read as the tree.
bool open_seven(const std::string& path, const std::string& scratch, Tree* out,
                std::string* error) {
  std::error_code ec;
  if (scratch.empty()) {
    *error = path + " is a 7z; give a folder to unpack its disc image into, or unpack it yourself";
    return false;
  }
  if (fs::file_size(path, ec) > kArchiveLimit) {
    *error = path + " is larger than a 7z this reads whole (2 GiB); unpack it and give its image";
    return false;
  }
  std::vector<uint8_t> bytes;
  if (!read_whole(path, &bytes, error)) return false;
  vfs::Unpacked one;
  std::string why;
  const auto image = [](std::string_view name) {
    const std::string e = ext_of(name);
    return e == ".mdf" || e == ".iso" || e == ".img" || e == ".bin";
  };
  if (!vfs::unpack_one(std::move(bytes), one, why, image)) {
    *error = "no one disc image to read in " + path + " (" + why +
             "); unpack it and give the game's folder or its image";
    return false;
  }
  const fs::path to = fs::path(scratch) / ("unpacked" + ext_of(one.name));
  if (!write_whole(to, one.bytes, error)) return false;
  out->unpacked = to.string();
  return open_image(to.string(), out, error);
}

// Whether `name` (lower case) is the first numbered pack of a game with mission packs
// ("pak0.pak"; Quake III Arena's "pak0.pk3").
bool first_pack_name(std::string_view name) {
  for (const classic::content::Profile& p : classic::content::kProfiles)
    if (!p.packs.empty() && name == lower(classic::content::pack_name(p, 0))) return true;
  return false;
}

}  // namespace

bool open_tree(const std::string& path, Tree* out, std::string* error, const std::string& scratch) {
  *out = Tree();
  out->source = path;
  std::error_code ec;
  const std::string ext = ext_of(path);
  if (fs::is_regular_file(path, ec) && vfs::is_disc_image(path)) {
    if (!open_image(path, out, error)) return false;
    out->image_stamp = stamp_of(path);
  } else if (fs::is_regular_file(path, ec) && ext == ".zip") {
    if (!open_zip(path, out, error)) return false;
  } else if (fs::is_regular_file(path, ec) && ext == ".7z") {
    if (!open_seven(path, scratch, out, error)) return false;
    out->image_stamp = stamp_of(path);
  } else if (fs::is_directory(path, ec)) {
    const fs::path top(path);
    // A folder linked in (a game folder kept on another disk) is walked like one of its own; the
    // depth below stops a link that loops.
    for (auto it =
             fs::recursive_directory_iterator(top,
                                              fs::directory_options::skip_permission_denied |
                                                  fs::directory_options::follow_directory_symlink,
                                              ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
      if (ec) break;
      if (it.depth() >= 6) it.disable_recursion_pending();
      if (!it->is_regular_file(ec)) continue;
      const fs::path p = it->path();
      out->files.push_back(
          {p.lexically_relative(top).generic_string(), it->file_size(ec),
           static_cast<int64_t>(it->last_write_time(ec).time_since_epoch().count()),
           // A reader that throws (out of memory) ends the import.
           // NOLINTNEXTLINE(bugprone-exception-escape)
           [p](std::vector<uint8_t>* b, std::string* e, const BytesTold& told) {
             return read_whole(p, b, e, told);
           }});
    }
    // A disk lists a folder in any order: by name, one folder is taken in alike everywhere.
    std::sort(out->files.begin(), out->files.end(),
              [](const TreeFile& a, const TreeFile& b) { return a.path < b.path; });
  } else {
    *error = "there is no folder, disc image or release archive at " + path +
             "; give a game's folder, a mounted disc, its .iso, .cue or .mdf, or its .zip or .7z";
    return false;
  }
  std::string prefix;
  if (find_game(*out, &prefix) == nullptr) open_installers(out);
  return true;
}

const classic::content::Profile* find_game(const Tree& tree, std::string* prefix) {
  const classic::content::Profile* best = nullptr;
  size_t best_depth = ~size_t(0);
  for (const classic::content::Profile& p : classic::content::kProfiles) {
    // A game of one named archive: the folder that holds one, the shallowest.
    if (!p.archives.empty()) {
      for (const TreeFile& f : tree.files) {
        const std::string l = lower(f.path);
        const std::string name = last_part(l);
        if (classic::content::archive_of(p, name) == nullptr || depth(l) >= best_depth) continue;
        best_depth = depth(l);
        best = &p;
        *prefix = f.path.substr(0, f.path.size() - name.size());
      }
      continue;
    }
    const std::string base = lower(p.base_dir) + "/";
    const std::string firsts[] = {base + classic::content::pack_name(p, 0),
                                  base + classic::content::zip_name(p, 0)};
    for (const TreeFile& f : tree.files) {
      const std::string l = lower(f.path);
      for (const std::string& want : firsts) {
        if (!l.ends_with(want)) continue;
        const size_t at = l.size() - want.size();
        if (at != 0 && l[at - 1] != '/') continue;
        if (depth(l) < best_depth) {
          best_depth = depth(l);
          best = &p;
          *prefix = f.path.substr(0, at);
        }
      }
    }
  }
  return best;
}

std::vector<FoundPack> find_packs(const Tree& tree, const classic::content::Profile* game,
                                  const PackIdentifier& identify) {
  std::vector<FoundPack> out;
  const auto have = [&](const classic::content::MissionPack* m) {
    return std::any_of(out.begin(), out.end(), [&](const FoundPack& f) { return f.pack == m; });
  };
  std::set<std::string> folders;  // every folder in the tree, lower case, '/' at the end
  for (const TreeFile& f : tree.files) {
    std::string d = lower(parent_of(f.path));
    while (!d.empty()) {
      if (!folders.insert(d + "/").second) break;
      d = parent_of(d);
    }
  }
  std::vector<const TreeFile*> unnamed;  // first packs in no pack's folder
  struct Undecided {
    std::vector<std::pair<const classic::content::Profile*, const classic::content::MissionPack*>>
        by;
    std::string root;
  };
  std::vector<Undecided> undecided;  // in a folder two games' packs are named, neither told apart
  for (const TreeFile& f : tree.files) {
    const std::string l = lower(f.path);
    const std::string name = last_part(l);
    std::string folder = last_part(parent_of(l));
    if (folder.empty()) {  // the pack's own folder pointed at: its name is the source's
      std::string src = fs::path(tree.source).generic_string();
      while (!src.empty() && src.back() == '/') src.pop_back();
      folder = lower(last_part(src));
    }
    if (!first_pack_name(name) || base_like(folder)) continue;
    // In a folder named after a pack: the game whose pack it is, told by the base folder beside
    // it, then by its digest, then by the one game with a pack of that name.
    std::vector<std::pair<const classic::content::Profile*, const classic::content::MissionPack*>>
        by;
    for (const classic::content::Profile& p : classic::content::kProfiles)
      if (const auto* m = classic::content::find_pack(p, folder);
          m != nullptr && name == lower(classic::content::pack_name(p, 0)))
        by.emplace_back(&p, m);
    if (by.empty()) {
      unnamed.push_back(&f);
      continue;
    }
    const std::string above = parent_of(parent_of(l));
    const std::string up = above.empty() ? "" : above + "/";
    const classic::content::Profile* pick = nullptr;
    const classic::content::MissionPack* pack = nullptr;
    for (const auto& [p, m] : by) {
      if (folders.contains(up + lower(p->base_dir) + "/") || (game == p && by.size() > 1)) {
        pick = p;
        pack = m;
        break;
      }
    }
    if (pick == nullptr && by.size() > 1) {
      std::vector<uint8_t> bytes;
      std::string why;
      if (f.read(&bytes, &why)) {
        const classic::content::Profile* g = nullptr;
        if (const auto* m = identify(bytes.size(), assets::sha256_hex(bytes), &g)) {
          pick = g;
          pack = m;
        }
      }
    }
    if (pick == nullptr && by.size() == 1) {
      pick = by[0].first;
      pack = by[0].second;
    }
    const std::string root = parent_of(l);
    if (pick == nullptr) undecided.push_back({std::move(by), root.empty() ? "" : root + "/"});
    if (pick == nullptr || have(pack)) continue;
    out.push_back({pick, pack, root.empty() ? "" : root + "/", "", "", "", true});
  }
  // A pack two games name alike with neither base folder beside it and an unknown digest (the
  // Quake packs' disc, its second pack patched): the game of the other packs beside it, when they
  // all agree on one.
  const classic::content::Profile* beside = nullptr;
  bool agreed = !out.empty();
  for (const FoundPack& f : out) {
    agreed = agreed && (beside == nullptr || beside == f.game);
    beside = f.game;
  }
  for (const Undecided& u : undecided) {
    if (!agreed) break;
    for (const auto& [p, m] : u.by)
      if (p == beside && !have(m)) out.push_back({p, m, u.root, "", "", "", true});
  }
  // Under another folder's name (a disc's `Data/all/pak0.pak`): known by its digest, its other
  // files from the shallowest folder named after it, its patches to the base game from a
  // `patch/<base folder>/` folder.
  for (const TreeFile* f : unnamed) {
    if (f->size > kArchiveLimit) continue;
    std::vector<uint8_t> bytes;
    std::string why;
    if (!f->read(&bytes, &why)) continue;
    const classic::content::Profile* g = nullptr;
    const classic::content::MissionPack* m = identify(bytes.size(), assets::sha256_hex(bytes), &g);
    if (m == nullptr || have(m)) continue;
    FoundPack found{g, m, "", f->path, "", "", false};
    for (const std::string& d : folders) {
      const std::string name = last_part(d.substr(0, d.size() - 1));
      if (name == m->folder && (found.loose.empty() || depth(d) < depth(found.loose)))
        found.loose = d;
      const std::string patch = "patch/" + lower(g->base_dir) + "/";
      if (d.ends_with(patch) && (d.size() == patch.size() || d[d.size() - patch.size() - 1] == '/'))
        found.patch = d;
    }
    out.push_back(found);
  }
  if (game != nullptr)
    out.erase(
        std::remove_if(out.begin(), out.end(), [&](const FoundPack& f) { return f.game != game; }),
        out.end());
  return out;
}

}  // namespace ge::classic::content
