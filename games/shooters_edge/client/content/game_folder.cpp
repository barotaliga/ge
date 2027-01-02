// The game folder a player loads (game_folder.hpp).
//
// ge:summary The game folder a player loads: the install checked, its game folder, programs
// ge:keywords game-folder check_game_folder game_of choose_folder fs_basegame load_programs
// ge:skill shooter enhance
// ge:test tests/shooters_edge_game_folder_test.cpp
#include "shooters_edge/client/content/game_folder.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "core/output.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/classic/level_string.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/progs_path.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace out = ge::core::output;

namespace {

std::string lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return s;
}

// The entry of `dir` named `name` in any case, or "".
fs::path entry_named(const fs::path& dir, std::string_view name) {
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
    if (lower(e.path().filename().string()) == lower(std::string(name))) return e.path();
  }
  return {};
}

// Whether `base` (an install's base folder) holds the first numbered pack or its content zip.
bool holds_first_pack(const fs::path& base, const ge::classic::content::Profile& content) {
  std::error_code ec;
  for (const std::string& name :
       {ge::classic::content::pack_name(content, 0), ge::classic::content::zip_name(content, 0)}) {
    const fs::path p = entry_named(base, name);
    if (!p.empty() && fs::is_regular_file(p, ec)) return true;
  }
  return false;
}

}  // namespace

bool check_game_folder(const std::string& folder, std::string* basedir, std::string* error,
                       const ge::classic::content::Profile& content) {
  std::error_code ec;
  fs::path root = fs::absolute(fs::path(folder), ec).lexically_normal();
  if (!root.has_filename()) root = root.parent_path();  // a trailing separator
  const bool named = !content.archives.empty();
  const std::string first =
      named ? ge::classic::content::archive_names(content)
            : std::string(content.base_dir) + "/" + ge::classic::content::pack_name(content, 0);
  if (!fs::is_directory(root, ec)) {
    *error = folder +
             " is not a folder. Pick the folder your game is installed in (the "
             "one holding " +
             first + ").";
    return false;
  }
  // A game of one named archive: the folder that holds one is the install.
  if (named) {
    if (ge::classic::content::find_archives(content, root).empty()) {
      *error = root.string() + " holds none of " + std::string(content.what) +
               "'s games. Pick the " + "folder with your copy's file in it: " + first + ".";
      return false;
    }
    *basedir = root.string();
    return true;
  }
  // The base folder itself picked: the install is its parent.
  if (lower(root.filename().string()) == lower(std::string(content.base_dir)) &&
      holds_first_pack(root, content))
    root = root.parent_path();
  const fs::path base = entry_named(root, content.base_dir);
  if (base.empty() || !fs::is_directory(base, ec)) {
    *error = root.string() + " holds no " + std::string(content.base_dir) +
             " folder, so it is "
             "not " +
             std::string(content.what) +
             "'s install (only that game is played). "
             "Pick the folder your game is installed in, the one holding " +
             first + ".";
    return false;
  }
  if (!holds_first_pack(base, content)) {
    *error = base.string() + " holds no " + ge::classic::content::pack_name(content, 0) + " (nor " +
             ge::classic::content::zip_name(content, 0) +
             "). Pick an install with its "
             "packs in place, or copy them from your game's media into " +
             base.string() + ".";
    return false;
  }
  *basedir = root.string();
  return true;
}

const ge::classic::content::Profile* install_of(const std::string& folder, std::string* basedir,
                                                std::string* error) {
  std::string first_why;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    std::string why;
    if (check_game_folder(folder, basedir, &why, p)) return &p;
    if (first_why.empty()) first_why = std::move(why);
  }
  *error = first_why + " (the games known: " + ge::classic::content::profile_ids() + ")";
  return nullptr;
}

bool plays(const ge::classic::content::Profile& content) {
  return profiles::find_game(content.id) != nullptr && profiles::built_game(content.id);
}

