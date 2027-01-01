// A classic install's configs run in its own order (install_configs.hpp).
//
// ge:summary A classic install's configs run in its own order: default, main config, autoexec
// ge:keywords install-configs start_configs config_dirs second-program two_programs default-keys
// ge:skill shooter console
// ge:test tests/shooters_edge_install_configs_test.cpp
#include "shooters_edge/client/content/install_configs.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "console/cfg.hpp"
#include "console/lex.hpp"
#include "core/output.hpp"
#include "shooters_edge/classic/game_configs.hpp"
#include "shooters_edge/classic/video_modes.hpp"
#include "shooters_edge/client/content/kept_games.hpp"
#include "shooters_edge/client/content/load_order.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace {

namespace fs = std::filesystem;
namespace con = ge::console;

// The files Quake II's client runs after autoexec.cfg and after the command line.
constexpr std::string_view kPostexecFile = "postexec.cfg";
constexpr std::string_view kFsDefault = "fs_default";
constexpr std::string_view kPostinitFile = "postinit.cfg";

std::string lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return s;
}

// The entry of `dir` named `name` in any case, or "".
fs::path entry_named(const fs::path& dir, std::string_view name) {
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec))
    if (lower(e.path().filename().string()) == lower(std::string(name))) return e.path();
  return {};
}

// The game folders a config is looked for in, the mod's first: `game` when it is a mod (not the
// base folder in any case), then the base folder.
std::vector<std::string_view> game_folders(const std::string& game,
                                           const ge::classic::content::Profile& content) {
  std::vector<std::string_view> out;
  if (!game.empty() && lower(game) != lower(std::string(content.base_dir))) out.emplace_back(game);
  out.push_back(content.base_dir);
  return out;
}

// The install's main configs, in the order its client tries them; the first that is there runs.
// Quake II's client reads `config.cfg` on Linux and macOS and `q2config.cfg` on Windows; the
// other is tried after, so an install carried from one system to another keeps its settings.
std::vector<fs::path> main_configs(const fs::path& root, const std::string& game,
                                   const ge::classic::content::Profile& content,
                                   const LoadOrder& order) {
  std::vector<fs::path> out;
  const auto add = [&](const fs::path& dir) {
    for (const std::string_view n : order.main_files)
      if (!n.empty()) out.push_back(dir / std::string(n));
  };
  if (order.main_where == MainWhere::client_configs) {
    if (const fs::path client = entry_named(root, order.client_folder); !client.empty())
      if (const fs::path configs = entry_named(client, "configs"); !configs.empty()) add(configs);
    return out;
  }
  for (const std::string_view folder : game_folders(game, content))
    if (const fs::path dir = entry_named(root, folder); !dir.empty()) add(dir);
  return out;
}

// The text of default.cfg from the packs of the game folders (the mod's first), each folder's
// packs searched before its loose copy as its client ranks them; false when none holds one. With
// `beside`, only the packs that order leaves unopened are searched.
bool defaults_from_packs(const fs::path& root, const std::string& game,
                         const ge::classic::content::Profile& content, const LoadOrder& order,
                         std::string& text, std::string& from, const LoadOrder* beside = nullptr) {
  for (const std::string_view folder : game_folders(game, content)) {
    const fs::path dir = entry_named(root, folder);
    if (dir.empty()) continue;
    std::vector<std::string> archives =
        ge::vfs::game_archives(root.string(), dir.filename().string(), order.layout);
    if (beside != nullptr) {
      const std::vector<std::string> shared =
          ge::vfs::game_archives(root.string(), dir.filename().string(), beside->layout);
      std::erase_if(archives, [&](const std::string& pack) {
        return std::ranges::find(shared, pack) != shared.end();
      });
    }
    for (const std::string& pack : archives | std::views::reverse) {  // the winner first
      std::vector<uint8_t> bytes;
      if (!ge::vfs::read_from_pack(pack, con::kDefaultFile, &bytes, nullptr)) continue;
      text.assign(bytes.begin(), bytes.end());
      from = pack + "/" + std::string(con::kDefaultFile);
      return true;
    }
    if (order.layout.archives_over_loose && beside == nullptr) {
      std::ifstream f(dir / con::kDefaultFile, std::ios::binary);
      if (!f) continue;
      text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
      from = (dir / con::kDefaultFile).string();
      return true;
    }
  }
  return false;
}

