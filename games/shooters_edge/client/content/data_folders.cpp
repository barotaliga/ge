// The data folder and each game's own (data_folders.hpp).
//
// ge:summary The folders chosen: read, remembered, settled into installs, changed by the settings
// ge:keywords data-folder fs_data fs_data_game folders-cfg settle_installs folder_change
// ge:skill shooter
// ge:test tests/shooters_edge_data_folders_test.cpp
#include "shooters_edge/client/content/data_folders.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace content = ge::classic::content;

namespace {

constexpr std::string_view kGamePrefix = "fs_data_";

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// `value` as a whole path, tidied ("dir/" is "dir"); "" stays "".
std::string whole(const std::string& value, const std::string& placed) {
  if (value.empty()) return value;
  std::error_code ec;
  fs::path p = fs::absolute(resolve_basedir(value, placed), ec).lexically_normal();
  if (!p.has_filename() && p.has_relative_path()) p = p.parent_path();
  return p.string();
}

bool there(const std::string& dir) {
  std::error_code ec;
  return fs::is_directory(dir, ec);
}

// `name value` into `w` when `name` is one of the folders' settings; false when not.
bool take_word(FolderWords& w, std::string_view name, const std::string& value) {
  const std::string n = lower(name);
  if (n == kDataSetting || n == "fs_homedir" || n == "homedir") {
    w.data = value;
    return true;
  }
  if (n == kGameDataSetting) {
    w.game = value;
    return true;
  }
  if (!n.starts_with(kGamePrefix)) return false;
  const std::string id = n.substr(kGamePrefix.size());
  if (content::find_profile(id) == nullptr) return false;
  w.games[id] = value;
  return true;
}

std::string what_of(std::string_view id) {
  const content::Profile* p = content::find_profile(id);
  return p != nullptr ? std::string(p->what) : std::string(id);
}

std::string missing_words(const std::string& whose, const std::string& dir) {
  return whose + " data folder " + short_path(dir) +
         " is not there. If it is on a drive, connect it and start the game again.";
}

bool same_place(const std::string& a, const std::string& b) {
  std::error_code ec;
  return a == b || fs::weakly_canonical(a, ec) == fs::weakly_canonical(b, ec);
}

// The install a program was started in or is placed in that carries its own `se/`, with its game;
// "" when it has none or the command line says otherwise. A folder that is the player's data folder
// is none: its `se/` is Shooter's Edge's own game.
std::string carried_install(const std::string& placed, const std::string& prefs,
                            const FolderWords& said, std::string* game) {
  if (!said.data.empty() || !said.game.empty() || !said.games.empty() || said.install) return "";
  std::error_code ec;
  const std::string data = whole(read_folders(folders_file(prefs)).data, placed);
  for (const std::string& dir : {fs::current_path(ec).string(), placed}) {
    if (dir.empty() || !there((fs::path(dir) / content::kHomeFolder).string())) continue;
    if (!data.empty() && same_place(dir, data)) continue;
    for (const content::Profile& p : content::kProfiles) {
      std::string basedir, why;
      if ((!said.plays.empty() && said.plays != p.id) || !plays(p) ||
          !check_game_folder(dir, &basedir, &why, p) || !same_place(basedir, dir))
        continue;
      *game = std::string(p.id);
      return basedir;
    }
  }
  return "";
}

}  // namespace

bool can_write(const std::string& dir) {
  fs::path at(dir);
  while (!there(at.string()) && at.has_relative_path()) at = at.parent_path();
  std::error_code ec;
  const fs::path probe = at / ".write-check";
  { std::ofstream(probe) << "ok"; }
  const bool ok = fs::exists(probe, ec);
  fs::remove(probe, ec);
  return ok;
}

std::string short_path(const std::string& path, size_t most) {
  std::string p = path;
  if (const std::string home = expand_home("~"); home.size() > 1 && home != "~" &&
                                                 p.starts_with(home) &&
                                                 (p.size() == home.size() || p[home.size()] == '/'))
    p = "~" + p.substr(home.size());
  if (p.size() <= most || most < 8) return p;
  const size_t tail = (most - 3) * 2 / 3, head = most - 3 - tail;
  return p.substr(0, head) + "..." + p.substr(p.size() - tail);
}

std::string folders_file(const std::string& prefs) {
  return prefs.empty() ? "" : (fs::path(prefs) / "folders.cfg").string();
}

