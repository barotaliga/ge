// The game played and each classic game's install as settings, and their editions (installs.hpp).
//
// ge:summary The game played and each game's install as settings; an install's edition
// ge:keywords installs fs_basegame fs_basedir bind_base_game read_base_game edition_of shareware
// ge:keywords registered
// ge:skill shooter enhance
// ge:test tests/shooters_edge_game_folder_test.cpp
#include "shooters_edge/client/content/installs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/kept_games.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;

namespace {

// A config line's or the command line's words: quoted words whole, `//` ending the line.
std::vector<std::string> words_of(std::string_view line) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < line.size()) {
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) i++;
    if (i >= line.size() || line.compare(i, 2, "//") == 0) break;
    std::string w;
    if (line[i] == '"') {
      const size_t end = line.find('"', i + 1);
      w = std::string(line.substr(i + 1, end == std::string_view::npos ? end : end - i - 1));
      i = end == std::string_view::npos ? line.size() : end + 1;
    } else {
      while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\r')
        w += line[i++];
    }
    out.push_back(std::move(w));
  }
  return out;
}

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// `name value` into `base` when `name` is one of its settings; false when not.
bool take_setting(BaseGame& base, std::string_view name, const std::string& value) {
  const std::string n = lower(name);
  if (n == kBaseGame) {
    base.game = value;
    return true;
  }
  if (n == kArtifactsBasedir) {
    base.artifacts = !value.empty() && value != "0";
    return true;
  }
  for (auto& [id, dir] : base.dirs)
    if (n == basedir_setting(id)) {
      dir = value;
      return true;
    }
  return false;
}

}  // namespace

std::string basedir_setting(std::string_view id) { return "fs_basedir_" + std::string(id); }

bool game_setup_setting(std::string_view name) {
  return name == kBaseGame || name == kArtifactsBasedir || name == "fs_game" ||
         name.starts_with("fs_basedir_");
}

BaseGame::BaseGame() {
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    dirs[std::string(p.id)];
}

std::string BaseGame::dir(std::string_view id) const {
  const auto it = dirs.find(id);
  return it != dirs.end() ? resolve_basedir(it->second, from) : std::string();
}

std::string BaseGame::own_files(std::string_view id, const std::string& basedir,
                                const std::string& folder) const {
  const std::string install = artifacts ? dir(id) : std::string();
  if (!install.empty()) return (fs::path(install) / folder).string();
  return ge::classic::content::kept_path(
      (fs::path(basedir.empty() ? "." : basedir) / folder).string());
}

std::string resolve_basedir(const std::string& value, const std::string& from) {
  if (value.empty()) return value;
  const fs::path p(expand_home(value));
  if (p.is_absolute() || from.empty()) return p.string();
  return (fs::path(from) / p).lexically_normal().string();
}

std::string set_base_game(ge::console::Cvars& cvars, const BaseGame& base) {
  for (const auto& [id, dir] : base.dirs)
    if (!dir.empty()) cvars.set(basedir_setting(id), dir, ge::console::Source::code);
  cvars.set(std::string(kArtifactsBasedir), base.artifacts ? "1" : "0", ge::console::Source::code);
  cvars.set(std::string(kBaseGame), base.game, ge::console::Source::code);
  return base.game + "\n" + base.dir(base.game);
}

BaseGame bind_base_game(ge::console::Cvars& cvars, BaseGame* out) {
  const BaseGame held = *out;                        // binding writes the fallbacks
  ge::console::CvarLayer shell(cvars, kLayerShell);  // every game's (cvar_layers.hpp)
  std::string ids = "\"\": Shooter's Edge's own game (the default)";
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    ids += "; " + std::string(p.id) + ": " + std::string(p.what);
  cvars.bind({.name = std::string(kBaseGame),
              .fallback = "",
              .flags = ge::console::kArchive | ge::console::kProgramWide,
              .help = "The game you play. Its install is the folder its own fs_basedir setting "
                      "names; setting this opens it.",
              .kind = ge::console::CvarKind::text,
              .values = ids},
             &out->game);
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    ge::console::CvarLayer installs(cvars, kLayerInstalls);  // kept a file each (kept_games.hpp)
    cvars.bind({.name = basedir_setting(p.id),
                .fallback = "",
                .flags = ge::console::kArchive,
                .help = "The folder " + std::string(p.what) + " is installed in: the one holding " +
                        (p.archives.empty() ? "its " + std::string(p.base_dir) + " folder"
                                            : ge::classic::content::archive_names(p)) +
                        ". Opening the game sets it.",
                .kind = ge::console::CvarKind::text,
                .values = "\"\": not added (the default); TEXT: the folder it is in"},
               &out->dirs[std::string(p.id)]);
  }
  cvars.bind(
      {.name = std::string(kArtifactsBasedir),
       .fallback = "0",
       .flags = ge::console::kArchive,
       .help = "Where your saves, screenshots and recordings go: under each game in the data "
               "folder, or in the game's own install. Takes hold when a game opens.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: the data folder (the default); 1: the game's install (its fs_basedir)"},
      &out->artifacts);
  set_base_game(cvars, held);
  return held;
}

