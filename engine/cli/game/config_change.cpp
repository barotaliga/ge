// The player's configs changed (commands.hpp): the active one saved under a name or a named one
// made active, both written by the game itself; a key bound and an alias made in one config file,
// every other byte of it kept; and the backups every change leaves.
//
// ge:summary The game CLI's config save, use, bind and alias, and its backups and restore
// ge:keywords gamecli config-save config-use config-bind config-alias config-backups
// ge:keywords config-restore bind-key unbind undo
// ge:skill agent-interface console
// ge:test tests/gamecli_config_test.cpp
#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "cli/game/commands.hpp"
#include "cli/game/config_ask.hpp"
#include "cli/game/player_config.hpp"
#include "cli/game/sides.hpp"
#include "console/cfg.hpp"
#include "console/cfg_edit.hpp"
#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "core/safe_path.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;
using core::json_arr;
using core::json_obj;
using core::json_str;
using core::json_strs;

namespace {

std::string cli(const Ctx& ctx) { return ctx.spec.cli; }

bool plain(const std::string& s) { return s.find_first_of("\"\n\r") == std::string::npos; }

// Whether `name` is a command of the game's already.
bool is_word_of(const con::Console& c, const std::string& name) {
  const std::vector<std::string> all = c.complete(name);
  return std::find(all.begin(), all.end(), con::lower(name)) != all.end();
}

// One line of one config changed: the file `--file` names, else the last one the game reads that
// says it, else the first a change goes to. `says`, `with`: whether a text has the line, and the
// text with it changed.
template <class Says, class With>
int change_line(Ctx& ctx, Player& p, Says says, With with, const std::string& what,
                const std::string& instead) {
  Player::File file;
  const std::string& game = p.console->cvars().scope();
  const bool one_game = ctx.has("one-game");
  if (one_game && game.empty())
    return refuse(ctx, 2, "--one-game is for where several games share a config", "leave it out");
  if (ctx.has("file") || one_game) {
    if (ctx.has("file"))
      file.path = config_to_write(ctx, p, ctx.flag("file"));
    else if (!ctx.places.own.empty())
      file.path = ctx.places.own;
    else if (ctx.side == Side::client)  // beside the game's own config.cfg, not the shared one
      file.path = p.dir / con::kConfigFile;
    else
      file.path = p.files[p.written].path;
    if (file.path.empty())
      return refuse(ctx, 2, "--file=" + ctx.flag("file") + " leads out of the configs' folder",
                    "name a config (--file=duel), or give its whole path");
    // The game's own beside a shared one (console/cfg.hpp, `game_file`), read with it by that game.
    if (const std::string own = con::game_file(file.path.string(), game); one_game && !own.empty())
      file.path = own;
    file.there = read_text(file.path, file.text);
  } else {
    size_t at = p.written;
    for (size_t k = at; k < p.files.size(); ++k)
      if (says(p.files[k].text)) at = k;
    file = p.files[at];
  }
  const std::string text = with(file.text);
  std::string backup;
  if (text != file.text)
    if (const int rc = write_config(ctx, file.path, text, instead, backup); rc != 0) return rc;
  std::string next;
  std::string autoexec;
  if (ctx.side == Side::client && !ctx.has("file") &&
      read_text(p.dir / con::kAutoexecFile, autoexec) && says(autoexec))
    next = "autoexec.cfg says it too and wins at the start: change it there (--file=autoexec)";
  if (next.empty() && ctx.side == Side::client && !game.empty() && !one_game &&
      !con::game_file(file.path.string(), game).empty())
    next = "every game here that reads this config gets it; --one-game is for the one game only";
  const std::string title = ctx.places.game.empty() ? game : ctx.places.game;
  // The game's own saves go to its own config once it has one (docs/console.md § Startup).
  if (next.empty() && one_game && !ctx.has("file") && !file.there)
    next = title + " has a config of its own now: what the player changes in it is saved there";
  return answer(ctx,
                json_obj({{"file", json_str(file.path.string())},
                          {"game", json_str(one_game ? game : "")},
                          {"changed", core::json_bool(text != file.text)},
                          {"backup", json_str(backup)}}),
                what + (one_game ? ", for " + title + " only," : "") + " in " + file.path.string(),
                text == file.text ? "it said so already"
                : ctx.has("file") && ctx.side == Side::client
                    ? "the game reads it when it runs this config"
                    : side_takes(ctx, ""),
                next);
}

// How a server or the hub is started on a config of its own.
std::string start_with(const Ctx& ctx, const fs::path& file) {
  return ctx.side == Side::hub
             ? "start the hub with --cfg=" + file.string()
             : cli(ctx) + " host --dedicated --cfg=" + file.string() + " starts a server on it";
}

// The configs the game keeps, each backed up; an exit code when one could not be.
int keep_all(Ctx& ctx, const Player& p, std::vector<std::string>& ids) {
  for (const Player::File& f : p.files) {
    std::string id, error;
    if (!f.there) continue;
    if (!keep_backup(ctx, f.path, id, error))
      return refuse(ctx, 1, error + ", so nothing was changed",
                    "check the folder's permissions, or pass --state=<dir>");
    ids.push_back(id);
  }
  return 0;
}

// A server's or the hub's settings as they stand, those off their default, in a config `file`.
int save_side(Ctx& ctx, const fs::path& file, const std::string& backup) {
  Player p;
  if (!load_player(ctx, p)) return 1;
  std::string text;
  for (const con::Cvar* v : p.console->cvars().sorted())
    if (!v->is_default() && (v->flags & con::kReadOnly) == 0 &&
        (ctx.side == Side::hub || (v->flags & con::kServer) != 0))
      text += v->name + " \"" + v->value + "\"\n";
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  if (!core::replace_file(file, text))
    return refuse(ctx, 1, file.string() + " cannot be written", "check the folder's permissions");
  return answer(ctx, json_obj({{"file", json_str(file.string())}, {"backup", json_str(backup)}}),
                "the settings are saved as " + file.string(), "", start_with(ctx, file));
}

}  // namespace