// A pack's default.cfg without its `alias newgame` line: the window reads that alias itself (its
// first map and movies, game_folder.hpp's new_game_level) and NEW GAME is its own command, which
// an alias of that name could only shadow or, once the command is there, be refused beside.
std::string without_new_game_alias(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string_view line(text.data() + at, end - at);
    at = end + 1;
    const std::vector<std::string> words = con::tokenize(line);
    if (words.size() >= 2 && lower(words[0]) == "alias" && lower(words[1]) == "newgame") continue;
    out.append(line);
    out += '\n';
  }
  return out;
}

// `text` run to its end, `wait`s included, as a config's lines (`from` its file); ahead of a
// recipe that sleeps, so a game opened by a recipe's line has its configs run at once.
void run_text(con::Console& c, const std::string& text, const std::string& from = "config") {
  c.past_sleep([&c, &text, &from] {
    c.append_file(from, from, text);
    for (int n = 0; n < con::kMaxFrames && c.pending(); ++n) c.run();
  });
}

// The file at `path` run to its end; false when it is not there.
bool run_path(con::Console& c, const fs::path& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  run_text(c, std::string{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()},
           path.string());
  return true;
}

// A series config an older build wrote (no `kSeriesMark`) without its `cl_run 0`: Quake II's own
// default.cfg says that, and those builds saved it as the player's, so every game walked. One the
// player chose comes back the same way once, and is kept from the next save on.
std::string without_older_leftovers(const std::string& text) {
  if (!text.starts_with(con::kSavedHeader) || text.find(kSeriesMark) != std::string::npos)
    return text;
  std::string out;
  out.reserve(text.size());
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    // The value, then the help a save writes beside it.
    const std::vector<std::string> w = con::tokenize(line);
    const bool walks = w.size() >= 2 && w[0] == "cl_run" && std::atof(w[1].c_str()) == 0;
    out += (walks ? std::string() : line) + "\n";
  }
  return out;
}

// The series' config at `path` run to its end; false when it is not there.
bool run_series_path(con::Console& c, const fs::path& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
  run_text(c, without_older_leftovers(text), path.string());
  return true;
}

// Whose the plain name of a setting each game keeps for itself is (console/cvar.hpp § PER GAME) in
// the configs read from here on: the loaded game's (its own files, and any the player runs later:
// autoexec.cfg, `exec`), or every game's (the series' configs and the defaults).
void configs_are_the_game_s(con::Console& c, bool on) { c.cvars().set_reading_own_config(on); }

// Settings each game keeps for itself as a series config saved while the games shared them has
// them: Quake's, and a player's looks and favourites every game's. Every row's game, built in or
// not: another build of the same player's reads the same config.
void give_each_game_its_own(con::Console& c) {
  std::vector<std::string> scopes;
  for (const profiles::GameProfile& g : profiles::kGameProfiles) scopes.push_back(game_scope(g));
  const std::vector<std::string_view> all(scopes.begin(), scopes.end());
  c.cvars().give_shared_to(game_scope(profiles::q1_game()), all);
}

// The series' configs run in turn, with the loaded game's layer away; the files that were there.
std::vector<std::string> run_series_configs(con::Console& c, const SeriesConfig& series) {
  std::vector<std::string> ran;
  configs_are_the_game_s(c, false);
  const auto run = [&] {
    for (const fs::path& f : with_game_files(series.files))
      if (run_series_path(c, f)) ran.push_back(f.string());
  };
  if (series.outside)
    series.outside(run);
  else
    run();
  give_each_game_its_own(c);
  configs_are_the_game_s(c, true);
  return ran;
}

