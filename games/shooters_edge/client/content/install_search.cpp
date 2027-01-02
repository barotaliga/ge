// The classic installs around the game (installs.hpp).
//
// ge:summary The classic installs around the game: started inside one, placed above several
// ge:keywords installs install_around installs_below release_of installs_near placed_folder
// ge:skill shooter enhance
// ge:test tests/shooters_edge_install_search_test.cpp
#include "shooters_edge/client/content/install_search.hpp"

#include "console/console.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>
#include <utility>

#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;

namespace {

std::string lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return s;
}

// The rank of a folder's name in kInstallNames, or the list's size when it is none of them.
size_t name_rank(const std::string& name) {
  const std::string l = lower(name);
  for (size_t i = 0; i < kInstallNames.size(); ++i)
    if (l == kInstallNames[i]) return i;
  return kInstallNames.size();
}

bool found_at(const std::string& folder, FoundInstall& out) {
  std::string basedir, why;
  const ge::classic::content::Profile* content = install_of(folder, &basedir, &why);
  if (content == nullptr) return false;
  out = {};
  out.content = content;
  out.basedir = basedir;
  release_of(*content, basedir, out);
  return true;
}

}  // namespace

void release_of(const ge::classic::content::Profile& content, const std::string& basedir,
                FoundInstall& out) {
  // A game of named archives: the archive that wins says which game and which release it is.
  if (!content.archives.empty()) {
    const auto found = ge::classic::content::find_archives(content, basedir);
    out.packs.clear();
    out.full = !found.empty() && found[0].archive->full;
    out.release = found.empty() ? "your own copy"
                                : ge::classic::content::archive_words(*found[0].archive, content);
    return;
  }
  std::error_code ec;
  fs::path base;
  for (const fs::directory_entry& e : fs::directory_iterator(basedir, ec))
    if (lower(e.path().filename().string()) == lower(std::string(content.base_dir)))
      base = e.path();
  // Its mission packs: a folder beside the base folder named after one, holding its first pack
  // (`find_pack`, any case), in the folder's order.
  out.packs.clear();
  for (const fs::directory_entry& e : fs::directory_iterator(basedir, ec)) {
    const ge::classic::content::MissionPack* m =
        ge::classic::content::find_pack(content, e.path().filename().string());
    if (m == nullptr) continue;
    for (const fs::directory_entry& f : fs::directory_iterator(e.path(), ec))
      if (lower(f.path().filename().string()) == ge::classic::content::pack_name(content, 0)) {
        out.packs.push_back(m);
        break;
      }
  }
  std::sort(out.packs.begin(), out.packs.end());
  const KnownReleasePack* sample = nullptr;
  const KnownReleasePack* full = nullptr;
  if (!base.empty()) {
    for (const fs::directory_entry& e : fs::directory_iterator(base, ec)) {
      if (!e.is_regular_file(ec)) continue;
      const std::string name = lower(e.path().filename().string());
      const uint64_t size = e.file_size(ec);
      for (const KnownReleasePack& k : kKnownReleasePacks) {
        if (k.profile != content.id || name != k.pack || size != k.size) continue;
        (k.full ? full : sample) = &k;
      }
    }
  }
  if (full != nullptr) {
    out.release = std::string(full->release);
    out.full = true;
  } else if (sample != nullptr) {
    out.release = std::string(sample->release);
    out.full = false;
  } else {
    out.release = "your own copy";
    out.full = true;
  }
}

bool install_around(const std::string& folder, FoundInstall& out) {
  std::error_code ec;
  fs::path at = fs::absolute(fs::path(folder.empty() ? "." : folder), ec).lexically_normal();
  if (!at.has_filename()) at = at.parent_path();
  for (int up = 0; up <= kInstallDepth; ++up) {
    if (fs::is_directory(at, ec) && found_at(at.string(), out)) return true;
    if (!at.has_parent_path() || at.parent_path() == at) break;
    at = at.parent_path();
  }
  return false;
}

std::vector<FoundInstall> installs_below(const std::string& parent) {
  std::vector<FoundInstall> found;
  std::error_code ec;
  fs::path root = fs::absolute(fs::path(parent.empty() ? "." : parent), ec).lexically_normal();
  if (!root.has_filename()) root = root.parent_path();
  if (root == root.root_path() || !fs::is_directory(root, ec)) return found;
  std::vector<fs::path> folders;
  for (const fs::directory_entry& e : fs::directory_iterator(root, ec))
    if (e.is_directory(ec)) folders.push_back(e.path());
  std::sort(folders.begin(), folders.end(), [](const fs::path& a, const fs::path& b) {
    const size_t ra = name_rank(a.filename().string()), rb = name_rank(b.filename().string());
    if (ra != rb) return ra < rb;
    return a.filename().string() < b.filename().string();
  });
  for (const fs::path& f : folders) {
    FoundInstall one;
    std::string basedir, why;
    // Only a folder that is an install itself (its base folder in it), never its parent's.
    const ge::classic::content::Profile* content = install_of(f.string(), &basedir, &why);
    if (content == nullptr || !fs::equivalent(basedir, f, ec)) continue;
    one.content = content;
    one.basedir = basedir;
    release_of(*content, basedir, one);
    found.push_back(std::move(one));
  }
  return found;
}

std::string placed_folder(const std::string& exe_dir) {
  if (exe_dir.empty()) return {};
  fs::path at = fs::path(exe_dir).lexically_normal();
  if (!at.has_filename()) at = at.parent_path();
  for (fs::path p = at; p.has_filename(); p = p.parent_path()) {
    if (lower(p.extension().string()) == ".app") return p.parent_path().string();
    if (p.parent_path() == p) break;
  }
  return at.string();
}