bool remixes(const ge::classic::content::Profile& content) {
  const profiles::GameProfile* g = profiles::find_game(content.id);
  return g != nullptr && !g->module_rules;
}

std::string not_played_words(const ge::classic::content::Profile& content) {
  if (profiles::find_game(content.id) != nullptr && !profiles::built_game(content.id)) {
    std::string built;  // a build of fewer games: the ones it plays, by name
    for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
      if (plays(p)) built += (built.empty() ? "" : " and ") + std::string(p.what);
    return std::string(content.what) + " is found, but this version plays only " + built + ".";
  }
  return std::string(content.what) + " is found, but this version does not play it yet.";
}

const ge::classic::content::Profile* played_install_of(const std::string& folder,
                                                       std::string* basedir, std::string* error) {
  const ge::classic::content::Profile* content = install_of(folder, basedir, error);
  if (content == nullptr || plays(*content)) return content;
  *error = not_played_words(*content);
  return nullptr;
}

std::string game_of(const std::string& basedir, const ge::classic::content::Profile& content) {
  std::error_code ec;
  if (!content.multiplayer_dir.empty()) {
    const fs::path mp = fs::path(basedir.empty() ? "." : basedir) / content.multiplayer_dir;
    if (fs::is_directory(mp, ec)) return std::string(content.multiplayer_dir);
  }
  return std::string(content.base_dir);
}

std::string own_game_folder(const std::string& data_root) {
  return data_root.empty() ? "." : (fs::path(data_root) / "se").string();
}

void choose_folder(Args& args, const BaseGame& base, const std::string& own) {
  const ge::classic::content::Profile* want =
      base.game.empty() ? nullptr : ge::classic::content::find_profile(base.game);
  if (!base.game.empty() && want == nullptr)
    out::warn("shooters_edge: " + std::string(kBaseGame) + " " + base.game +
              " is no game this build knows (it knows " + ge::classic::content::profile_ids() +
              "); next: set " + std::string(kBaseGame) + " to one of them, or \"\"");
  if (want != nullptr && !plays(*want)) {
    out::warn("shooters_edge: " + std::string(kBaseGame) + " " + base.game + " names " +
              std::string(want->what) + ", which this build does not play yet; next: set " +
              std::string(kBaseGame) + " to a game it plays, or \"\"");
    want = nullptr;
  }
  if (want == nullptr) {
    // Shooter's Edge's own game: its own folder in the data folder.
    args.basedir = own;
    if (!args.game_set) args.game = game_of(args.basedir);
    return;
  }
  args.profile = std::string(want->id);
  const std::string kept = base.dir(want->id);
  std::string basedir, why;
  if (!kept.empty() && check_game_folder(kept, &basedir, &why, *want)) {
    out::status("shooters_edge: " + std::string(want->what) + " in " + basedir + " (" +
                basedir_setting(want->id) + ")");
    args.basedir = basedir;
    if (!args.game_set) args.game = game_of(basedir, *want);
    return;
  }
  if (!kept.empty())
    out::warn("shooters_edge: " + basedir_setting(want->id) + " " + kept +
              " does not open: " + why + "; next: pick its folder in the chooser");
  else
    out::status("shooters_edge: no install of " + std::string(want->what) + " is set (" +
                basedir_setting(want->id) + "); asking for its folder");
  args.ask_install = true;
  args.basedir = own;
  if (!args.game_set) args.game = game_of(args.basedir, *want);
}

namespace {

// The compiled module `qwprogs.qvm` a mod folder of `files` holds, into `out`; false when none.
bool qvm_of(const SearchPath& files, std::vector<uint8_t>& out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> found = find_file(files, "qwprogs.qvm", store);
  if (found.empty()) return false;
  out.assign(found.begin(), found.end());
  return true;
}

}  // namespace

void point_at_rules(ListenOptions& opt, const GameContent& content) {
  opt.module = &content.module;
  opt.pack_module = &content.pack_module;
  opt.native_library = &content.native_library;
}