// `name` found on the console's search path and run; false when it is not there.
bool run_named(con::Console& c, std::string_view name, ConfigsRun& out) {
  std::string text;
  if (!c.read_file(name, text)) return false;
  c.past_sleep([&c, name] {  // ahead of a recipe that sleeps (`+exec` before postinit, Quake II)
    c.exec_file(name);
    for (int n = 0; n < con::kMaxFrames && c.pending(); ++n) c.run();
  });
  out.files.emplace_back(name);
  return true;
}

// Each game folder's autoexec.cfg, the base folder's then the mod's; with neither, the one the
// search path finds in their place.
void run_folder_autoexecs(con::Console& c, const fs::path& root, const std::string& game,
                          const ge::classic::content::Profile& content, ConfigsRun& out) {
  bool ran = false;
  for (const std::string_view folder : game_folders(game, content) | std::views::reverse) {
    const fs::path dir = entry_named(root, folder);
    if (dir.empty() || !run_path(c, dir / con::kAutoexecFile)) continue;
    out.files.push_back((dir / con::kAutoexecFile).string());
    ran = true;
  }
  if (!ran) run_named(c, con::kAutoexecFile, out);
}

// The console's own keys (the one under the tilde, the ISO key) in each mode, kept across a config
// that starts with `unbindall`.
struct KeptKeys {
  std::vector<std::pair<std::pair<con::BindMode, std::string>, std::string>> binds;
};
constexpr const char* kConsoleKeys[] = {"`", "nonus"};
// The window's move keys: kept over a pack's own default.cfg (its layout moves on the arrows and
// binds A to look up and the right button to sidestep), so W A S D, SPACE and the buttons still
// move, jump and fire; and its number keys (`weapon <n>` in every game, where a pack binds its own
// game's words, Quake II's `use <item>`). A player's own config, run after, binds them as it likes.
constexpr const char* kMoveKeys[] = {"w", "a", "s", "d", "space", "mouse1", "mouse2"};
constexpr const char* kNumberKeys[] = {"1", "2", "3", "4", "5", "6", "7", "8"};
constexpr const char* kScreenshotKey = "f12";

KeptKeys keep_move_keys(const con::Console& c) {
  KeptKeys k;
  for (const char* key : kMoveKeys)
    if (const std::string& b = c.binds().get(con::BindMode::game, key); !b.empty())
      k.binds.push_back({{con::BindMode::game, key}, b});
  // A number key only while it is the window's own (`weapon <n>`): a player's own bind is his
  // config's to set again, never a game's default.
  for (const char* key : kNumberKeys)
    if (c.binds().get(con::BindMode::game, key) == std::string("weapon ") + key)
      k.binds.push_back({{con::BindMode::game, key}, std::string("weapon ") + key});
  return k;
}

void restore_move_keys(con::Console& c, const KeptKeys& k) {
  for (const auto& [at, command] : k.binds) c.binds().set(at.first, at.second, command);
}
// The window's own defaults kept over a pack's default.cfg: Quake II's turns `lookspring` on, which
// levels the view of a player who lets +mlook go, where ours is off in every game, and `cl_run`
// off, where every other game always runs. A player's own config, run after, sets them as they
// like.
constexpr const char* kKeptSettings[] = {"lookspring", "cl_run"};
struct KeptSetting {
  std::string name, value;
  bool explicit_set = false;
};
using KeptSettings = std::vector<KeptSetting>;

KeptSettings keep_window_settings(con::Console& c) {
  KeptSettings k;
  for (const char* name : kKeptSettings)
    if (const con::Cvar* v = c.cvars().find(name); v != nullptr)
      k.push_back({name, v->value, v->explicit_set});
  return k;
}

// As if the pack's file had not named them: neither its default nor a choice the player made.
void restore_window_settings(con::Console& c, const KeptSettings& k) {
  for (const auto& [name, value, explicit_set] : k) {
    c.cvars().set(name, value, con::Source::code);
    if (con::Cvar* v = c.cvars().find(name); v != nullptr) {
      v->explicit_set = explicit_set;
      v->shipped.reset();
    }
  }
}
constexpr con::BindMode kKeyModes[] = {con::BindMode::game, con::BindMode::console};