FolderWords read_folders(const std::string& file) {
  FolderWords w;
  std::ifstream in(file);
  for (std::string line; std::getline(in, line);) {
    const size_t space = line.find(' ');
    const size_t from = line.find('"'), to = line.rfind('"');
    if (space == std::string::npos || from == std::string::npos || to <= from) continue;
    take_word(w, line.substr(0, space), line.substr(from + 1, to - from - 1));
  }
  return w;
}

bool write_folders(const std::string& file, const FolderWords& words) {
  if (file.empty()) return false;
  std::string text;
  if (!words.data.empty()) text += std::string(kDataSetting) + " \"" + words.data + "\"\n";
  for (const auto& [id, dir] : words.games)
    if (!dir.empty()) text.append(kGamePrefix).append(id).append(" \"").append(dir).append("\"\n");
  std::error_code ec;
  if (text.empty()) {
    fs::remove(file, ec);
    return !fs::exists(file, ec);
  }
  return !content::put_file(
      file,
      "// Where the games' data is kept. The game writes this file (fs_data, fs_data_game).\n" +
          text);
}

FolderWords take_folder_words(std::vector<std::string>* plus) {
  FolderWords w;
  for (size_t i = 0; i + 2 < plus->size();) {
    const std::string set = lower((*plus)[i]);
    if ((set == "+set" || set == "+seta") && take_word(w, (*plus)[i + 1], (*plus)[i + 2]))
      plus->erase(plus->begin() + static_cast<std::ptrdiff_t>(i),
                  plus->begin() + static_cast<std::ptrdiff_t>(i + 3));
    else
      ++i;
  }
  for (size_t i = 0; i < plus->size(); ++i) {
    std::string name = lower((*plus)[i]);
    if (name.starts_with("--root=")) w.install = true;
    if (name.starts_with("+")) name.erase(0, 1);
    if (name.starts_with(basedir_setting(""))) w.install = true;
    if (name == kBaseGame && i + 1 < plus->size()) w.plays = (*plus)[i + 1];
  }
  return w;
}

std::string DataFolders::of(std::string_view id) const {
  if (const auto own = games.find(id); own != games.end() && !own->second.empty())
    return own->second;
  return root.empty() ? "" : (fs::path(root) / std::string(id)).string();
}

bool DataFolders::holds(const std::string& path) const {
  return (!root.empty() && inside(path, root)) ||
         std::any_of(games.begin(), games.end(), [&path](const auto& g) {
           return !g.second.empty() && inside(path, g.second);
         });
}

std::string DataFolders::out_of_reach(std::string_view id) const {
  if (!only.empty() && id != only)
    return "Shooter's Edge was started in " + what_of(only) +
           "'s folder and plays that game alone." + " Start it from somewhere else to play " +
           what_of(id) + ".";
  if (const auto own = games.find(id); own != games.end() && !own->second.empty())
    return there(own->second) ? "" : missing_words(what_of(id) + "'s", own->second);
  return missing.empty() ? "" : missing_words("Your", missing);
}

std::string carried_home(const std::string& placed, const std::string& prefs,
                         const FolderWords& said) {
  std::string game;
  const std::string install = carried_install(placed, prefs, said, &game);
  if (install.empty()) return "";
  const std::string home = (fs::path(install) / content::kHomeFolder).string();
  return can_write(home) ? home : "";  // a disc: what is written goes where it always does
}

DataFolders open_folders(const std::string& placed, const std::string& prefs,
                         const FolderWords& said) {
  DataFolders f;
  if (const std::string install = carried_install(placed, prefs, said, &f.only); !install.empty()) {
    const std::string home = carried_home(placed, prefs, said);
    f.root = f.library = home.empty() ? data_root(placed, prefs) : home;
    f.games[f.only] = install;
    return f;
  }
  f.file = folders_file(prefs);
  f.library = data_root(placed, prefs);
  if (!said.data.empty()) {  // this run's own, made when it is new
    const std::string data = whole(said.data, placed);
    f.root = data_root(placed, prefs, data);
    if (!same_place(f.root, data)) f.missing = data;
  } else {
    const FolderWords kept = read_folders(f.file);
    for (const auto& [id, dir] : kept.games)
      if (!dir.empty()) f.games[id] = whole(dir, placed);
    const std::string data = whole(kept.data, placed);
    f.root = data.empty() || !there(data) ? f.library : data;
    if (!data.empty() && !there(data)) f.missing = data;
  }
  for (const auto& [id, dir] : said.games) f.games[id] = whole(dir, placed);
  return f;
}

void place_game(DataFolders& folders, const FolderWords& said, const std::string& game,
                const std::string& placed) {
  if (!said.game.empty() && content::find_profile(game) != nullptr)
    folders.games[game] = whole(said.game, placed);
}