bool load_programs(const GameAdapter& adapter, const SearchPath& files,
                   const std::string& progs_path, GameContent& out, std::string& error,
                   const profiles::GameProfile& game) {
  out.campaign = nullptr;
  out.progs = {};
  out.pack_progs = {};
  out.module.clear();
  out.pack_module.clear();
  out.native_library.clear();
  out.item_names.clear();
  out.arsenal.clear();
  bool loaded = false;
  if (!progs_path.empty()) {
    loaded = shooters_edge::server::load_progs_path(progs_path, out.progs, error);
  } else if (std::filesystem::path lib; sv::folder_library(files.folder, lib) != nullptr) {
    // A mod folder's game library (a module's interface, Quake II's): it plays the match; the
    // stands in for the rest.
    out::status("shooters_edge: the mod's game library " + lib.filename().string() + " runs");
    out.native_library = lib.string();
    loaded = baseline_progs(out.progs, error);
  } else if (adapter.game != nullptr && adapter.game->id == std::string_view("q1") &&
             qvm_of(files, out.module)) {
    // A mod folder's compiled module: it plays the match; the baseline stands in for the rest
    // (a campaign is still the packs' own program).
    out::status("shooters_edge: the mod's compiled module qwprogs.qvm runs");
    loaded = baseline_progs(out.progs, error);
  } else if (const sv::GameModule* m = sv::game_module(game.id);
             m != nullptr && m->mod_rules != nullptr &&
             mod_file(files, m->mod_rules, profiles::content_of(game).base_dir, out.module)) {
    // A mod folder's own compiled rules: its game's rules play them in place of their own. A
    // mission pack's are kept aside: our rules play its game unless `sv_packrules` is 1.
    const ge::classic::content::Profile& content = profiles::content_of(game);
    if (ge::classic::content::find_pack(
            content, std::filesystem::path(files.folder).filename().string()) != nullptr) {
      out.pack_module = std::move(out.module);
      out.module.clear();
      out::status("shooters_edge: the mission pack plays on our rules (sv_packrules 1: its own " +
                  std::string(m->mod_rules) + ")");
    } else {
      out::status("shooters_edge: the mod's own rules " + std::string(m->mod_rules) + " run");
    }
    loaded = baseline_progs(out.progs, error);
  } else {
    FoundProgram found;
    std::string why;
    if (adapter.find_program(adapter, files, false, found, why)) {
      out::status("shooters_edge: the game's multiplayer program " + std::string(found.file.name) +
                  " runs (-progs names another)");
      out.progs = std::move(found.progs);
      loaded = true;
    } else {
      if (!why.empty()) out::status("shooters_edge: the baseline mod runs (" + why + ")");
      loaded = baseline_progs(out.progs, error);
      if (!archive_paths(files).empty()) {
        out.item_names = profiles::item_name_lines(game.tables.names);
        out.arsenal = profiles::arsenal_lines(game.arsenal);
        for (std::string& line : profiles::word_lines(game.words))
          out.item_names.push_back(std::move(line));
        if (!game.arena_rules.empty())
          out.item_names.push_back("localinfo rules " + std::string(game.arena_rules));
      }
    }
  }
  // A game whose rules are its module's own needs no program: in a build of that game alone
  // (SE_GAMES), with no baseline to stand in, it starts on its own rules or a mod folder's.
  if (!loaded && progs_path.empty() && game.module_rules) loaded = true, error.clear();
  if (!loaded) return false;
  // The campaign: the program given when it is a single-player one, else the packs' own.
  if (single_player(out.progs)) {
    out.campaign = &out.progs;
  } else {
    FoundProgram found;
    std::string why;
    if (adapter.find_program(adapter, files, true, found, why)) {
      out.pack_progs = std::move(found.progs);
      out.campaign = &out.pack_progs;
    }
  }
  out.rules_campaign = out.campaign == nullptr && game.rules_campaign;
  out.rules_module = out.rules_campaign ? sv::game_module(game.id) : nullptr;
  out.own_campaign = {};
  if (out.campaign != nullptr && game.id == "q1" &&
      !shooters_edge::server::campaign_mod(out.own_campaign, error))
    return false;
  const ge::classic::content::Profile& content = profiles::content_of(game);
  std::vector<uint8_t> store;
  out.registered = !find_file(files, content.full_game, store).empty();
  out.start_map = std::string(content.start_map);
  // A game module's mission pack starts on its own first map (its own `newgame`).
  if (const sv::GameModule* m = sv::game_module(game.id); m != nullptr && m->pack_start_map)
    if (const std::string first = m->pack_start_map(files.folder); !first.empty())
      out.start_map = first;
  out.episodes.start_map = out.start_map;
  out.episodes.first_maps.assign(game.episode_maps.begin(), game.episode_maps.end());
  out.first_map =
      find_file(files, ge::classic::content::asset_path(content.maps, out.start_map), store).empty()
          ? std::string(game.fallback_map)
          : out.start_map;
  // NEW GAME as the packs' default.cfg names it (a pack's own first map and its movies first),
  // when the packs hold that map.
  std::string map, shows;
  const std::span<const uint8_t> cfg = find_file(files, "default.cfg", store);
  if (new_game_level(std::string(cfg.begin(), cfg.end()), map, shows) &&
      !find_file(files, ge::classic::content::asset_path(content.maps, map), store).empty()) {
    out.first_map = map;
    out.new_game_shows = shows;
  }
  // A game whose matches are its own server's starts on no map: the window keeps its title.
  if (game.module_rules) out.first_map.clear();
  return true;
}