KeptKeys keep_console_keys(const con::Console& c) {
  KeptKeys k;
  for (const con::BindMode m : kKeyModes)
    for (const char* key : kConsoleKeys)
      if (const std::string& b = c.binds().get(m, key); !b.empty())
        k.binds.push_back({{m, key}, b});
  return k;
}

void restore_console_keys(con::Console& c, const KeptKeys& k) {
  for (const auto& [at, command] : k.binds)
    if (c.binds().get(at.first, at.second).empty()) c.binds().set(at.first, at.second, command);
}

// The other program's keys (two_programs, content/load_order.hpp): a game whose multiplayer program
// ships a default.cfg of its own in packs its single player one never opens. Each key that file
// binds and the game's own left free is bound as it says, among the game's defaults, so the one
// window has both programs' keys; a key both use keeps the single player's.
void run_second_program_keys(con::Console& c, const fs::path& root, const std::string& game,
                             const ge::classic::content::Profile& content, ConfigsRun& out) {
  if (!ge::classic::content::two_programs(content)) return;
  std::string text, from;
  if (!defaults_from_packs(root, game, content, load_order_of(content, true), text, from,
                           &load_order_of(content, false)))
    return;
  std::string added;
  for (const con::Line& line : con::split_commands(text)) {
    const std::vector<std::string> words = con::tokenize(line.text);
    if (words.size() >= 3 && lower(words[0]) == "bind" &&
        c.binds().get(con::BindMode::game, words[1]).empty())
      added += line.text + "\n";
  }
  if (added.empty()) return;
  run_text(c, added, from);
  out.files.push_back(from);
}

// The text of `name` in the packs of the game folder `folder` (the winner first); false when none
// holds it.
bool folder_pack_text(const fs::path& root, std::string_view folder, const LoadOrder& order,
                      std::string_view name, std::string& text, std::string& from) {
  const fs::path dir = entry_named(root, folder);
  if (dir.empty()) return false;
  const std::vector<std::string> archives =
      ge::vfs::game_archives(root.string(), dir.filename().string(), order.layout);
  for (const std::string& pack : archives | std::views::reverse) {
    std::vector<uint8_t> bytes;
    if (!ge::vfs::read_from_pack(pack, name, &bytes, nullptr)) continue;
    text.assign(bytes.begin(), bytes.end());
    from = pack + "/" + std::string(name);
    return true;
  }
  return false;
}

// A command as words in lower case, so two files' copies of one line match across spacing.
std::string command_key(std::string_view command) {
  std::string key;
  for (const std::string& w : con::tokenize(command)) key += (key.empty() ? "" : " ") + lower(w);
  return key;
}

// What a mod's own default.cfg, inside its packs, adds to the base game's (Quake's order, where
// the base's copy in its packs is the game's own and does not run): the mod's lines the base's
// file lacks (a mission pack's keys for its new weapons, its aliases), run over the window's own
// layout, which stands. Nothing when the folder played is the base or the mod's packs hold none.
void run_mod_default_additions(con::Console& c, const fs::path& root, const std::string& game,
                               const ge::classic::content::Profile& content, const LoadOrder& order,
                               ConfigsRun& out) {
  const std::vector<std::string_view> folders = game_folders(game, content);
  if (folders.size() < 2) return;
  std::string mod_text, mod_from, base_text, base_from;
  if (!folder_pack_text(root, folders.front(), order, con::kDefaultFile, mod_text, mod_from))
    return;
  folder_pack_text(root, folders.back(), order, con::kDefaultFile, base_text, base_from);
  std::vector<std::string> base_keys;
  for (const con::Line& line : con::split_commands(base_text))
    base_keys.push_back(command_key(line.text));
  std::string added;
  for (const con::Line& line : con::split_commands(mod_text))
    if (std::ranges::find(base_keys, command_key(line.text)) == base_keys.end())
      added += line.text + "\n";
  if (added.empty()) return;
  run_text(c, added, mod_from);
  out.files.push_back(mod_from);
}