void settle_installs(BaseGame& base, const DataFolders& folders,
                     const std::vector<std::string>& plus) {
  if (!folders.only.empty()) {
    base.game = folders.only;
    for (auto& [id, dir] : base.dirs)
      if (id != folders.only) dir.clear();
  }
  for (const auto& [id, own] : folders.games) {
    const content::Profile* p = content::find_profile(id);
    const auto at = base.dirs.find(id);
    if (p == nullptr || at == base.dirs.end() || own.empty()) continue;
    if (std::any_of(plus.begin(), plus.end(), [&game = id](const std::string& w) {
          return lower(w) == basedir_setting(game) || lower(w) == "+" + basedir_setting(game);
        }))
      continue;
    std::string basedir, why;
    at->second = check_game_folder(own, &basedir, &why, *p) ? basedir : std::string();
  }
  // The shared folder not there: the games it held are not opened from a copy elsewhere.
  if (folders.missing.empty()) return;
  for (auto& [id, dir] : base.dirs)
    if (!folders.games.contains(id) && !dir.empty() && inside(dir, folders.missing)) dir.clear();
}

std::string chosen_install(const DataFolders& folders, std::string_view game, std::string* why) {
  why->clear();
  const content::Profile* p = content::find_profile(game);
  const bool own = folders.games.contains(std::string(game));
  if (p == nullptr ||
      (!own && folders.missing.empty() && same_place(folders.root, folders.library)))
    return "";
  *why = folders.out_of_reach(game);
  std::string basedir;
  if (!why->empty() || !check_game_folder(folders.of(game), &basedir, why, *p)) return "";
  return basedir;
}

void settle_settings(ge::console::Cvars& cvars, const BaseGame& settled,
                     const DataFolders& folders) {
  for (const auto& [id, dir] : settled.dirs)
    if (folders.games.contains(id) || !folders.only.empty() ||
        (!folders.missing.empty() && dir.empty()))
      cvars.set(basedir_setting(id), dir, ge::console::Source::code);
}

std::string folders_note(const DataFolders& folders, std::string_view playing) {
  std::string note;
  const auto add = [&note](const std::string& line) {
    if (!line.empty()) note += (note.empty() ? "" : " ") + line;
  };
  if (!folders.missing.empty()) {
    add(missing_words("Your", folders.missing));
    add("Until then your settings are kept in " + short_path(folders.library) + ".");
  }
  if (const auto own = folders.games.find(playing); own != folders.games.end())
    add(folders.out_of_reach(playing));
  for (const auto& [id, dir] : folders.games)
    if (id != playing) add(folders.out_of_reach(id));
  return note;
}

namespace {

std::string shown_game(const DataFolders& folders, std::string_view playing) {
  const auto own = folders.games.find(playing);
  return own != folders.games.end() ? own->second : std::string();
}

std::string shown_data(const DataFolders& folders) {
  return folders.missing.empty() ? folders.root : folders.missing;
}

}  // namespace

void add_data_settings(ge::console::Console& con, const DataFolders& folders,
                       std::string_view playing) {
  ge::console::CvarLayer shell(con.cvars(), kLayerShell);
  con.cvars().add(
      {.name = kDataSetting,
       .fallback = shown_data(folders),
       .help = "The folder Shooter's Edge keeps its data in: your settings, and a folder for each "
               "game with its files, saves, screenshots and recordings. A new folder takes hold "
               "when you type cfg_save, which asks whether to move what you have.",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": the game's usual place; TEXT: that folder",
       .related = "fs_data_game cfg_save"});
  con.cvars().add_synonym("fs_homedir", kDataSetting);
  con.cvars().add(
      {.name = kGameDataSetting,
       .fallback = shown_game(folders, playing),
       .help = "A data folder for the game you play alone, which may be the folder it is already "
               "installed in. Your other games stay where they are. A new folder takes hold when "
               "you type cfg_save, which asks whether to move what you have.",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": its folder in fs_data (the default); TEXT: that folder",
       .related = "fs_data cfg_save"});
  for (const std::string_view name : {kDataSetting, kGameDataSetting})
    con.cvars().on_change(name, [&con](const ge::console::Cvar& c) {
      if (c.value != c.fallback)
        con.print(
            "Type cfg_save to use this folder. You are asked first whether to move your "
            "files there.");
    });
}

namespace {

void show(ge::console::Console& con, std::string_view name, const std::string& value) {
  ge::console::Cvar* c = con.cvars().find(name);
  if (c == nullptr) return;
  c->fallback = value;  // what is in use is the default: `cfg_reset` moves no data
  con.cvars().set(name, value, ge::console::Source::code);
}

}  // namespace