bool new_game_level(const std::string& cfg, std::string& map, std::string& shows) {
  // The words of `text` from `at` on, split at blanks; a `"` starts or ends a quoted word.
  const auto word = [](const std::string& text, size_t& at) {
    at = std::min(text.find_first_not_of(" \t\r", at), text.size());
    const bool quoted = at < text.size() && text[at] == '"';
    const size_t start = at + (quoted ? 1 : 0);
    const size_t stop =
        std::min(text.find_first_of(quoted ? "\"" : " \t\r;\"", start), text.size());
    at = stop + (quoted && stop < text.size() ? 1 : 0);
    return text.substr(start, stop - start);
  };
  size_t from = 0;
  while (from < cfg.size()) {
    const size_t end = std::min(cfg.find('\n', from), cfg.size());
    std::string line = cfg.substr(from, end - from);
    from = end + 1;
    for (char& c : line) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    size_t at = 0;
    if (word(line, at) != "alias" || word(line, at) != "newgame") continue;
    const std::string body = word(line, at);  // its commands, `;` between them
    for (size_t part = 0; part < body.size();) {
      const size_t semi = std::min(body.find(';', part), body.size());
      const std::string command = body.substr(part, semi - part);
      part = semi + 1;
      size_t w = 0;
      if (word(command, w) != "map") continue;
      const ge::classic::LevelString ls = ge::classic::level_string(word(command, w));
      if (ls.map.empty()) return false;
      map = ls.map;
      shows = ls.shows;
      return true;
    }
    return false;
  }
  return false;
}