// The game's default.cfg: from its packs where its order reads it there (keeping the console's
// keys, the move keys and the window's settings over its `unbindall`), else on the search path.
void run_defaults(con::Console& c, const fs::path& root, const std::string& game,
                  const ge::classic::content::Profile& content, const LoadOrder& order,
                  ConfigsRun& out) {
  std::string text, from;
  const KeptKeys kept = keep_console_keys(c);
  if (order.defaults_in_packs && defaults_from_packs(root, game, content, order, text, from)) {
    const KeptKeys moves = keep_move_keys(c);
    const KeptSettings settings = keep_window_settings(c);
    run_text(c, without_new_game_alias(text), from);
    restore_move_keys(c, moves);
    restore_window_settings(c, settings);
    out.files.push_back(from);
    run_second_program_keys(c, root, game, content, out);
  } else {
    run_named(c, con::kDefaultFile, out);
    if (!order.defaults_in_packs) run_mod_default_additions(c, root, game, content, order, out);
  }
  restore_console_keys(c, kept);
  // F12 takes a screenshot in every game: kept over a default.cfg's `unbindall` unless that file
  // binds the key to something of its own.
  if (c.binds().get(con::BindMode::game, kScreenshotKey).empty())
    c.binds().set(con::BindMode::game, kScreenshotKey, "screenshot");
}

// The settings the player chose, which the next game's default.cfg must not take from them.
std::vector<std::pair<std::string, std::string>> player_settings(const con::Cvars& cvars) {
  std::vector<std::pair<std::string, std::string>> out;
  for (const con::Cvar* v : cvars.sorted())
    if ((v->flags & con::kArchive) != 0 && (v->flags & con::kReadOnly) == 0 && v->explicit_set &&
        (v->flags & con::kPerGame) == 0 &&   // each game's own: none goes along to the next
        !v->scoped.contains(cvars.scope()))  // this game's own value stands by itself
      out.emplace_back(v->name, con::player_value(*v, cvars.scope()));
  return out;
}

// Those choices back over what the game's files set, as the player's: kept by a save and by the
// next game loaded, even where the game's files say the same.
void put_player_settings(con::Cvars& cvars,
                         const std::vector<std::pair<std::string, std::string>>& chosen) {
  for (const auto& [name, value] : chosen) {
    cvars.set(name, value, con::Source::local);
    if (con::Cvar* v = cvars.find(name); v != nullptr) v->said = value;
  }
}

// Whether default.cfg runs (`fs_default`): the command line's `+set fs_default` first, as it runs
// only after the configs, else the setting as it stands (on when it is not registered).
bool defaults_wanted(const con::Console& c, const std::vector<std::string>& sets) {
  for (size_t i = 0; i + 2 < sets.size(); ++i)
    if (lower(sets[i]) == "+set" && lower(sets[i + 1]) == kFsDefault)
      return std::atof(sets[i + 2].c_str()) != 0;
  const con::Cvar* on = c.cvars().find(kFsDefault);
  return on == nullptr || on->on();
}

}  // namespace

std::vector<fs::path> config_dirs(const std::string& basedir, const std::string& game,
                                  const ge::classic::content::Profile& content) {
  const fs::path root = basedir.empty() ? fs::path(".") : fs::path(basedir);
  std::vector<fs::path> dirs{settings_dir(basedir, game)};
  const auto add = [&](std::string_view name) {
    const fs::path p = entry_named(root, name);
    if (p.empty()) return;
    for (const fs::path& d : dirs)
      if (d == p) return;
    dirs.push_back(p);
  };
  add(game);
  if (!load_order_of(content).client_folder.empty()) add(load_order_of(content).client_folder);
  add(content.base_dir);
  dirs.emplace_back(".");
  return dirs;
}

