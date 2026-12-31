// A classic game's own config over the series' one (game_configs.hpp): its file, the automatic
// save's part, the defaults put back, and the commands.
//
// ge:summary A classic game's own config: its file, its save, cfg_save_game and the resets
// ge:keywords game-config cfg_save_game cfg_load_game cfg_reset_game put_back_defaults
// ge:skill classic console
// ge:test tests/classic_game_configs_test.cpp
#include "shooters_edge/classic/game_configs.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "console/cfg.hpp"
#include "console/cfg_tidy.hpp"
#include "console/trace.hpp"

namespace ge::classic {
namespace con = ge::console;

namespace {

// The file the command names: the game's own config without a name, `<name>.cfg` with one.
std::string named_or_own(const con::Console& c, const con::Args& a) {
  return a.size() > 1 ? con::cfg_file_name(a[1]) : game_config_name(c);
}

std::filesystem::path first_dir(const con::Console& c) {
  return c.search_path().empty() ? std::filesystem::path(".") : c.search_path()[0];
}

// What the series' config may say (game_configs.hpp § the file): every setting and key that has
// been the player's since the configs ran.
struct Moved {
  std::set<std::string> settings;
  std::set<std::pair<con::BindMode, std::string>> keys;
};

Moved& moved(con::Console& c) {
  std::shared_ptr<void>& slot = c.named_block("game-config-moved");
  if (!slot) slot = std::make_shared<Moved>();
  return *static_cast<Moved*>(slot.get());
}

// A setting just put back is nobody's choice: the next game's own default reaches it.
void nobodys(con::Cvar& v) {
  if (v.is_default()) v.explicit_set = false;
}

bool at_a_default(const con::Cvar& v) { return v.is_default() || v.value == v.fallback; }

// The game's own config as text: what the player changed, and each setting and key they moved and
// put back, said too, or the series' value would stand in this game at the next start.
std::string game_config_text(con::Console& c) {
  note_series_config(c);
  Moved& m = moved(c);
  // Said as the player's for this text alone: the series' config leaves a default out.
  struct Was {
    con::Cvar* v;
    bool explicit_set, default_chosen;
    std::optional<std::string> said;
  };
  std::vector<Was> was;
  for (const std::string& name : m.settings) {
    con::Cvar* v = c.cvars().find(name);
    if (v == nullptr || !at_a_default(*v) || v->scoped.contains(c.cvars().scope())) continue;
    was.push_back({v, v->explicit_set, v->default_chosen, v->said});
    v->explicit_set = v->default_chosen = true;
    v->said = v->value;
  }
  // What each game keeps for itself (console/cvar.hpp § PER GAME): this game's alone.
  std::string text = c.save_text({.per_game = con::SavePerGame::own, .program_wide = false});
  for (Was& w : was) {
    w.v->explicit_set = w.explicit_set;
    w.v->default_chosen = w.default_chosen;
    w.v->said = std::move(w.said);
  }
  std::set<std::pair<con::BindMode, std::string>> changed;
  for (const con::BindChange& b : c.binds().changes()) changed.emplace(b.mode, b.key);
  for (const auto& [mode, key] : m.keys) {
    if (changed.contains({mode, key})) continue;  // in the text already
    const std::string& command = c.binds().get(mode, key);
    text += command.empty() ? "unbind " : "bind ";
    if (mode != con::BindMode::game) text.append("-").append(con::mode_name(mode)).append(" ");
    text.append("\"").append(key).append("\"");
    if (!command.empty()) text.append(" \"").append(command).append("\"");
    text += "\n";
  }
  return con::saved_pretty(c, text);
}

// How many are running the configs of a start or a game now (ConfigsRunning).
std::shared_ptr<int> configs_running(con::Console& c) {
  std::shared_ptr<void>& slot = c.named_block("configs-running");
  if (!slot) slot = std::make_shared<int>(0);
  return std::static_pointer_cast<int>(slot);
}

// Whether a line of a file asked for this reset, which is then done here as far as a file may
// (game_configs.hpp § A reset a file asks for): the reset asked for by the player is the caller's.
bool reset_by_a_file(con::Console& c, const con::Args& a, const GameConfigHost& host) {
  const std::string& file = a.where.file;
  if (file.empty() || file == con::kTypedLine || file == con::kCommandLine) return false;
  if (*configs_running(c) > 0 || a.size() > 1) {
    c.print("Left out " + a[0] + " in " + file + ": your settings stay. Type " + a[0] +
            " here to reset them.");
    return true;
  }
  put_back_defaults(c, host.keeps);
  c.print(file + " put the settings and keys back to default. No config of yours was deleted.");
  return true;
}

}  // namespace

ConfigsRunning::ConfigsRunning(con::Console& con) : held_(configs_running(con)) { ++*held_; }
ConfigsRunning::~ConfigsRunning() { --*held_; }

std::string game_config_name(const con::Console& con) {
  return game_config_name(con.cvars().scope());
}

std::string game_config_name(const std::string& scope) {
  return "config." + (scope.empty() ? std::string("game") : scope) + ".cfg";
}

bool has_game_config(const con::Console& con) {
  std::error_code ec;
  return std::filesystem::is_regular_file(first_dir(con) / game_config_name(con), ec);
}

bool run_game_config(con::Console& con) {
  if (!has_game_config(con)) return false;
  con.cvars().set_reading_own_config(true);  // its plain names are this game's
  const bool ran = con::load_named(con, "", game_config_name(con));
  for (int f = 0; f < con::kMaxFrames && con.pending(); ++f) con.run();
  return ran;
}

void note_series_config(con::Console& con) {
  Moved& m = moved(con);
  for (const con::Cvar* v : con.cvars().sorted())
    if ((v->flags & (con::kArchive | con::kReadOnly)) == con::kArchive &&
        (v->default_chosen || !v->is_default() || v->value != v->fallback))
      m.settings.insert(v->name);
  for (const con::BindChange& b : con.binds().changes()) m.keys.emplace(b.mode, b.key);
}

bool save_game_config(con::Console& con, bool make) {
  if (!make && !has_game_config(con)) {
    note_series_config(con);  // the series' config is about to say these
    return false;
  }
  if (!con.write_file(game_config_name(con), game_config_text(con)))
    con.error("couldn't save this game's settings in " + game_config_name(con),
              "check the game's settings folder can be written to");
  return true;
}

int put_back_defaults(con::Console& con, const std::function<bool(std::string_view)>& keeps) {
  int put_back = 0;
  for (con::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & con::kArchive) == 0 || (v->flags & con::kReadOnly) != 0) continue;
    if ((v->flags & con::kProgramWide) != 0) continue;  // the program's, whatever game loads
    if (v->name == "game" || (keeps && keeps(v->name))) continue;
    const bool there = v->is_default();  // the player's word on it is taken back all the same
    const con::SetResult r = con.cvars().reset(*v, con::Source::local);
    nobodys(*v);
    if (there) continue;
    if (r == con::SetResult::changed || r == con::SetResult::latched) ++put_back;
  }
  con.binds().restore_defaults();
  moved(con) = {};
  return put_back;
}