namespace {

// NEW GAME and `coopgame` for a game whose own rules keep the campaign (GameContent's
// `rules_campaign`): the multiplayer program's game on the first map with `deathmatch` 0, `coop`
// off or on; a new game each time (`ListenOptions::new_game`). `coopgame` asks for its companions
// (sebot clients the window starts once the game runs), `addbot` and `removebot` after.
void rules_campaign_commands(ge::console::Console& con, Listen& listen, const GameContent& content,
                             std::string& next_map) {
  using CArgs = ge::console::Args;
  using Con = ge::console::Console;
  con.add_command("newgame", "newgame: a new single-player game from the first map",
                  [&listen, &next_map, &content](Con&, const CArgs&) {
                    listen.opt.console.emplace_back("deathmatch 0");
                    listen.opt.console.emplace_back("coop 0");
                    listen.opt.companions = 0;
                    listen.opt.new_game = true;
                    next_map = content.first_map;
                    listen.cinematic = content.new_game_shows;  // the pack's movies first
                  });
  con.set_command_related("newgame", "load save");
  con.add_command("coopgame",
                  "coopgame [bots] [novice|average|expert] [map]: a new coop game (everyone on "
                  "one team; each player comes back as he entered the level) with that many "
                  "companion bots beside you, 1 by default, from the first map or the map named; "
                  "addbot and removebot change the party during the game",
                  [&listen, &next_map, &content](Con&, const CArgs& a) {
                    std::string map = content.first_map;
                    int bots = 1;
                    sb::AimSkill skill = sb::AimSkill::average;
                    for (size_t i = 1; i < a.size(); i++) {
                      const std::string& w = a[i];
                      if (!w.empty() && w[0] >= '0' && w[0] <= '9')
                        bots = std::atoi(w.c_str());
                      else if (!skill_named(w, skill))
                        map = w;
                    }
                    listen.opt.console.emplace_back("deathmatch 0");
                    listen.opt.console.emplace_back("coop 1");
                    listen.opt.companions = bots;
                    listen.opt.companion_skill = skill;
                    listen.opt.new_game = true;
                    next_map = map;
                  });
}

}  // namespace

namespace {

// Where a save named `name` goes, as the player reads it: the classic file in the game folder,
// else ours under saves/.
std::string save_shown(const std::string& name, bool classic) {
  return classic ? name + ".sav" : "saves/" + name + ".save";
}

// `save <name>` and `load <name>` (and Quake II's words for them, `savegame` and `loadgame`).
// `quake`: Quake's own words round them ("Saving game to ...", "done.", "Loading game from
// ..."), as the original prints them; else ours.
void save_commands(ge::console::Console& con, Listen& listen, const SearchPath& files,
                   std::string& load_ask, bool quake) {
  using CArgs = ge::console::Args;
  using Con = ge::console::Console;
  for (const char* save : {"save", "savegame"})
    con.add_command(save, "save <name>: Saves the single-player game under that name.",
                    [&listen, &files, quake](Con& c, const CArgs& a) {
                      if (a.size() < 2) {
                        c.print("save: save <name>");
                        return;
                      }
                      std::string why, name = a[1];
                      const bool classic = classic_save_name(name);
                      if (quake) c.print("Saving game to " + save_shown(name, classic) + "...");
                      std::vector<uint8_t> bytes;
                      std::string text;
                      const bool made = classic
                                            ? listen_save_text(listen, text, why)
                                            : listen_save(listen, bytes, why,
                                                          static_cast<int64_t>(std::time(nullptr)));
                      if (classic) bytes.assign(text.begin(), text.end());
                      if (!made || !write_save(files, name, bytes, why, classic))
                        c.print(why);
                      else
                        c.print(quake ? "done." : "saved " + a[1]);
                      if (made && !classic && listen.map)
                        listen.saves_due.push_back({name, listen.map->name});
                    });
  for (const char* load : {"load", "loadgame"})
    con.add_command(load, "load <name>: Loads the game saved under that name.",
                    [&load_ask, quake](Con& c, const CArgs& a) {
                      if (a.size() < 2) {
                        c.print("load: load <name>");
                        return;
                      }
                      load_ask = a[1];
                      std::string name = a[1];
                      const bool classic = classic_save_name(name);
                      if (quake) c.print("Loading game from " + save_shown(name, classic) + "...");
                    });
}

}  // namespace

namespace {

// Which program a campaign runs follows classic remix (listen.hpp's `campaign_program`): the
// game's two, taken into the options the campaign keeps.
void take_campaign_programs(ListenOptions& o, const GameContent& content) {
  o.pack_campaign = content.campaign;
  o.own_campaign = content.own_campaign.functions.empty() ? nullptr : &content.own_campaign;
}

}  // namespace