bool run_game_settings(con::Console& c, const std::string& basedir, const std::string& game,
                       const ge::classic::content::Profile& content,
                       const std::function<void(std::span<const fs::path>)>& under_player) {
  const fs::path root = basedir.empty() ? fs::path(".") : fs::path(basedir);
  const fs::path own = settings_dir(basedir, game) / con::kConfigFile;
  ConfigsRun out;
  const ge::classic::ClassicModeQuiet same_size;   // the window keeps its size (video_modes.hpp)
  const ge::classic::ConfigsRunning files_run(c);  // no file resets what is read here
  // The console's own key closes it again whatever `unbindall` the files below run.
  const KeptKeys console_keys = keep_console_keys(c);
  configs_are_the_game_s(c, false);  // the defaults first
  if (defaults_wanted(c, {})) {
    // The player's own binds laid over the new game's defaults, never the last game's defaults.
    const std::vector<con::BindChange> mine = c.binds().changes();
    c.drop_default_aliases();    // the last game's own aliases go; the player's stay
    c.cvars().begin_defaults();  // the last game's own values go too
    const std::vector<std::pair<std::string, std::string>> chosen = player_settings(c.cvars());
    run_defaults(c, root, game, content, load_order_of(content), out);
    if (under_player) under_player({&own, 1});  // a preset's binds among the game's defaults
    c.cvars().keep_defaults();
    put_player_settings(c.cvars(), chosen);
    c.binds().keep_defaults();
    c.keep_alias_defaults();
    c.binds().apply(mine);
  } else if (under_player) {
    c.cvars().begin_defaults();
    const std::vector<std::pair<std::string, std::string>> chosen = player_settings(c.cvars());
    under_player({&own, 1});
    c.cvars().keep_defaults();
    put_player_settings(c.cvars(), chosen);
  }
  configs_are_the_game_s(c, true);
  const bool ran = run_path(c, own);
  ge::classic::register_game_config(c);
  ge::classic::note_series_config(c);
  ge::classic::run_game_config(c);  // the game's own config stands over both
  const con::Cvar* again = c.cvars().find("fs_autoexec");
  if (again != nullptr && again->on()) {
    run_folder_autoexecs(c, root, game, content, out);
    run_named(c, kPostexecFile, out);
  }
  restore_console_keys(c, console_keys);
  return ran;
}

void lay_as_defaults(con::Console& c, const std::function<void()>& run) {
  std::vector<std::pair<std::string, std::string>> shipped;  // what default.cfg gave
  for (const con::Cvar* v : c.cvars().sorted())
    if (v->shipped) shipped.emplace_back(v->name, *v->shipped);
  const std::vector<con::BindChange> keys = c.binds().changes();
  c.cvars().begin_defaults();
  const std::vector<std::pair<std::string, std::string>> chosen = player_settings(c.cvars());
  for (const auto& [name, value] : shipped)
    c.cvars().set(name, value, con::Source::local, /*create=*/true);
  run();
  c.cvars().keep_defaults();
  put_player_settings(c.cvars(), chosen);
  c.binds().keep_defaults();
  c.binds().apply(keys);
}

void run_global_settings(con::Console& c, const std::string& basedir, const std::string& game,
                         const SeriesConfig& series) {
  const ge::classic::ClassicModeQuiet same_size;   // the window keeps its size (video_modes.hpp)
  const ge::classic::ConfigsRunning files_run(c);  // no file resets what is read here
  const KeptKeys console_keys = keep_console_keys(c);
  ge::classic::put_back_defaults(c);
  run_series_configs(c, series);
  run_path(c, settings_dir(basedir, game) / con::kConfigFile);
  restore_console_keys(c, console_keys);
}

bool commands_given(const std::vector<std::string>& plus) {
  for (const std::string& w : plus)
    if (w.starts_with('+') && !lower(w).starts_with("+set")) return true;
  return false;
}

std::string start_films(con::Console& c, const LoadOrder& order) {
  std::string films(order.logo_film);
  if (const con::Cvar* played = c.cvars().find("com_introplayed");
      !order.intro_film.empty() && played != nullptr && !played->on()) {
    c.cvars().set("com_introplayed", "1", con::Source::local);
    if (!films.empty()) films += '+';
    films += order.intro_film;
  }
  if (!films.empty()) c.append("cinematic " + films + "\n");  // run once the film player is up
  return films;
}