void register_game_config(con::Console& con) {
  const std::string name = game_config_name(con);
  const std::vector<std::string>& layers = con.config_layers();
  if (std::find(layers.begin(), layers.end(), name) == layers.end()) con.add_config_layer(name);
}

void add_game_config_commands(con::Console& con, const GameConfigHost& host) {
  con.add_command(
      "cfg_save_game",
      "cfg_save_game [<name>]: Saves what you changed from the defaults (settings, aliases and key "
      "binds) as this game's own config, config.<game>.cfg in the game's settings folder. It is "
      "read after your config for every game, so it wins in this game alone, and it is kept up "
      "to date when the game saves on its own. With a name, saves <name>.cfg in the same folder "
      "instead (.cfg may be left off), which changes only when you save it again.",
      [](con::Console& c, const con::Args& a) {
        const std::string file = named_or_own(c, a);
        // The engine's checks and words, then the text with what was put back to a default.
        if (con::save_named(c, "", file)) c.write_file(file, game_config_text(c));
      });
  con.set_command_related("cfg_save_game", "cfg_load_game cfg_reset_game cfg_save");
  con.add_command(
      "cfg_load_game",
      "cfg_load_game [<name>]: Runs this game's own config, config.<game>.cfg, or the one you "
      "saved with cfg_save_game <name> (.cfg may be left off).",
      [](con::Console& c, const con::Args& a) {
        const std::string file = named_or_own(c, a);
        if (!con::load_named(c, "", file)) c.print("This game has no " + file + " to load.");
      });
  con.set_command_related("cfg_load_game", "cfg_save_game cfg_load");
  con.add_command(
      "cfg_reset_game",
      "cfg_reset_game [<name>]: Puts this game's settings and keys back to their defaults and "
      "keeps your games: the ones added on SELECT GAME, their folders and the game you play. When "
      "this game has its own config (cfg_save_game), your other games keep their settings; "
      "otherwise the settings they share go back too. cfg_reset resets everything, games too. With "
      "a name, deletes that saved config (cfg_save_game <name>) instead.",
      [&host](con::Console& c, const con::Args& a) {
        if (reset_by_a_file(c, a, host)) return;
        if (a.size() > 1) {
          const std::string file = named_or_own(c, a);
          std::error_code ec;
          const bool was = std::filesystem::remove(first_dir(c) / file, ec);
          c.print(ec    ? "Couldn't delete " + file + "."
                  : was ? "Deleted " + file + "."
                        : "There is no " + file + ".");
          return;
        }
        // Its own config stays and says the defaults over what the series' config has, so the
        // other games keep theirs.
        note_series_config(c);
        Moved over = has_game_config(c) ? moved(c) : Moved{};
        const int put_back = put_back_defaults(c, host.keeps);
        moved(c) = std::move(over);
        if (host.save) host.save(c);  // the configs read at the next start say so too
        c.print(std::to_string(put_back) + (put_back == 1 ? " setting" : " settings") +
                " and every key put back to default. Your games and their folders are kept.");
      });
  con.set_command_related("cfg_reset_game", "cfg_save_game cfg_reset");
  // `cfg_reset` is everything: every setting and key, every config (the loaded game's own too) and
  // the games added (their settings are settings like any), so the next start is a first run.
  if (const auto it = con.commands().find("cfg_reset"); it != con.commands().end()) {
    con::CommandFn reset = it->second.fn;
    con.add_command(
        "cfg_reset",
        "cfg_reset: Puts every setting and every key back to its default and deletes your "
        "configs, every game's own config too, and forgets the games you added: the next start "
        "is like the first. Your aliases stay. cfg_reset_game resets this game alone and keeps "
        "your games. In a config file it puts the settings and keys back and deletes nothing.",
        [reset, &host](con::Console& c, const con::Args& a) {
          if (reset_by_a_file(c, a, host)) return;
          con::Args all = a;
          all.words.resize(1);
          all.words.emplace_back("all");
          reset(c, all);
          for (con::Cvar* v : c.cvars().sorted()) nobodys(*v);
          moved(c) = {};
        });
    con.set_command_related("cfg_reset", "cfg_reset_game resetall cfg_save cfg_load reset");
  }
}

}  // namespace ge::classic