void keep_base_game(ge::console::Cvars& cvars, const BaseGame& base, std::string_view id,
                    const std::string& basedir, std::string* seen) {
  cvars.set(basedir_setting(id), basedir, ge::console::Source::code);
  cvars.set(std::string(kBaseGame), std::string(id), ge::console::Source::code);
  *seen = base.game + "\n" + base.dir(base.game);
}

void ask_base_game(const BaseGame& base, std::string* seen, std::string* folder,
                   ge::console::Console& con) {
  std::string why;
  if (std::string asked = base_game_asked(base, seen, &why); !asked.empty())
    *folder = std::move(asked);
  else if (!why.empty())
    con.print(why);
}

std::string base_game_asked(const BaseGame& base, std::string* seen, std::string* why) {
  why->clear();
  const std::string now = base.game + "\n" + base.dir(base.game);
  if (now == *seen) return "";
  *seen = now;
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(base.game);
  if (base.game.empty()) {
    *why = "Shooter's Edge's own game opens at the next start.";
  } else if (p == nullptr) {
    *why = std::string(kBaseGame) + " " + base.game + " is no game here. The games are " +
           ge::classic::content::profile_ids() + ".";
  } else if (!plays(*p)) {
    *why = not_played_words(*p);
  } else if (base.dir(base.game).empty() && ge::classic::content::game_homes().alone) {
    *why =
        "Shooter's Edge was started in another game's folder and plays that game alone. Start it "
        "from somewhere else to play " +
        std::string(p->what) + ".";
  } else if (base.dir(base.game).empty()) {
    *why = std::string(p->what) + " has no install set. Add it in SELECT GAME, or set " +
           basedir_setting(p->id) + " to its folder.";
  }
  return why->empty() ? base.dir(base.game) : "";
}

BaseGame read_base_game(std::string_view config, const std::vector<std::string>& plus) {
  BaseGame base;
  size_t at = 0;
  while (at < config.size()) {
    const size_t nl = config.find('\n', at);
    const std::string_view line =
        config.substr(at, nl == std::string_view::npos ? std::string_view::npos : nl - at);
    at = nl == std::string_view::npos ? config.size() : nl + 1;
    std::vector<std::string> w = words_of(line);
    if (!w.empty() && (lower(w[0]) == "set" || lower(w[0]) == "seta")) w.erase(w.begin());
    if (w.size() >= 2) take_setting(base, w[0], w[1]);
  }
  for (size_t i = 0; i < plus.size(); i++) {
    const std::string w = lower(plus[i]);
    if ((w == "+set" || w == "+seta") && i + 2 < plus.size()) {
      if (take_setting(base, plus[i + 1], plus[i + 2])) i += 2;
    } else if (w.size() > 1 && w[0] == '+' && i + 1 < plus.size() &&
               take_setting(base, w.substr(1), plus[i + 1])) {
      i++;
    }
  }
  return base;
}

Edition edition_of(const std::string& basedir, const ge::classic::content::Profile& content) {
  // The places the base game's search path reads, asked by their directories alone: mounting
  // them read every pack whole, seconds at start-up for each install known.
  const fs::path root = basedir.empty() ? "." : basedir;
  const std::string base(content.base_dir);
  std::error_code ec;
  if (!content.archives.empty()) {
    const auto found = ge::classic::content::find_archives(content, root);
    if (found.empty()) return Edition::unknown;
    return found[0].archive->full ? Edition::full : Edition::shareware;
  }
  if (!fs::is_directory(root / base, ec)) return Edition::unknown;
  if (content.full_game.empty()) return Edition::full;
  const auto& order = ge::classic::content::load_order_of(content);
  const std::string rootdir = root.string();
  const bool full =
      ge::vfs::game_has_file(rootdir, base, content.full_game, order.layout) ||
      (!order.root_archive.empty() &&
       ge::vfs::archive_has((root / std::string(order.root_archive)).string(),
                            content.full_game)) ||
      [&] {
        const fs::path client = client_folder(root, content);
        return !client.empty() && ge::vfs::game_has_file(rootdir, client.filename().string(),
                                                         content.full_game, order.layout);
      }();
  return full ? Edition::full : Edition::shareware;
}

std::string_view edition_words(Edition e, const ge::classic::content::Profile& content) {
  // The games whose free part was given out as shareware.
  const bool sold_as_shareware =
      content.id == ge::classic::content::q1_profile().id || !content.archives.empty();
  switch (e) {
    case Edition::shareware:
      return sold_as_shareware ? "Shareware" : "Demo";
    case Edition::full:
      return "Full game";
    case Edition::unknown:
      break;
  }
  return "";
}