int cmd_config_save(Ctx& ctx) {
  if (ctx.words.size() != 1 || !plain(ctx.words[0]) || ctx.words[0].empty())
    return refuse(ctx, 2, "config save takes the name to save under",
                  cli(ctx) + " config save duel");
  const std::string& name = ctx.words[0];
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  const std::string file = con::cfg_file_name(name);
  if (!core::stays_inside(file) || name.find_first_of("/\\") != std::string::npos)
    return refuse(ctx, 2, "'" + name + "' is a path, not a name", cli(ctx) + " config save duel");
  const fs::path there = find_config(ctx, p, name);
  if (file == con::kConfigFile || file == con::kAutoexecFile ||
      (ctx.side != Side::client && p.files[p.written].path.filename() == fs::path(file)) ||
      (!there.empty() && kept_by_the_game(ctx, there)))
    return refuse(ctx, 2, file + " is read at every start; a saved config takes a name of its own",
                  cli(ctx) + " config save duel");
  std::string backup, error;
  if (!there.empty() && !ctx.has("force"))
    return refuse(ctx, 1, there.string() + " is there already",
                  "take another name, or --force writes over it (a backup is kept)");
  const fs::path goes = config_to_write(ctx, p, name);
  if ((!there.empty() || ctx.side != Side::client) && !keep_backup(ctx, goes, backup, error))
    return refuse(ctx, 1, error + ", so nothing was changed", "check the folder's permissions");
  if (ctx.side != Side::client) return save_side(ctx, goes, backup);
  Asked a;
  if (const int rc = ask_game(ctx, {"cfg_save " + quoted(goes.filename().string())}, true, a);
      rc != 0)
    return rc;
  const fs::path written = find_config(ctx, p, name);
  if (written.empty())
    return refuse(ctx, 1, std::string(ctx.spec.title) + " wrote no config called " + name,
                  cli(ctx) + " logs settings-report");
  // A new one is undone by taking it away again; one that could not be noted is saved all the same.
  if (there.empty()) keep_backup(ctx, written, backup, error, true);
  return answer(ctx, json_obj({{"file", json_str(written.string())}, {"backup", json_str(backup)}}),
                "the active config is saved as " + written.string(),
                "`cfg_load " + name + "` in the game's console loads it",
                cli(ctx) + " config use " + name + " makes it the one every start loads");
}

