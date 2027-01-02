// The finder's walk over folders, archives and disc images (find_games.hpp § Where it looks).
//
// ge:summary The game finder's walk: folders nearest first, links last, archives listed by seeks
// ge:keywords find-games walk breadth-first symlink loop unreadable-folder zip disc installer
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#include <algorithm>
#include <array>
#include <deque>
#include <filesystem>
#include <set>
#include <system_error>

#include "shooters_edge/classic/content/find_games_internal.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"

namespace ge::classic::content::detail::find {

namespace fs = std::filesystem;
using namespace detail::content_import;

namespace {

constexpr uint64_t kLeastArchive = uint64_t(1) << 20;  // no game's pack is in a smaller one
constexpr int kDeepest = 32;                           // below where the search starts
constexpr int kDeepestLink = 4;                        // below a link that leads out of it
constexpr size_t kMostArchives = 2000;

// A pack by its ending; a lump archive only when a game is played from one of its name, as a
// player's disk holds many of a level or two.
bool pack_ending(std::string_view name) {
  return name.ends_with(".pak") || name.ends_with(".pk3") ||
         (name.ends_with(".wad") && archive_game(name) != nullptr);
}

bool numbered_of_any(std::string_view name) {
  return std::ranges::any_of(kProfiles, [&](const Profile& p) { return game_pack(p, name); });
}

bool installer(std::string_view name) {
  return name == "resource.1" || name.ends_with(".lha") || name.ends_with(".lzh");
}

// A mod's own program beside its content, of any of the games.
bool program(std::string_view name) {
  static constexpr std::array kNames = {"progs.dat",   "qwprogs.dat", "qwprogs.qvm",
                                        "gamex86.dll", "gamei386.so", "gamex86_64.so",
                                        "gamex64.dll"};
  return std::ranges::find(kNames, name) != kNames.end();
}

// Folders with nothing of a player's in them, and the system's that answer for devices.
bool passed_over(const fs::path& dir, const std::string& name) {
  static constexpr std::array kNames = {".git", "node_modules", "$recycle.bin",
                                        "system volume information"};
  if (std::ranges::find(kNames, lower(name)) != kNames.end()) return true;
  static constexpr std::array kTop = {"proc", "sys", "dev"};
  return dir == dir.root_path() && std::ranges::find(kTop, name) != kTop.end();
}

bool within(const std::string& path, const std::string& root) {
  if (path == root) return true;
  return path.starts_with(root.ends_with('/') ? root : root + "/");
}

// Every path is kept with '/' between its parts, on Windows too: the finder splits them by it, as
// it does an archive's names.
struct Walk {
  const FindOptions& opts;
  FindReport& report;
  Walked out;
  Sources sources;
  std::set<std::string> seen;  // folders by where they really are
  std::vector<std::string> skip, roots;
  struct Dir {
    fs::path path;
    std::string real;
    int left;  // levels it may still go down
  };
  std::deque<Dir> todo;
  std::vector<std::pair<fs::path, int>> links;
  size_t archives = 0;

  void add(const std::string& source, const std::string& inside, const std::string& dir,
           const std::string& name, uint64_t size) {
    RawPack p;
    p.file.source = source;
    p.file.inside = inside;
    p.file.size = size;
    p.dir = dir;
    p.name = lower(name);
    out.packs.push_back(std::move(p));
  }

  // The packs a listing of `source` holds. Only those that may be a game's: a mod's zip is not
  // opened to find out which mod it is.
  void add_listed(const std::string& source,
                  const std::vector<std::pair<std::string, uint64_t>>& l) {
    for (const auto& [path, size] : l) {
      const std::string name = lower(last_part(path));
      if (!pack_ending(name)) continue;
      if (known_pack_of_size(size) == nullptr && !numbered_of_any(name)) continue;
      add(source, path, source + "\n" + parent_of(path), name, size);
    }
  }

  // An installer's own archive in `source`, which only opening it lists. `on_disk`: `source` is a
  // folder, whose own files the walk finds.
  void open_installer(const std::string& source, bool on_disk) {
    std::string why;
    const std::shared_ptr<Tree> t = sources.open(source, &why);
    if (t == nullptr) return;
    std::vector<std::pair<std::string, uint64_t>> l;
    std::error_code ec;
    for (const TreeFile& f : t->files)
      if (!on_disk || !fs::exists(fs::path(source) / f.path, ec)) l.emplace_back(f.path, f.size);
    add_listed(source, l);
  }

  void look_in(const fs::path& file, const std::string& ext) {
    std::error_code ec;
    if (ext != ".cue" && fs::file_size(file, ec) < kLeastArchive) return;
    if (ec || archives++ >= kMostArchives) return;
    std::vector<std::pair<std::string, uint64_t>> l;
    std::string why;
    if (ext == ".zip") {
      std::vector<vfs::ZipEntry> entries;
      if (!vfs::list_zip_file(file.generic_string(), &entries, &why)) return;
      for (const vfs::ZipEntry& z : entries) {
        std::string n = z.name;
        std::ranges::replace(n, '\\', '/');
        l.emplace_back(std::move(n), z.size);
      }
    } else {
      if (ext == ".bin" && fs::exists(fs::path(file).replace_extension(".cue"), ec)) return;
      vfs::Disc disc;
      if (!vfs::open_disc(file.generic_string(), &disc, &why)) return;
      for (const vfs::DiscFile& f : disc.files) l.emplace_back(f.path, f.size);
    }
    const bool held =
        std::ranges::any_of(l, [](const auto& f) { return installer(lower(last_part(f.first))); });
    if (held)
      open_installer(file.generic_string(), false);
    else
      add_listed(file.generic_string(), l);
  }