std::vector<std::string_view> split_films(std::string_view chain) {
  std::vector<std::string_view> out;
  for (size_t at = 0; at <= chain.size();) {
    const size_t plus = std::min(chain.find('+', at), chain.size());
    if (plus > at) out.push_back(chain.substr(at, plus - at));
    at = plus + 1;
  }
  return out;
}

void campaign_commands(ge::console::Console& con, Listen& listen, const SearchPath& files,
                       const GameContent& content, std::string& next_map, std::string& load_ask) {
  using CArgs = ge::console::Args;
  using Con = ge::console::Console;
  // A film of the game's by name (`video/<file>`), through the window's own player.
  con.add_command("cinematic",
                  "cinematic <file>[+<file>...] [1|2]: Plays one of the game's films, by its "
                  "file's name under video, or several in turn; 1 holds the last one's last "
                  "picture, 2 plays it round and round. Hold fire, jump or use to skip it.",
                  [&listen, &files](Con& k, const CArgs& a) {
                    if (a.size() < 2) {
                      k.print("Name a film of the game's, as its file is called.");
                      return;
                    }
                    // Films joined by + play one after the other; one the files lack is
                    // passed over.
                    std::string chain;
                    for (const std::string_view name : split_films(a[1])) {
                      std::vector<uint8_t> store;
                      if (find_file(files, "video/" + std::string(name), store).empty()) {
                        k.print("The game's files hold no film named " + std::string(name) + ".");
                        continue;
                      }
                      chain += (chain.empty() ? "" : "+") + std::string(name);
                    }
                    if (chain.empty()) return;
                    listen.cinematic = chain;
                    // The film's own word: 1 holds its last picture, 2 plays it round and round.
                    if (a.size() > 2 && (a[2] == "1" || a[2] == "2"))
                      listen.cinematic += " " + std::string(a[2]);
                  });
  if (content.campaign == nullptr) {
    for (const char* name : {"newgame", "coopgame", "save", "load", "savegame", "loadgame"})
      con.remove_command(name);
    if (content
            .rules_campaign) {  // Quake II's game keeps its own saves (games/q2/server/q2_save.hpp)
      rules_campaign_commands(con, listen, content, next_map);
      save_commands(con, listen, files, load_ask, false);
    }
    return;
  }
  con.add_command("newgame", "newgame: Starts a new single-player game from the start map.",
                  [&listen, &next_map, &content](Con& c, const CArgs&) {
                    listen.opt.console.emplace_back("deathmatch 0");
                    listen.opt.console.emplace_back("coop 0");
                    // What the player has finished opens and shuts the start map's episodes.
                    for (const char* k : {"sv_episodes_in_order", "sv_episodes_done"})
                      if (const ge::console::Cvar* v = c.cvars().find(k))
                        listen.opt.console.emplace_back(std::string(k) + " " + v->value);
                    listen.opt.companions = 0;
                    listen.opt.new_game = true;
                    next_map = content.start_map;
                  });
  con.set_command_related("newgame", "load save");
  con.add_command(
      "coopgame",
      "coopgame [bots] [novice|average|expert] [map]: Starts a new coop game with companion bots "
      "beside you, one unless you say more, from the start map or the map you name. Teammates are "
      "spared unless sv_friendlyfire is 1; addbot and removebot change the party during the game.",
      [&listen, &next_map, &content](Con& c, const CArgs& a) {
        int bots = 1;
        sb::AimSkill skill = sb::AimSkill::average;
        std::string map = content.start_map;
        for (size_t i = 1; i < a.size(); i++) {
          const std::string& w = a[i];
          if (!w.empty() && w[0] >= '0' && w[0] <= '9') {
            bots = std::atoi(w.c_str());
          } else if (!skill_named(w, skill)) {
            map = w;
          }
        }
        if (bots < 0 || bots > kPartyMost) {
          c.print("coopgame: 0 to " + std::to_string(kPartyMost) + " bots");
          return;
        }
        listen.opt.console.emplace_back("deathmatch 0");
        listen.opt.console.emplace_back("coop 1");
        for (const char* k : {"sv_episodes_in_order", "sv_episodes_done"})
          if (const ge::console::Cvar* v = c.cvars().find(k))
            listen.opt.console.emplace_back(std::string(k) + " " + v->value);
        listen.opt.companions = bots;
        listen.opt.companion_skill = skill;
        listen.opt.new_game = true;  // even with a campaign running: coop on, the bots seated
        next_map = map;
      });
  save_commands(con, listen, files, load_ask, true);
}