int cmd_config_use(Ctx& ctx) {
  if (ctx.words.size() != 1 || !plain(ctx.words[0]))
    return refuse(ctx, 2, "config use takes one config", cli(ctx) + " config use duel");
  const std::string& name = ctx.words[0];
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  if (ctx.side != Side::client) {
    const fs::path file = find_config(ctx, p, name);
    return refuse(ctx, 1, std::string(side_reader(ctx)) + " is told its config where it is started",
                  file.empty() ? cli(ctx) + " config list" + side_flag(ctx) + " names them"
                               : start_with(ctx, file));
  }
  if (const int rc = refuse_while_running(ctx, p.files[p.written].path,
                                          "type `cfg_load " + name + "` in its console");
      rc != 0)
    return rc;
  if (find_config(ctx, p, name).empty())
    return refuse(ctx, 1, "no config is called '" + name + "'",
                  cli(ctx) + " config list names them");
  std::vector<std::string> ids;
  if (const int rc = keep_all(ctx, p, ids); rc != 0) return rc;
  Asked a;
  if (const int rc =
          ask_game(ctx, {"cfg_load " + quoted(name_to_load(ctx, p, name)), "cfg_save"}, true, a);
      rc != 0)
    return rc;
  std::string next =
      ids.empty() ? "" : cli(ctx) + " config backups, then config restore, puts it back";
  return answer(ctx, json_obj({{"config", json_str(name)}, {"backups", json_strs(ids)}}),
                "the game now starts with what " + name + " sets, over what it had",
                "autoexec.cfg still runs after it, when there is one", next);
}

int cmd_config_bind(Ctx& ctx) {
  const bool remove = ctx.has("remove");
  if (ctx.side != Side::client)
    return refuse(ctx, 2, "only the player's own game has keys", "leave --side out");
  if (ctx.words.empty() || ctx.words.size() > 2 || (remove && ctx.words.size() != 1))
    return refuse(ctx, 2, "config bind takes a key and the command it runs (quoted)",
                  cli(ctx) + " config bind mouse2 \"+jump\"");
  con::BindMode mode = con::BindMode::game;
  if (ctx.has("mode") && !con::parse_mode(ctx.flag("mode"), mode))
    return refuse(ctx, 2, "--mode=" + ctx.flag("mode") + " is no kind of place keys work in",
                  cli(ctx) + " help config bind");
  std::string key;
  if (!con::normalize_key(ctx.words[0], key))
    return refuse(ctx, 2, "no key is called '" + ctx.words[0] + "'",
                  "write it as the game does: a letter, f1, space, mouse1, mwheelup, uparrow");
  if (ctx.words.size() == 1 && !remove) {  // what it runs now
    Asked a;
    if (const int rc = ask_game(ctx, {}, false, a); rc != 0) return rc;
    std::string command;
    bool own = false;
    for (const con::ReportBind& b : a.now.binds)
      if (b.mode == con::mode_name(mode) && b.key == key) {
        command = b.command;
        own = b.own;
      }
    return answer(ctx,
                  json_obj({{"key", json_str(key)},
                            {"command", json_str(command)},
                            {"own", core::json_bool(own)},
                            {"note", json_str(a.note)}}),
                  key + (command.empty() ? " runs nothing" : " runs: " + command),
                  own ? "the player's own" : "the game's default",
                  cli(ctx) + " config bind " + key + " \"<command>\" changes it");
  }
  const std::string command = remove ? "" : ctx.words[1];
  if (!plain(command))
    return refuse(ctx, 2, "a bound command may not hold a quote or a line break",
                  "make an alias of it (" + cli(ctx) + " config alias), and bind its name");
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  const std::optional<std::string> asked = remove ? std::nullopt : std::optional(command);
  return change_line(
      ctx, p, [&](const std::string& t) { return con::cfg_binds(t, mode, key); },
      [&](const std::string& t) { return con::cfg_with_bind(t, mode, key, asked); },
      key + (remove            ? " back to the game's default"
             : command.empty() ? " runs nothing"
                               : " runs: " + command),
      remove || command.empty() ? ""
                                : "type `bind " + key + " \"" + command + "\"` in its console");
}