bool take_safe_line(std::vector<std::string>& plus) {
  for (size_t i = 0; i < plus.size(); ++i) {
    const std::string word = lower(plus[i]);
    if (word != "+safe" && word != "+cvar_restart") continue;
    size_t end = i + 1;  // the line's own words, up to the next +
    while (end < plus.size() && !plus[end].starts_with('+')) ++end;
    plus.erase(plus.begin() + static_cast<std::ptrdiff_t>(i),
               plus.begin() + static_cast<std::ptrdiff_t>(end));
    return true;
  }
  return false;
}

ConfigsRun start_configs(con::Console& c, const std::string& basedir, const std::string& game,
                         const ge::classic::content::Profile& content,
                         const std::vector<std::string>& given, const SeriesConfig& series) {
  ConfigsRun out;
  if (!c.config_file().empty()) {  // a session's own config: the engine's order
    con::start(c, con::client_order(c), given);
    return out;
  }
  const ge::classic::ConfigsRunning files_run(c);  // no file resets what is read here
  const fs::path root = basedir.empty() ? fs::path(".") : fs::path(basedir);
  const LoadOrder& order = load_order_of(content);
  std::vector<std::string> plus = given;
  if (order.safe_start) out.safe = take_safe_line(plus);
  const fs::path own = settings_dir(basedir, game) / con::kConfigFile;
  fs::path main;
  for (const fs::path& p : main_configs(root, game, content, order)) {
    std::error_code ec;
    if (!fs::is_regular_file(p, ec)) continue;
    main = p;
    break;
  }
  std::vector<std::string> sets, rest;
  con::split_command_line(plus, sets, rest);
  // The files restate the video mode the game was saved with: the window keeps the size it was
  // saved with (video_modes.hpp). The command line's own mode is the player's, and moves it.
  std::optional<ge::classic::ClassicModeQuiet> files_quiet(std::in_place);
  // While the files run, a line no command takes is counted and passed over; the host's own
  // handler for such lines comes back after.
  const std::function<bool(const con::Args&)> host = c.unknown();
  const auto counting = [&c, &out, &host](bool on) {
    if (on) {
      c.set_unknown([&out](const con::Args&) {
        out.passed_over++;
        return true;
      });
    } else {
      c.set_unknown(host);
    }
  };
  const auto run_file = [&](const fs::path& p) {  // the game's own: its main config, its saved ones
    configs_are_the_game_s(c, true);
    if (run_path(c, p))
      out.files.push_back(p.string());
    else
      c.note_missing(p.string());  // told as looked for (cfg_trace, `secli config list`)
  };
  // The window's saved settings: the series' one config, then the game's own file.
  const auto run_own = [&] {
    c.binds().keep_defaults();  // the game's own keys: the series' config holds only the player's
    c.keep_alias_defaults();    // and its own aliases (default.cfg's demo loop, newgame)
    for (std::string& f : run_series_configs(c, series)) out.files.push_back(std::move(f));
    run_file(own);
    ge::classic::register_game_config(c);  // the game's own config: `cfg_reset all` deletes it
    ge::classic::note_series_config(c);
    const fs::path game_own = settings_dir(basedir, game) / ge::classic::game_config_name(c);
    run_file(game_own);  // over both, when the player saved one (cfg_save_game)
  };
  // The game's order as the engine's steps (console/cfg.hpp's `start`), each of its own kind.
  using Kind = con::StartStep::Kind;
  const auto own_step = [](std::function<void()> run) {
    return con::StartStep{Kind::own, {}, std::move(run)};
  };
  std::vector<con::StartStep> steps;
  for (const StartStep step : order.start) {
    switch (step) {
      case StartStep::defaults:
        steps.push_back(own_step([&] {
          // What the game's own files set is its default, never saved as the player's choice.
          configs_are_the_game_s(c, false);
          c.cvars().begin_defaults();
          if (defaults_wanted(c, sets)) run_defaults(c, root, game, content, order, out);
          if (series.under_player) {
            std::vector<fs::path> player = series.files;
            if (!main.empty()) player.insert(player.begin(), main);
            player.push_back(own);
            series.under_player(player);
          }
          c.cvars().keep_defaults();
        }));
        break;
      case StartStep::autoexec_before_main:
        steps.push_back(own_step([&] {
          if (!main.empty()) run_named(c, con::kAutoexecFile, out);
        }));
        break;
      case StartStep::main:
        steps.push_back(own_step([&] {
          if (out.safe) return;  // started safe: none of the saved settings
          if (main.empty())
            run_own();
          else
            run_file(main);
        }));
        break;
      case StartStep::autoexec:
        steps.push_back(own_step([&] { run_named(c, con::kAutoexecFile, out); }));
        break;
      case StartStep::folder_autoexecs:
        steps.push_back(own_step([&] { run_folder_autoexecs(c, root, game, content, out); }));
        break;
      case StartStep::postexec:
        steps.push_back(own_step([&] { run_named(c, kPostexecFile, out); }));
        break;
      case StartStep::own:
        steps.push_back(own_step([&] {
          if (!main.empty() && !out.safe) run_own();
        }));
        break;
      case StartStep::command_sets:  // the command line's lines are the player's: none counted
        steps.push_back(own_step([&] {
          counting(false);
          files_quiet.reset();
        }));
        steps.push_back({Kind::command_sets, {}, {}});
        break;
      case StartStep::command_rest:
        steps.push_back(own_step([&] { counting(false); }));
        steps.push_back({Kind::command_rest, {}, {}});
        break;
      case StartStep::postinit:
        steps.push_back(own_step([&] {
          counting(true);
          run_named(c, kPostinitFile, out);
        }));
        break;
    }
  }
  counting(true);
  const KeptKeys console_keys = keep_console_keys(c);  // over every file's `unbindall`
  con::start(c, steps, plus);
  restore_console_keys(c, console_keys);
  counting(false);
  files_quiet.reset();
  if (!commands_given(plus)) out.films = start_films(c, order);
  return out;
}