  void look_at(const Dir& d, const fs::directory_entry& e, bool* installs) {
    std::error_code ec;
    const std::string name = lower(e.path().filename().generic_string());
    if (name.starts_with("._")) return;  // a Mac's notes about a file, under the file's name
    if (pack_ending(name)) {
      if (const uint64_t size = e.file_size(ec); !ec)
        add(e.path().generic_string(), "", d.path.generic_string(), name, size);
    } else if (program(name)) {
      if (out.programs.empty() || out.programs.back() != d.path.generic_string())
        out.programs.push_back(d.path.generic_string());
    } else if (name == "quakeex.kpf") {
      out.releases[d.path.generic_string()] = "the 2021 re-release";
    } else if (name == "q2game.kpf") {
      out.releases[d.path.generic_string()] = "the 2023 re-release";
    } else if (installer(name)) {
      *installs = true;
    } else if (const std::string ext = ext_of(name); ext == ".zip" || vfs::is_disc_image(name)) {
      look_in(e.path(), ext);
    } else if (ext == ".7z") {
      if (e.file_size(ec) >= kLeastArchive && !ec)
        report.not_looked.push_back(e.path().generic_string());
    }
  }

  // One thing in the folder `d`.
  void entry(const Dir& d, const fs::directory_entry& e, bool* installs) {
    std::error_code one;
    const bool dir = e.is_directory(one);
    if (one) return;
    if (!dir) {
      if (e.is_regular_file(one)) look_at(d, e, installs);
      return;
    }
    const std::string name = e.path().filename().generic_string();
    if (d.left <= 0 || passed_over(d.path, name)) return;
    // Anything that leads to a folder and is none itself: a link, or a junction on Windows.
    if (e.symlink_status(one).type() != fs::file_type::directory)
      links.emplace_back(e.path(), d.left - 1);
    else
      push({e.path(), (fs::path(d.real) / name).generic_string(), d.left - 1});
  }

  // A path in letters Windows has no narrow text for, so nothing in it can be opened by name.
  void nameless(const fs::path& p) {
    const auto u = p.generic_u8string();
    report.unreadable.emplace_back(u.begin(), u.end());
  }

  void folder(const Dir& d) {
    std::error_code ec;
    fs::directory_iterator it(d.path, ec);
    if (ec) {
      report.unreadable.push_back(d.path.generic_string());
      return;
    }
    report.folders++;
    if (opts.progress && report.folders % 2000 == 0)
      opts.progress("looked in " + std::to_string(report.folders) + " folders");
    bool installs = false;
    std::vector<fs::directory_entry> entries;
    for (; !ec && it != fs::directory_iterator(); it.increment(ec)) entries.push_back(*it);
    // A disk lists a folder in any order: by name, one disk is reported alike everywhere.
    std::ranges::sort(entries, {}, [](const fs::directory_entry& e) { return e.path(); });
    for (const fs::directory_entry& e : entries) {
      try {
        entry(d, e, &installs);
      } catch (const std::system_error&) {
        nameless(e.path());
      }
    }
    if (installs) open_installer(d.path.generic_string(), true);
  }

  void push(Dir d) {
    if (std::ranges::any_of(skip, [&](const std::string& s) { return within(d.real, s); })) return;
    if (seen.insert(d.real).second) todo.push_back(std::move(d));
  }

  void run() {
    for (;;) {
      if (!todo.empty()) {
        if (report.folders >= opts.most_folders) {
          report.stopped = true;
          return;
        }
        const Dir d = std::move(todo.front());
        todo.pop_front();
        folder(d);
        continue;
      }
      if (links.empty()) return;
      const auto [path, left] = links.front();
      links.erase(links.begin());
      std::error_code ec;
      std::string real;
      try {
        real = fs::canonical(path, ec).generic_string();
      } catch (const std::system_error&) {
        nameless(path);
        continue;
      }
      // A link up to where the search started, or to the whole disk, is no place of its own.
      if (ec || std::ranges::any_of(roots, [&](const std::string& r) { return within(r, real); }))
        continue;
      push({path, real, std::min(left, kDeepestLink)});
    }
  }
};

}  // namespace

Walked walk(const std::vector<std::string>& roots, const FindOptions& opts, FindReport* report) {
  Walk w{opts, *report, {}, {}, {}, {}, {}, {}, {}};
  std::error_code ec;
  for (const std::string& s : opts.skip)
    if (!s.empty()) w.skip.push_back(fs::weakly_canonical(s, ec).generic_string());
  for (const std::string& r : roots) {
    fs::path p = fs::absolute(r, ec).lexically_normal();
    if (p.filename().empty() && p.has_relative_path()) p = p.parent_path();  // "dir/" as "dir"
    const std::string real = fs::canonical(p, ec).generic_string();
    if (ec) continue;
    w.roots.push_back(real);
    if (fs::is_regular_file(p, ec)) {  // an archive or an image named itself
      const std::string ext = ext_of(p.generic_string());
      if (ext == ".zip" || vfs::is_disc_image(p.generic_string())) w.look_in(p, ext);
      if (ext == ".7z") report->not_looked.push_back(p.generic_string());
    } else {
      w.push({p, real, kDeepest});
    }
  }
  w.run();
  return std::move(w.out);
}

}  // namespace ge::classic::content::detail::find