std::string edition_line(const std::string& basedir, const ge::classic::content::Profile& content) {
  const auto found = ge::classic::content::find_archives(content, basedir);
  if (found.empty()) return std::string(edition_words(edition_of(basedir, content), content));
  std::string line = ge::classic::content::archive_words(*found[0].archive, content);
  if (!line.empty() && line[0] >= 'a' && line[0] <= 'z')
    line[0] = static_cast<char>(line[0] - 'a' + 'A');
  return line;
}

std::string folder_over(const std::string& basedir, const ge::classic::content::Profile& content,
                        std::string* pack) {
  std::string asked = std::exchange(*pack, std::string());
  if (asked.empty()) return game_of(basedir, content);
  if (ge::classic::content::find_pack(content, asked) != nullptr) return asked;
  const std::vector<std::string> mods = mods_of(basedir, content);
  return std::find(mods.begin(), mods.end(), asked) != mods.end() ? asked
                                                                  : game_of(basedir, content);
}

std::vector<std::string> mods_of(const std::string& basedir,
                                 const ge::classic::content::Profile& content) {
  std::vector<std::string> out;
  const std::string own = game_of(basedir, content);
  const GameAdapter& adapter = adapter_of(content.id);
  for (ModFolder& m : adapter.list_mods(adapter, basedir))
    if (m.folder != own && ge::classic::content::find_pack(content, m.folder) == nullptr)
      out.push_back(std::move(m.folder));
  return out;
}

std::vector<const ge::classic::content::MissionPack*> packs_of(
    const std::string& basedir, const ge::classic::content::Profile& content) {
  std::vector<const ge::classic::content::MissionPack*> out;
  std::error_code ec;
  for (const ge::classic::content::MissionPack& m : content.packs) {
    const std::filesystem::path dir = std::filesystem::path(basedir) / std::string(m.folder);
    if (std::filesystem::is_regular_file(dir / ge::classic::content::pack_name(content, 0), ec) ||
        std::filesystem::is_regular_file(dir / ge::classic::content::zip_name(content, 0), ec))
      out.push_back(&m);
  }
  return out;
}

std::string first_run_note() {
  std::vector<std::string_view> names;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (plays(p)) names.push_back(p.what);
  if (names.empty()) return "This build plays no game.";
  std::string games;
  for (size_t i = 0; i < names.size(); ++i)
    games += (i == 0 ? "" : i + 1 == names.size() ? " or " : ", ") + std::string(names[i]);
  if (names.size() == 1)
    return games +
           " was not found on this computer. Choose ADD GAME and pick the folder it is installed "
           "in.";
  return "No game was found on this computer. Choose ADD GAME and pick the folder " + games +
         " is installed in.";
}

std::vector<shooters_edge::menu::GameRow> game_rows(const BaseGame& base, std::string_view playing,
                                                    const std::string& playing_install,
                                                    std::span<const std::string> remixed,
                                                    std::string_view playing_folder) {
  std::vector<shooters_edge::menu::GameRow> rows;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    if (!plays(p)) continue;  // found and listed by `games`, not opened (game_folder.hpp)
    shooters_edge::menu::GameRow g;
    g.id = std::string(p.id);
    g.install = base.dir(p.id);
    if (playing == p.id && !playing_install.empty()) {
      g.playing = true;
      g.install = playing_install;
    }
    // Only a game added here (ADD GAME, -basedir, a folder loaded) whose folder still holds it.
    if (g.install.empty()) continue;
    std::string basedir, why;
    const bool there = check_game_folder(g.install, &basedir, &why, p);
    if (there)
      g.edition = edition_line(basedir, p);
    else if (!g.playing)
      continue;
    g.remixed = !g.playing && std::ranges::find(remixed, p.id) != remixed.end();
    const bool on = g.playing;
    const auto packs = there ? packs_of(basedir, p) : decltype(packs_of(basedir, p)){};
    const auto pack_playing = [&](const ge::classic::content::MissionPack* m) {
      return on && ge::classic::content::find_pack(p, playing_folder) == m;
    };
    g.playing = on && std::none_of(packs.begin(), packs.end(), pack_playing);
    const std::string install = g.install;
    rows.push_back(std::move(g));
    for (const ge::classic::content::MissionPack* m : packs) {
      shooters_edge::menu::GameRow r;
      r.id = std::string(p.id);
      r.install = install;
      r.pack = std::string(m->folder);
      r.pack_name = std::string(m->name);
      r.playing = pack_playing(m);
      rows.push_back(std::move(r));
    }
  }
  return rows;
}

BaseGame read_base_game(const std::vector<std::filesystem::path>& files,
                        const std::vector<std::string>& plus) {
  std::string text;
  for (const std::filesystem::path& file : with_game_files(files))
    if (std::ifstream f(file, std::ios::binary); f)
      text.append(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()) += '\n';
  return read_base_game(std::string_view(text), plus);
}

}  // namespace shooters_edge::client