int cmd_config_alias(Ctx& ctx) {
  const bool remove = ctx.has("remove");
  if (ctx.words.size() != (remove ? 1u : 2u))
    return refuse(ctx, 2, "config alias takes a name and what it runs (quoted)",
                  cli(ctx) + " config alias zoom \"fov 30\"");
  const std::string& name = ctx.words[0];
  const std::string body = remove ? "" : ctx.words[1];
  if (name.find_first_of(" \t;$") != std::string::npos || name.empty() || !plain(name + body))
    return refuse(ctx, 2, "an alias's name is one word, and neither it nor its body holds a quote",
                  cli(ctx) + " config alias zoom \"fov 30\"");
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  if (!remove && (named(p, name) != nullptr || is_word_of(*p.console, name)))
    return refuse(ctx, 1, "'" + name + "' is a setting or a command of the game",
                  "take another name");
  const std::optional<std::string> asked = remove ? std::nullopt : std::optional(body);
  return change_line(
      ctx, p, [&](const std::string& t) { return con::cfg_makes_alias(t, name); },
      [&](const std::string& t) { return con::cfg_with_alias(t, name, asked); },
      "alias " + name + (remove ? " taken out" : " runs: " + body),
      remove ? "" : "type `alias " + name + " \"" + body + "\"` in its console");
}

int cmd_config_backups(Ctx& ctx) {
  try_places(ctx);  // a file changed by its path has a backup with no game there too
  std::vector<std::string> rows;
  std::string text;
  for (const Backup& b : backups(ctx)) {
    rows.push_back(json_obj({{"id", json_str(b.id)},
                             {"file", json_str(b.file.string())},
                             {"there_was_none", core::json_bool(b.none)},
                             {"backup", json_str(b.kept.string())}}));
    text += b.id + "  " + b.file.string() + (b.none ? "  (not there yet)" : "") + "\n";
  }
  return answer(
      ctx, json_obj({{"backups", json_arr(rows)}}), text,
      std::to_string(rows.size()) + (rows.size() == 1 ? " backup" : " backups, the newest first"),
      rows.empty() ? "" : cli(ctx) + " config restore <id> puts one back");
}

int cmd_config_restore(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "config restore takes a backup's id", cli(ctx) + " config backups");
  try_places(ctx);
  for (const Backup& b : backups(ctx)) {
    if (b.id != ctx.words[0]) continue;
    std::string text, backup;
    if (b.none) {
      if (const int rc = refuse_while_running(ctx, b.file, ""); rc != 0) return rc;
      std::error_code ec;
      std::string error;
      if (!keep_backup(ctx, b.file, backup, error))
        return refuse(ctx, 1, error + ", so nothing was changed", "check the folder's permissions");
      fs::remove(b.file, ec);
      if (ec)
        return refuse(ctx, 1, b.file.string() + " cannot be taken away", "check its permissions");
      return answer(ctx,
                    json_obj({{"file", json_str(b.file.string())}, {"backup", json_str(backup)}}),
                    b.file.string() + " is gone again, as it was at " + b.id,
                    "what it held until now is backup " + backup, "");
    }
    if (!read_text(b.kept, text))
      return refuse(ctx, 1, b.kept.string() + " cannot be read", cli(ctx) + " config backups");
    if (const int rc = write_config(ctx, b.file, text, "", backup); rc != 0) return rc;
    return answer(ctx,
                  json_obj({{"file", json_str(b.file.string())}, {"backup", json_str(backup)}}),
                  b.file.string() + " is again as it was at " + b.id,
                  backup.empty() ? "" : "what it held until now is backup " + backup, "");
  }
  return refuse(ctx, 1, "no backup is called '" + ctx.words[0] + "'", cli(ctx) + " config backups");
}

}  // namespace ge::gamecli