void show_game_folder(ge::console::Console& con, const DataFolders& folders,
                      std::string_view playing) {
  show(con, kGameDataSetting, shown_game(folders, playing));
}

void show_folders(ge::console::Console& con, const DataFolders& folders, std::string_view playing) {
  show(con, kDataSetting, shown_data(folders));
  show_game_folder(con, folders, playing);
}

void watch_saves(ge::console::Console& con, bool* saved) {
  for (const char* name : {"cfg_save", "cfg_save_global"}) {
    const auto it = con.commands().find(name);
    if (it == con.commands().end()) continue;
    const ge::console::CommandFn save = it->second.fn;
    const std::string help = it->second.help, related = it->second.related;
    con.add_command(name, help, [save, saved](ge::console::Console& c, const ge::console::Args& a) {
      save(c, a);
      if (a.size() < 2) *saved = true;  // a named config is another file's
    });
    if (!related.empty()) con.set_command_related(name, related);
  }
}

FolderChange folder_change(const ge::console::Console& con, const DataFolders& folders,
                           std::string_view playing, const std::string& placed) {
  FolderChange ch;
  const auto value_of = [&con](std::string_view name) -> const ge::console::Cvar* {
    const ge::console::Cvar* c = con.cvars().find(name);
    return c != nullptr && c->value != c->fallback ? c : nullptr;
  };
  const ge::console::Cvar* c = value_of(kDataSetting);
  if (!folders.only.empty() && (c != nullptr || value_of(kGameDataSetting) != nullptr)) {
    ch.error =
        "Shooter's Edge was started in this game's own folder, where it keeps everything. "
        "Start it from somewhere else to choose another.";
    return ch;
  }
  if (c != nullptr) {
    ch.from = folders.root;
    ch.own = !c->value.empty();
    ch.to = ch.own ? whole(c->value, placed) : folders.library;
    ch.own = ch.own && !same_place(ch.to, folders.library);
  } else if (c = value_of(kGameDataSetting); c != nullptr) {
    if (content::find_profile(playing) == nullptr) {
      ch.error =
          "fs_data_game is the folder of the game you play. Load a game first, or set "
          "fs_data for all of them.";
      return ch;
    }
    ch.game = std::string(playing);
    ch.from = folders.of(playing);
    const std::string shared =
        folders.root.empty() ? "" : (fs::path(folders.root) / ch.game).string();
    ch.own = !c->value.empty();
    ch.to = ch.own ? whole(c->value, placed) : shared;
    ch.own = ch.own && !same_place(ch.to, shared);
  } else {
    return ch;
  }
  std::error_code ec;
  if (ch.to.empty()) {
    ch.error = "There is no folder this game can write its data in.";
  } else if (fs::exists(ch.to, ec) && !there(ch.to)) {
    ch.error = short_path(ch.to) + " is a file, not a folder.";
  } else if (!there(ch.to) && ch.own && !there(fs::path(ch.to).parent_path().string())) {
    ch.error = "There is no folder " + short_path(fs::path(ch.to).parent_path().string()) +
               ", so " + short_path(ch.to) +
               " cannot be made. Check the name, or connect its drive.";
  } else if (!same_place(ch.from, ch.to) && inside(ch.to, ch.from)) {
    ch.error = short_path(ch.to) + " is inside the folder in use now (" + short_path(ch.from) +
               "). Choose one outside it.";
  } else if (!can_write(ch.to)) {
    ch.error =
        "Nothing can be written in " + short_path(ch.to) + ". Choose a folder you can write to.";
  } else {
    ch.asked = true;
  }
  return ch;
}

bool take_change(DataFolders& folders, const FolderChange& change, bool moved) {
  FolderWords kept = read_folders(folders.file);
  DataFolders next = folders;
  const auto follow = [&change](auto& games) {  // the old data folder's, now in the new one
    for (auto& [id, dir] : games)
      if (!dir.empty() && inside(dir, change.from))
        dir = (fs::path(change.to) / fs::path(dir).lexically_relative(change.from)).string();
  };
  if (!change.game.empty()) {
    if (change.own)
      kept.games[change.game] = next.games[change.game] = change.to;
    else
      kept.games.erase(change.game), next.games.erase(change.game);
  } else {
    if (moved) follow(kept.games), follow(next.games);
    kept.data = change.own ? change.to : "";
    next.root = change.to;
    next.missing.clear();
  }
  if (!write_folders(next.file, kept)) return false;
  folders = std::move(next);
  return true;
}

}  // namespace shooters_edge::client