bool start_map(Listen& listen, const GameContent& content, std::unique_ptr<LoadedMap> map,
               std::string& error) {
  // A game with a single player of its own plays it from `map <name>` until a match's rules are
  // set (`deathmatch 1`, MULTIPLAYER ▸ NEW GAME): the classic games' `deathmatch 0` at start,
  // or a deathmatch where the player's settings pack says so (`match_unasked`).
  if ((content.campaign != nullptr || content.rules_campaign) && !listen_rules_set(listen.opt))
    unasked_rules_line(listen.opt);
  if (content.campaign != nullptr && wants_campaign(listen.opt)) {
    take_campaign_programs(listen.opt, content);
    if (listen.campaign_host && !listen.opt.new_game)
      return listen_change(listen, std::move(map), error);
    listen.opt.new_game = false;
    const ge::quakec::Progs* own = campaign_program(listen.opt);
    const ge::quakec::Progs& program = own != nullptr ? *own : *content.campaign;
    return listen_campaign(listen, program, std::move(map), listen.opt, error);
  }
  // A new game on rules that keep their own campaign starts their server afresh (its settings
  // are the new game's); else a level change keeps it (games/q1/net/qw_game.hpp).
  const bool fresh = content.rules_campaign && listen.opt.new_game;
  listen.opt.new_game = false;
  if (fresh) {  // the new game's companions join once it runs (`coopgame <bots>`)
    // A campaign has no lobby (its companions join as sebot clients): the server starts without
    // one, and sv_lobby stays as the player set it for the next match.
    const bool lobby = listen.opt.lobby;
    listen.opt.lobby = false;
    const bool started = listen_start(listen, content.progs, std::move(map), listen.opt, error);
    listen.opt.lobby = lobby;
    if (!started) return false;
    listen.bots_due = std::min(listen.opt.companions, kPartyMost);  // sebot children (listen.hpp)
    listen.bots_due_skill = sb::aim_skill_name(listen.opt.companion_skill);
    return true;
  }
  if (listen.campaign_host || listen.progs != &content.progs)
    return listen_start(listen, content.progs, std::move(map), listen.opt, error);
  return listen_change(listen, std::move(map), error);
}

std::vector<std::string> save_slot_labels(const SearchPath& files,
                                          std::span<const std::string> names) {
  std::vector<std::string> out;
  out.reserve(names.size());
  for (const std::string& name : names) out.push_back(save_label(files, name));
  return out;
}

namespace {

constexpr double kArrivalFadesS = 1;  // the warp a player arrives in is gone, his weapon up

}  // namespace

bool keep_autosave(Listen& listen, const SearchPath& files) {
  const std::vector<uint8_t> autosave = listen_take_autosave(listen);
  std::string why;
  if (!autosave.empty()) {
    if (!write_save(files, "save0", autosave, why, false))
      listen.prints.push_back("The autosave was not written: " + why + "\n");
    else if (listen.map)
      listen.saves_due.push_back({"save0", listen.map->name, kArrivalFadesS});
  }
  return std::exchange(listen.load_menu_asked, false);
}

std::string load_save_asked(Listen& listen, const GameContent& content, const SearchPath& files,
                            std::string& ask, std::span<const uint8_t> held) {
  const std::string name = std::exchange(ask, std::string());
  std::string error;
  return load_asked_save(listen, content, files, name, error, held) ? "loaded " + name
                                                                    : "load: " + error;
}