void start_configs_told(con::Console& c, const std::string& basedir, const std::string& game,
                        const ge::classic::content::Profile& content,
                        const std::vector<std::string>& plus, const SeriesConfig& series) {
  if (const ConfigsRun ran = start_configs(c, basedir, game, content, plus, series);
      ran.passed_over > 0)
    ge::core::output::status("shooters_edge: " + std::to_string(ran.passed_over) +
                             " lines of the install's configs name settings this game does not "
                             "have; passed over");
}

std::string mod_startdemos(const std::string& basedir, const std::string& game,
                           const ge::classic::content::Profile& content,
                           std::string_view fallback) {
  const std::vector<std::string_view> folders = game_folders(game, content);
  if (folders.size() < 2)
    return std::string(fallback);  // the base folder: the game's own list stands
  const fs::path root = basedir.empty() ? fs::path(".") : fs::path(basedir);
  const fs::path dir = entry_named(root, folders.front());
  if (dir.empty()) return std::string(fallback);
  // A start file's text: the winning pack's copy, else a loose one; "" when there is none.
  const auto start_file = [&](std::string_view name) {
    std::string text;
    const std::vector<std::string> archives = ge::vfs::game_archives(
        root.string(), dir.filename().string(), load_order_of(content).layout);
    for (const std::string& pack : archives | std::views::reverse) {  // the winner first
      std::vector<uint8_t> bytes;
      if (!ge::vfs::read_from_pack(pack, name, &bytes, nullptr)) continue;
      text.assign(bytes.begin(), bytes.end());
      return text;
    }
    const fs::path loose = entry_named(dir, name);
    if (loose.empty()) return text;
    std::ifstream f(loose, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return text;
  };
  std::string list;
  for (const con::Line& line : con::split_commands(start_file("quake.rc"))) {
    const std::vector<std::string> words = con::tokenize(line.text);
    if (words.size() < 2 || lower(words.front()) != "startdemos") continue;
    list.clear();  // the last one wins, as it would run last
    for (size_t i = 1; i < words.size(); ++i) list += (i > 1 ? " " : "") + words[i];
  }
  // Quake II's packs name theirs in their own default.cfg's demo aliases instead.
  if (list.empty()) list = ge::classic::content::title_demos(start_file("default.cfg"));
  return list.empty() ? std::string(fallback) : list;
}

}  // namespace shooters_edge::client