std::vector<FoundInstall> installs_near(const std::vector<std::string>& places) {
  std::vector<std::string> where{"."};
  where.insert(where.end(), places.begin(), places.end());
  std::vector<FoundInstall> near;
  const auto add = [&](FoundInstall f) {
    std::error_code ec;
    if (std::none_of(near.begin(), near.end(), [&](const FoundInstall& b) {
          return fs::equivalent(b.basedir, f.basedir, ec);
        }))
      near.push_back(std::move(f));
  };
  for (const std::string& place : where) {
    if (place.empty()) continue;
    if (FoundInstall inside; install_around(place, inside)) add(std::move(inside));
    for (FoundInstall& f : installs_below(place)) add(std::move(f));
  }
  return near;
}

std::vector<std::string> environment_folders() {
  std::vector<std::string> out;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (std::string at = ge::classic::content::environment_folder(p); !at.empty())
      out.push_back(std::move(at));
  return out;
}

std::string first_install_of(const std::vector<FoundInstall>& installs, std::string_view id) {
  for (const FoundInstall& f : installs)
    if (f.content != nullptr && f.content->id == id) return f.basedir;
  return {};
}

std::string only_game_install(const std::vector<FoundInstall>& installs, const BaseGame& base) {
  constexpr std::string_view only = profiles::only_built_game();
  if (only.empty() || !base.dir(only).empty()) return {};
  return first_install_of(installs, only);
}

std::string install_line(const FoundInstall& f, int n) {
  std::string line = std::to_string(n) + "  ";
  line += f.content != nullptr ? std::string(f.content->what) : std::string("a classic game");
  line += " (" + f.release + ")";
  for (size_t i = 0; i < f.packs.size(); i++)
    line += (i == 0                    ? " with "
             : i + 1 == f.packs.size() ? " and "
                                       : ", ") +
            std::string(f.packs[i]->name);
  line += "  " + f.basedir;
  return line;
}

std::vector<FoundInstall> games_listed(const std::vector<shooters_edge::menu::GameRow>& added,
                                       const std::vector<FoundInstall>& found) {
  std::vector<FoundInstall> out;
  for (const shooters_edge::menu::GameRow& g : added) {
    const ge::classic::content::Profile* content = ge::classic::content::find_profile(g.id);
    if (content == nullptr || !g.pack.empty()) continue;  // a pack is named on its game's line
    FoundInstall f;
    release_of(*content, g.install, f);
    f.content = content;
    f.basedir = g.install;
    out.push_back(std::move(f));
  }
  for (const FoundInstall& f : found)
    if (std::ranges::none_of(out, [&f](const FoundInstall& o) { return o.basedir == f.basedir; }))
      out.push_back(f);
  return out;
}

void add_games_command(ge::console::Console& console, const std::vector<FoundInstall>& installs,
                       std::string& ask, std::string& pack_ask, const std::string& playing_folder,
                       const shooters_edge::menu::GameMenu& menu) {
  console.add_command(
      "games",
      "games: Lists the games SELECT GAME offers, then those found where this game "
      "was started or placed. With a number, loads that one.",
      [&installs, &ask, &menu](ge::console::Console& c, const ge::console::Args& a) {
        const std::vector<FoundInstall> all = games_listed(menu.games().list(), installs);
        if (a.size() >= 2) {
          const int n = std::atoi(a[1].c_str());
          if (n >= 1 && n <= static_cast<int>(all.size())) {
            ask = all[static_cast<size_t>(n) - 1].basedir;
            return;
          }
          c.print("There is no game " + a[1] + " in the list.");
        }
        if (all.empty())
          c.print(
              "No game is added yet and none was found beside this one. Add yours "
              "with ADD GAME on SELECT GAME, or with import <folder>.");
        for (size_t i = 0; i < all.size(); ++i)
          c.print(install_line(all[i], static_cast<int>(i) + 1));
      });
  console.set_command_related("games", "import");
  console.add_command(
      "gamedir",
      "gamedir: Shows the game folder playing and the mods your game holds. With a folder's name "
      "(gamedir fortress), plays that mod.",
      [&ask, &pack_ask, &playing_folder, &menu](ge::console::Console& c,
                                                const ge::console::Args& a) {
        const std::string& at = menu.game();
        std::string basedir, why;
        const ge::classic::content::Profile* content =
            at.empty() ? nullptr : played_install_of(at, &basedir, &why);
        if (content == nullptr) {
          c.print("No game is loaded. Load one first, then choose its mod.");
          return;
        }
        const std::vector<std::string> mods = mods_of(basedir, *content);
        if (a.size() < 2) {
          c.print("Playing \"" +
                  (playing_folder.empty() ? game_of(basedir, *content) : playing_folder) + "\".");
          if (mods.empty()) c.print("No mods were found beside your game's own folder.");
          for (const std::string& m : mods) c.print("  " + m);
          return;
        }
        const std::string& want = a[1];
        const bool own = want == game_of(basedir, *content);
        if (!own && ge::classic::content::find_pack(*content, want) == nullptr &&
            std::find(mods.begin(), mods.end(), want) == mods.end()) {
          c.print("There is no mod \"" + want + "\" beside your game. Type gamedir to see them.");
          return;
        }
        ask = at;
        pack_ask = own ? std::string() : want;
      });
  console.set_command_related("gamedir", "games");
}

}  // namespace shooters_edge::client