bool load_asked_save(Listen& listen, const GameContent& content, const SearchPath& files,
                     const std::string& name, std::string& error, std::span<const uint8_t> held) {
  std::vector<uint8_t> bytes(held.begin(), held.end());
  take_campaign_programs(listen.opt, content);
  ListenOptions lo = listen.opt;
  lo.console.emplace_back("deathmatch 0");
  std::string base = name;
  bool classic = classic_save_name(base);
  if (!held.empty()) {
    classic = false;
  } else if (!classic && !read_save(files, base, bytes, error)) {
    const std::string ours = error;  // the one `save` writes is the one to name
    classic = read_save(files, base, bytes, error, true);
    if (!classic) error = ours;
  } else if (classic && !read_save(files, base, bytes, error, true))
    bytes.clear();
  if (!bytes.empty() && !classic && content.campaign == nullptr && content.rules_module != nullptr)
    return listen_load_rules_save(listen, *content.rules_module, lo, bytes, name,
                                  error);  // the game's rules' own save
  if (bytes.empty() || content.campaign == nullptr) return false;
  // The program the campaign runs now (classic remix's `remix_campaign`), so a save made on it
  // reads back on it.
  const ge::quakec::Progs* now = campaign_program(listen.opt);
  const ge::quakec::Progs& program = now != nullptr ? *now : *content.campaign;
  if (classic)
    return listen_load_text(
        listen, program, lo,
        std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), name, error);
  return listen_load(listen, program, lo, bytes, name, error);
}

void add_path_command(ge::console::Console& con, const SearchPath& files) {
  con.add_command(
      "path", "path: Lists the folders and archives the game's files come from, the first winning.",
      [&files](ge::console::Console& c, const ge::console::Args&) {
        std::string text = ge::classic::content::search_path_text(files);
        while (!text.empty()) {
          const size_t nl = text.find('\n');
          c.print(text.substr(0, nl));
          text.erase(0, nl == std::string::npos ? text.size() : nl + 1);
        }
      });
  con.set_command_related("path", "whereis fs_restart");
  // The read-only links over the search path (shooters_edge/classic/content/fs_words.hpp), and
  // fs_restart's listing of it; dir, fdir and whereis are the engine's (vfs/search_commands.hpp).
  const auto say = [](ge::console::Console& c, std::string text) {
    while (!text.empty()) {
      const size_t nl = text.find('\n');
      c.print(text.substr(0, nl));
      text.erase(0, nl == std::string::npos ? text.size() : nl + 1);
    }
  };
  const std::pair<const char*, const char*> words[] = {
      {"link",
       "link [<name> <target>]: Makes a link that shows one of the game's files under another "
       "name, or lists the links."},
      {"softlink",
       "softlink [<name> <target>]: Makes a link that shows one of the game's files under another "
       "name, or lists the links."},
      {"unlink", "unlink <name> | -a: Takes a link over the game's files away; -a takes them all."},
      {"softunlink",
       "softunlink <name> | -a: Takes a link over the game's files away; -a takes them all."}};
  for (const auto& [word, help] : words) {
    con.add_command(word, help, [&files, say](ge::console::Console& c, const ge::console::Args& a) {
      std::vector<std::string> w;
      for (size_t i = 0; i < a.size(); ++i) w.push_back(a[i]);
      std::string out;
      if (ge::classic::content::fs_command(files, w, out)) say(c, out);
    });
  }
  con.add_command("fs_restart", "fs_restart: Lists again the folders and archives the game reads.",
                  [&files, say](ge::console::Console& c, const ge::console::Args&) {
                    say(c, ge::classic::content::fs_restart_text(files));
                  });
  con.set_command_related("fs_restart", "path mod");
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {{"softlink", "softunlink link"},
                                                              {"softunlink", "softlink unlink"},
                                                              {"unlink", "link softunlink"},
                                                              {"link", "unlink softlink"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

}  // namespace shooters_edge::client
