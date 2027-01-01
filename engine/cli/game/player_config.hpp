// The player's configs as the game CLI's commands share them: the files the game reads at its
// start, each setting registered so a value is checked as the game checks it, and the one way a
// config is written.
//
// WRITING (`write_config`) never loses anything: the file as it was is kept as a BACKUP first
// (`<state>/config-backups/`, `config backups` and `config restore`), and a config the game writes
// itself as it quits is refused while the game runs (`Places::running`, core/running_mark.hpp),
// since the game would write over the change. A server's or a hub's config may hold passwords, so a
// new one, or one given a password, is its owner's alone to read; every backup is.
//
// PASSWORDS are never printed (`secret_name`, `shown`): an answer ends up in an agent's talk. It
// says that one is set, and the file holds it.
//
// ge:summary The player's configs for the game CLI: read, found by name, written with a backup
// ge:keywords gamecli player-config load_player write_config config-backup backups restore
// ge:keywords password secret_name shown hidden-password
// ge:keywords game-is-running find_config config_to_write named-config
// ge:skill agent-interface console
// ge:test tests/gamecli_config_test.cpp tests/gamecli_settings_test.cpp
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "cli/game/gamecli.hpp"
#include "console/catalog.hpp"
#include "console/console.hpp"

namespace ge::gamecli {

bool read_text(const std::filesystem::path& p, std::string& out);

// The player's settings as the game would read them: the catalog's cvars, then the configs. With
// `--side` a server's or the hub's, in the same shape (sides.hpp).
struct Player {
  std::shared_ptr<void> held;  // what the console's settings are bound to (sides.hpp)
  std::unique_ptr<console::Console> console = std::make_unique<console::Console>(false);
  std::vector<console::CatalogEntry> catalog;
  bool have_catalog = false;
  std::filesystem::path dir;
  bool have_config = false;
  // The configs the game reads, in its order, the last to set a setting winning: those only
  // read (`Places::first`), the series' one (when there is one), config.cfg, the game's own.
  struct File {
    std::filesystem::path path;
    std::string text;
    bool there = false;
  };
  std::vector<File> files;
  size_t written = 0;  // the first of `files` a change may go to
};

// `catalog`: the game is started hidden once to write its catalog when there is none yet.
bool load_player(Ctx& ctx, Player& p, bool run_config = true, bool catalog = true);

// Whether `name` holds a password or another secret, and a value of it as an answer shows it.
bool secret_name(std::string_view name);
std::string shown(std::string_view name, const std::string& value);
// A config's text with its passwords hidden.
std::string shown_text(const console::Console& c, std::string_view text);

// What an answer says when the game has written no catalog yet, so nothing can be checked.
std::string no_catalog_note(const Ctx& ctx);
// A name that is no setting's, refused: with the nearest one, or, where the game's settings are
// not known, with how to get them.
int refuse_unknown(Ctx& ctx, const std::string& name, const std::string& near, bool have_catalog);
// The cvar `name` sets: its own, or the one another name for it reaches; null for none, and for a
// spelling that sets several at once.
console::Cvar* named(Player& p, const std::string& name);

// Why `value` is none that `v` takes, or "": a number setting given a word, a switch what is no
// switch's, a setting with words of its own another one. The console reads the first two as 0 and
// keeps the third, which then does nothing: a command line must not do that in silence.
std::string value_fault(const console::Cvar& v, const std::string& value);

// The folders a config is found in by its name: `Places::configs`, else the settings folder.
std::vector<std::filesystem::path> config_folders(const Ctx& ctx);
// The config `name` names: a path to a file, a config the game reads at its start by its file
// name, or one in the folders (".cfg" may be left out); empty when there is none.
std::filesystem::path find_config(const Ctx& ctx, const Player& p, const std::string& name);
// `name` as the game's `cfg_load` finds it: with the ".cfg" it was found by.
std::string name_to_load(const Ctx& ctx, const Player& p, const std::string& name);
// The same, or where a new one of that name goes; empty when the name leads out of the folder.
std::filesystem::path config_to_write(const Ctx& ctx, const Player& p, const std::string& name);
// Whether the game writes `file` itself as it quits.
bool kept_by_the_game(const Ctx& ctx, const std::filesystem::path& file);
bool game_runs(const Ctx& ctx);

// `text` written to `file` (WRITING above): 0, or the exit code of a refusal already made.
// `instead`: what the player can do in the running game ("" nothing). `backup`: the backup's id,
// "" when nothing was written. `secret`: the change is a password.
int write_config(Ctx& ctx, const std::filesystem::path& file, const std::string& text,
                 const std::string& instead, std::string& backup, bool secret = false);
// Refused because the game runs and keeps `file`, the answer made; 0 when it may be written.
int refuse_while_running(Ctx& ctx, const std::filesystem::path& file, const std::string& instead);

struct Backup {
  std::string id;              // "20270101-120000", with "-2" for a second in one second
  std::filesystem::path file;  // the config it is of
  std::filesystem::path kept;  // where the backup lies
  bool none = false;           // there was no file: putting it back takes the file away
};
inline constexpr size_t kMostBackups = 200;   // the oldest go
std::vector<Backup> backups(const Ctx& ctx);  // the newest first
// `file` kept as it is now, also that there is none; false with `error`.
// `made`: the game has just made the file, so what is kept is that there was none.
bool keep_backup(const Ctx& ctx, const std::filesystem::path& file, std::string& id,
                 std::string& error, bool made = false);

}  // namespace ge::gamecli
