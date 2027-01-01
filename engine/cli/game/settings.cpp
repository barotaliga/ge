// The game CLI's settings (commands.hpp): the player's config.cfg read and written as the game
// reads and writes it, every setting described by the game's catalog (console/catalog.hpp), and
// the dedicated server's settings worked out in layers by the server's own code.
//
// THE PLAYER'S CONFIG is read on a console of the CLI's own, with the game's settings registered
// on it (those the CLI links itself, `Spec::add_cvars`, then the catalog the game wrote), so a
// value is clamped and refused by tier exactly as the game would, and reached by the game's own
// spellings too (`Spec::add_game_layer`). A CHANGE EDITS ONE LINE (console/cfg_edit.hpp) and
// leaves every other byte alone: the CLI knows neither the game's default binds nor every tier, so
// a whole save from here would lose what it did not understand. autoexec.cfg is the player's own
// file, never written, and a setting it also sets is named, since it wins at the game's start.
// A game of a series (`Places::series`) reads the series' one config, then config.cfg with the
// game's own meanings, then the game's own config the player saved (`Places::own`): a change goes
// to the last of them that sets the setting, else to the first. What a game keeps in files of
// their own (`Places::first`) is read before all three and never written.
//
// ge:summary The game CLI's settings: config.cfg through the catalog, server.cfg by its layers
// ge:keywords gamecli settings settings-list settings-get settings-set settings-reset config-cfg
// ge:keywords autoexec catalog server-settings server-set server-cfg explain tier
// ge:keywords series-config one-config
// ge:skill agent-interface console
// ge:test tests/gamecli_settings_test.cpp
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <sstream>

#include "cli/game/commands.hpp"
#include "console/catalog.hpp"
#include "console/cfg.hpp"
#include "console/cfg_edit.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "core/replace_file.hpp"
#include "server/config.hpp"
#include "server/main.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

namespace {

bool read_text(const fs::path& p, std::string& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  std::ostringstream s;
  s << f.rdbuf();
  out = s.str();
  return true;
}

// The player's settings as the game would read them: the catalog's cvars, then the configs.
struct Player {
  std::unique_ptr<con::Console> console = std::make_unique<con::Console>(false);
  std::vector<con::CatalogEntry> catalog;
  bool have_catalog = false;
  fs::path dir;
  bool have_config = false;
  // The configs the game reads, in its order, the last to set a setting winning: those only
  // read (`Places::first`), the series' one (when there is one), config.cfg, the game's own.
  struct File {
    fs::path path;
    std::string text;
    bool there = false;
  };
  std::vector<File> files;
  size_t written = 0;  // the first of `files` a change may go to
};

bool load_player(Ctx& ctx, Player& p, bool run_config = true) {
  if (!need_places(ctx)) return false;
  p.dir = ctx.places.settings;
  p.console->set_sink([](std::string_view) {});
  if (ctx.spec.add_cvars != nullptr) ctx.spec.add_cvars(*p.console);
  std::string text, error;
  if (read_text(p.dir / con::kCatalogFile, text)) {
    if (!con::read_catalog(text, p.catalog, error)) {
      refuse(ctx, 1, (p.dir / con::kCatalogFile).string() + ": " + error,
             "start " + std::string(ctx.spec.title) + " once and quit it");
      return false;
    }
    con::add_catalog(p.console->cvars(), p.catalog);
    p.have_catalog = true;
  }
  if (ctx.spec.add_game_layer != nullptr) ctx.spec.add_game_layer(ctx, *p.console);
  p.console->set_search_path({p.dir});
  for (const std::string& f : ctx.places.first) p.files.push_back({f, {}});
  p.written = p.files.size();
  if (!ctx.places.series.empty()) p.files.push_back({ctx.places.series, {}});
  p.files.push_back({p.dir / con::kConfigFile, {}});
  if (!ctx.places.own.empty()) p.files.push_back({ctx.places.own, {}});
  for (Player::File& f : p.files) {
    f.there = read_text(f.path, f.text);
    if (f.path == p.dir / con::kConfigFile) p.have_config = f.there;
    if (!f.there || !run_config) continue;
    p.console->append(f.text, con::Source::local, con::Origin{f.path.string(), 1});
    for (int n = 0; n < con::kMaxFrames && p.console->pending(); ++n) p.console->run();
  }
  p.console->run();
  return true;
}

const char* tier_of(uint32_t flags) {
  if ((flags & con::kReadOnly) != 0) return "read-only";
  if ((flags & con::kServer) != 0) return "server";
  if ((flags & con::kCreated) != 0) return "unknown";
  return "player";
}

std::string bound_json(double v) {
  constexpr double kInf = std::numeric_limits<double>::infinity();
  return v == kInf || v == -kInf ? "null" : core::num::to_string(v);
}

std::string row_json(const con::Cvar& v) {
  const bool ranged = v.kind == con::CvarKind::number || v.kind == con::CvarKind::integer;
  return json_obj({{"name", json_str(v.name)},
                   {"value", json_str(v.value)},
                   {"default", json_str(v.fallback)},
                   {"changed", json_bool(!v.is_default())},
                   {"kind", json_str(con::kind_name(v.kind))},
                   {"min", ranged ? bound_json(v.min) : "null"},
                   {"max", ranged ? bound_json(v.max) : "null"},
                   {"tier", json_str(tier_of(v.flags))},
                   {"flags", json_str(con::flags_text(v.flags))},
                   {"help", json_str(v.help)}});
}

std::string range_words(const con::Cvar& v) {
  if (v.kind == con::CvarKind::boolean) return "0 or 1";
  if (v.kind == con::CvarKind::text) return "text";
  constexpr double kInf = std::numeric_limits<double>::infinity();
  const std::string lo = v.min == -kInf ? "any" : core::num::to_string(v.min);
  const std::string hi = v.max == kInf ? "any" : core::num::to_string(v.max);
  return lo + ".." + hi;
}

std::string row_text(const con::Cvar& v) {
  return v.name + " = \"" + v.value + "\"" +
         (v.is_default() && v.shipped_by.empty() ? "" : "  (" + con::default_text(v) + ")") +
         (v.help.empty() ? "" : "  " + v.help) + "\n";
}

// Whether autoexec.cfg sets `name` (it wins over config.cfg at the game's start).
bool autoexec_sets(const fs::path& dir, const std::string& name) {
  std::string text;
  if (!read_text(dir / con::kAutoexecFile, text)) return false;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream words(line);
    std::string a, b;
    words >> a >> b;
    if (a == name || ((a == "set" || a == "seta") && b == name)) return true;
  }
  return false;
}

std::string no_catalog_note(const Ctx& ctx) {
  return "no catalog in this settings folder, so names and ranges are not checked; start " +
         std::string(ctx.spec.title) + " once and quit it to write one";
}

// The cvar `name` sets: its own, or the one another name for it reaches; null for none, and for a
// spelling that sets several at once.
con::Cvar* named(Player& p, const std::string& name) {
  if (con::Cvar* v = p.console->cvars().find(name); v != nullptr) return v;
  const con::Synonym* syn = p.console->cvars().synonym(name);
  return syn != nullptr && syn->parts.empty() ? syn->target : nullptr;
}

// What `name` reads as, in its own values when it is another name for a setting.
std::string value_by(const Player& p, const std::string& name) {
  return p.console->cvars().value_of(name).value_or("");
}

// A number or an integer setting refuses a value that is not wholly a number: the console reads
// "abc" as 0 and clamps it into the range, which a command line must not do silently. Returns
// the refusal's exit code, or 0 when the value may be set.
int refuse_not_a_number(Ctx& ctx, const con::Cvar& v, const std::string& value,
                        const std::string& next) {
  if (v.kind != con::CvarKind::number && v.kind != con::CvarKind::integer) return 0;
  double x = 0;
  if (con::parse_number(value, x)) return 0;
  return refuse(ctx, 2, v.name + " takes a number, not '" + value + "'", next);
}

// The same for a switch that is no switch's value and for a word none of a setting's words are: the
// console reads the first as 0 and keeps the second, which then does nothing.
int refuse_not_a_value(Ctx& ctx, const con::Cvar& v, const std::string& value) {
  const std::string next = std::string(ctx.spec.cli) + " settings get " + v.name;
  if (v.kind == con::CvarKind::boolean) {
    const std::string t = con::lower(value);
    double x = 0;
    for (const char* word : {"true", "on", "yes", "false", "off", "no"})
      if (t == word) return 0;
    if (con::parse_number(value, x)) return 0;
    return refuse(ctx, 2, v.name + " takes 0 or 1, not '" + value + "'", next);
  }
  if (v.kind == con::CvarKind::text && value != v.fallback && value != v.game_default() &&
      !con::value_fits(v, value))
    return refuse(ctx, 2, v.name + " takes " + v.values + ", not '" + value + "'", next);
  return refuse_not_a_number(ctx, v, value, next);
}

// The cvar `name` for a change, or a refusal.
con::Cvar* settable(Ctx& ctx, Player& p, const std::string& name, int& rc) {
  con::Cvar* v = named(p, name);
  if (const con::Synonym* syn = p.console->cvars().synonym(name);
      v == nullptr && syn != nullptr && !syn->parts.empty()) {
    std::string each;
    for (const con::SynonymPart& part : syn->parts)
      each += (each.empty() ? "" : ", ") + part.target->name;
    rc = refuse(ctx, 1, name + " sets several settings at once: " + each,
                std::string(ctx.spec.cli) + " settings set " + syn->parts[0].target->name +
                    " <value>, then the others");
    return nullptr;
  }
  if (v == nullptr && p.have_catalog) {
    const std::string near = p.console->suggest(name);
    rc = refuse(ctx, 1,
                "no setting is called '" + name + "'" +
                    (near.empty() ? "" : "; the nearest is '" + near + "'"),
                std::string(ctx.spec.cli) + " settings list " + name.substr(0, 3) + " --json");
    return nullptr;
  }
  if (v != nullptr && (v->flags & con::kServer) != 0) {
    rc = refuse(ctx, 1, name + " is a server's setting, not the player's",
                std::string(ctx.spec.cli) + " server set " + name + " <value>");
    return nullptr;
  }
  if (v != nullptr && (v->flags & con::kReadOnly) != 0) {
    rc = refuse(ctx, 1, name + " is read-only: the game sets it",
                "leave it; " + std::string(ctx.spec.cli) + " settings get " + name + " says why");
    return nullptr;
  }
  return v;
}

// The change written: `name`'s line edited in the config that decides it, the others untouched
// (this file's header). `reset`: the line taken out, or the default written over a config that
// sets it and is read before.
int save_player(Ctx& ctx, Player& p, const std::string& name, const std::string& before,
                bool reset) {
  p.console->cvars().apply_latched();
  const con::Console& c = *p.console;
  // One each game keeps for itself is that game's line, in the game's own file where it has one.
  const con::Cvar* kept = c.cvars().find(name);
  const bool per_game = kept != nullptr && (kept->flags & con::kPerGame) != 0;
  const std::string& game = c.cvars().scope();
  const std::string line = per_game && !game.empty() ? game + ":" + name : name;
  size_t at = per_game && !ctx.places.own.empty() ? p.files.size() - 1 : p.written;
  for (size_t k = at; k < p.files.size(); ++k)
    if (con::cfg_sets(c, p.files[k].text, line)) at = k;
  // The value as the line's name takes it: the setting's own, but for a name no code registered.
  const con::Cvar* v = named(p, name);
  const std::optional<std::string> value = v != nullptr ? v->value : value_by(p, name);
  std::string text = con::cfg_with(c, p.files[at].text, line, reset ? std::nullopt : value);
  if (reset) {
    bool still = con::cfg_sets(c, text, line);
    for (size_t k = 0; k < at; ++k) still = still || con::cfg_sets(c, p.files[k].text, line);
    if (still) text = con::cfg_with(c, p.files[at].text, line, value);
  }
  const std::string file = p.files[at].path.string();
  std::error_code ec;
  fs::create_directories(p.files[at].path.parent_path(), ec);
  if (text != p.files[at].text && !core::replace_file(p.files[at].path, text))
    return refuse(ctx, 1, file + " cannot be written",
                  "check the folder's permissions, or pass --settings=<dir>");
  const std::string after = value_by(p, name);
  std::string next = autoexec_sets(p.dir, name)
                         ? "autoexec.cfg sets " + name + " too and wins at the start: edit it there"
                         : "";
  std::string note = p.have_catalog ? "" : no_catalog_note(ctx);
  if (!p.have_catalog && v != nullptr && (v->flags & con::kCreated) != 0) {
    const std::string near = p.console->suggest(name);
    if (!near.empty() && near != name)
      note = "'" + name + "' is no setting the CLI knows (the nearest is '" + near + "'); " + note;
  }
  return answer(ctx,
                json_obj({{"name", json_str(name)},
                          {"before", json_str(before)},
                          {"value", json_str(after)},
                          {"file", json_str(file)},
                          {"checked", json_bool(p.have_catalog)},
                          {"note", json_str(note)}}),
                name + ": \"" + before + "\" -> \"" + after + "\" in " + file +
                    (note.empty() ? "" : "\n" + note),
                "the game reads it at its next start (while it runs, type `" + name + " " + after +
                    "` in its console)",
                next);
}

}  // namespace

int cmd_settings_list(Ctx& ctx) {
  Player p;
  if (!load_player(ctx, p)) return 1;
  const std::string prefix = ctx.words.empty() ? "" : ctx.words[0];
  const std::string tier = ctx.flag("tier", "player");
  if (tier != "player" && tier != "server" && tier != "all")
    return refuse(ctx, 2, "--tier=" + tier + " is not player, server or all",
                  std::string(ctx.spec.cli) + " help settings list");
  const bool changed = ctx.has("changed");
  std::vector<std::string> rows;
  std::string text;
  int count = 0;
  for (const con::Cvar* v : p.console->cvars().sorted()) {
    if (!prefix.empty() && v->name.find(prefix) == std::string::npos) continue;
    const std::string t = tier_of(v->flags);
    if (tier == "player" && t != "player" && t != "unknown") continue;
    if (tier == "server" && t != "server") continue;
    if (changed && v->is_default()) continue;
    rows.push_back(row_json(*v));
    text += row_text(*v);
    count++;
  }
  const std::string note = p.have_catalog ? "" : no_catalog_note(ctx);
  return answer(
      ctx,
      json_obj({{"settings", json_arr(rows)},
                {"folder", json_str(p.dir.string())},
                {"config", json_bool(p.have_config)},
                {"checked", json_bool(p.have_catalog)},
                {"note", json_str(note)}}),
      text + (note.empty() ? "" : note + "\n"),
      std::to_string(count) + " settings" + (prefix.empty() ? "" : " matching '" + prefix + "'"),
      count == 0 && !prefix.empty()
          ? std::string(ctx.spec.cli) + " settings list --json lists every one"
          : "");
}

int cmd_settings_get(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "settings get takes one name",
                  std::string(ctx.spec.cli) + " settings get sensitivity");
  Player p;
  if (!load_player(ctx, p)) return 1;
  const con::Cvar* v = named(p, ctx.words[0]);
  if (v == nullptr) {
    const std::string near = p.console->suggest(ctx.words[0]);
    return refuse(ctx, 1,
                  "no setting is called '" + ctx.words[0] + "'" +
                      (near.empty() ? "" : "; the nearest is '" + near + "'") +
                      (p.have_catalog ? "" : " (" + no_catalog_note(ctx) + ")"),
                  std::string(ctx.spec.cli) + " settings list " + ctx.words[0].substr(0, 3));
  }
  const bool autoexec = autoexec_sets(p.dir, v->name);
  return answer(
      ctx, row_json(*v),
      row_text(*v) + "  " + tier_of(v->flags) + ", " + con::kind_name(v->kind) + " " +
          range_words(*v),
      "", autoexec ? "autoexec.cfg sets " + v->name + " too and wins at the game's start" : "");
}

int cmd_settings_set(Ctx& ctx) {
  if (ctx.words.size() != 2)
    return refuse(ctx, 2, "settings set takes a name and a value (quote a value with spaces)",
                  std::string(ctx.spec.cli) + " settings set name \"Big Ben\"");
  Player p;
  if (!load_player(ctx, p)) return 1;
  int rc = 0;
  con::Cvar* v = settable(ctx, p, ctx.words[0], rc);
  if (v == nullptr && rc != 0) return rc;
  if (ctx.words[1].find_first_of("\"\n\r") != std::string::npos)
    return refuse(ctx, 2, "a value may not hold a quote or a line break", "write it without one");
  // By another name with values of its own, the set itself refuses what the name does not take.
  if (v != nullptr && p.console->cvars().find(ctx.words[0]) == v) {
    rc = refuse_not_a_value(ctx, *v, ctx.words[1]);
    if (rc != 0) return rc;
  }
  const std::string before = value_by(p, ctx.words[0]);
  const con::SetResult r = p.console->cvars().set(ctx.words[0], ctx.words[1], con::Source::local,
                                                  v == nullptr, con::kArchive);
  if (r != con::SetResult::changed && r != con::SetResult::same && r != con::SetResult::latched)
    return refuse(
        ctx, 1, v != nullptr ? con::set_result_text(r, *v) : con::set_result_text(r, ctx.words[0]),
        std::string(ctx.spec.cli) + " settings get " + ctx.words[0]);
  return save_player(ctx, p, ctx.words[0], before, false);
}

int cmd_settings_reset(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "settings reset takes one name",
                  std::string(ctx.spec.cli) + " settings reset sensitivity");
  Player p;
  if (!load_player(ctx, p)) return 1;
  int rc = 0;
  con::Cvar* v = settable(ctx, p, ctx.words[0], rc);
  if (v == nullptr)
    return rc != 0 ? rc
                   : refuse(ctx, 1, "'" + ctx.words[0] + "' is not in the config",
                            std::string(ctx.spec.cli) + " settings list --changed");
  const std::string before = v->value;
  p.console->cvars().reset(*v, con::Source::local);
  return save_player(ctx, p, v->name, before, true);
}

namespace {

// The dedicated server's settings as its process works them out from the install.
struct ServerSide {
  std::unique_ptr<con::Console> console = std::make_unique<con::Console>(true);
  server::ServerConfig config;
  server::ServerCfg cfg;
};

bool load_server(Ctx& ctx, ServerSide& s) {
  const server::ServerGame* game = server_game(ctx);
  if (game == nullptr) {
    refuse(ctx, 1, std::string(ctx.spec.title) + " has no dedicated server",
           std::string(ctx.spec.cli) + " help");
    return false;
  }
  if (!need_places(ctx)) return false;
  s.console->set_sink([](std::string_view) {});
  std::string error;
  std::vector<std::string> args = {"--root=" + ctx.places.install};
  if (!ctx.places.keep.empty()) args.push_back("--keep=" + ctx.places.keep);
  if (!server::server_configure(*s.console, args, s.config, s.cfg, *game, error)) {
    refuse(ctx, 1, "the server's settings do not read: " + error,
           "fix the line it names, then " + std::string(ctx.spec.cli) + " server settings");
    return false;
  }
  return true;
}

// The server.cfg `server set` writes: the one read last.
fs::path server_cfg_path(const Ctx& ctx) {
  const Places& p = ctx.places;
  return fs::path(p.keep.empty() ? p.install : p.keep) / server_game(ctx)->base_dir /
         con::kServerFile;
}

}  // namespace

int cmd_server_settings(Ctx& ctx) {
  ServerSide s;
  if (!load_server(ctx, s)) return 1;
  const std::string prefix = ctx.words.empty() ? "" : ctx.words[0];
  std::vector<std::string> rows;
  std::string text;
  for (const con::Cvar* v : s.console->cvars().sorted()) {
    if ((v->flags & con::kServer) == 0) continue;
    if (!prefix.empty() && v->name.find(prefix) == std::string::npos) continue;
    const auto h = s.cfg.history.find(v->name);
    const std::string from = h == s.cfg.history.end() || h->second.empty()
                                 ? "default"
                                 : server::where_text(h->second.back());
    rows.push_back(json_obj({{"name", json_str(v->name)},
                             {"value", json_str(v->value)},
                             {"default", json_str(v->fallback)},
                             {"from", json_str(from)},
                             {"help", json_str(v->help)}}));
    text += v->name + " = \"" + v->value + "\"  " + from + "\n";
  }
  const std::string file = server_cfg_path(ctx).string();
  return answer(ctx,
                json_obj({{"settings", json_arr(rows)},
                          {"server_cfg", json_str(file)},
                          {"read", core::json_strs(s.cfg.read)}}),
                text, std::to_string(rows.size()) + " server settings; the base file is " + file,
                std::string(ctx.spec.cli) + " server set <name> <value> changes one");
}

int cmd_server_set(Ctx& ctx) {
  if (ctx.words.size() != 2)
    return refuse(ctx, 2, "server set takes a name and a value",
                  std::string(ctx.spec.cli) + " server set sv_hostname \"Friday frags\"");
  ServerSide s;
  if (!load_server(ctx, s)) return 1;
  const std::string& name = ctx.words[0];
  const std::string& value = ctx.words[1];
  con::Cvar* v = s.console->cvars().find(name);
  if (v == nullptr || (v->flags & con::kServer) == 0) {
    const std::string near = s.console->suggest(name);
    return refuse(ctx, 1,
                  "'" + name + "' is no server setting" +
                      (near.empty() ? "" : "; the nearest is '" + near + "'"),
                  std::string(ctx.spec.cli) + " server settings");
  }
  if (value.find_first_of("\"\n\r") != std::string::npos)
    return refuse(ctx, 2, "a value may not hold a quote or a line break", "write it without one");
  if (const int rc =
          refuse_not_a_number(ctx, *v, value, std::string(ctx.spec.cli) + " server settings");
      rc != 0)
    return rc;
  const std::string before = v->value;
  if (std::string word; !con::takes_word(*v, value, word)) {
    v->unlisted = value;
    return refuse(ctx, 1, con::unlisted_text(*v), std::string(ctx.spec.cli) + " server settings");
  }
  const con::SetResult r = s.console->cvars().set(*v, value, con::Source::code);
  if (r != con::SetResult::changed && r != con::SetResult::same && r != con::SetResult::latched)
    return refuse(ctx, 1, con::set_result_text(r, name),
                  std::string(ctx.spec.cli) + " server settings");
  // The line that sets it rewritten in place (`name value`, `set name value`), else one added.
  const fs::path file = server_cfg_path(ctx);
  std::string text;
  read_text(file, text);
  const std::string line = name + " \"" + v->value + "\"";
  std::istringstream in(text);
  std::string out, l;
  bool done = false;
  while (std::getline(in, l)) {
    std::istringstream words(l);
    std::string a, b;
    words >> a >> b;
    if (a == name || ((a == "set" || a == "seta") && b == name)) {
      if (!done) out += line + "\n";
      done = true;
      continue;
    }
    out += l + "\n";
  }
  if (!done) out += line + "\n";
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  if (!core::replace_file(file, out))
    return refuse(ctx, 1, file.string() + " cannot be written", "check the folder's permissions");
  return answer(ctx,
                json_obj({{"name", json_str(name)},
                          {"before", json_str(before)},
                          {"value", json_str(v->value)},
                          {"file", json_str(file.string())}}),
                name + ": \"" + before + "\" -> \"" + v->value + "\" in " + file.string(),
                "a dedicated server reads it when it starts",
                std::string(ctx.spec.cli) +
                    " host stop <port>, then host --dedicated, restarts one "
                    "this CLI runs");
}

namespace {

// Cfgs checked against `console`'s settings: each finding a line, exit 1 when there is one.
int check_files(Ctx& ctx, const con::Console& console, const std::vector<fs::path>& files,
                const std::string& again) {
  std::vector<std::string> rows, names;
  std::string lines, all;
  for (const fs::path& file : files) {
    std::string text;
    if (!read_text(file, text))
      return refuse(ctx, 1, "no cfg file at " + file.string(), "check the path");
    names.push_back(json_str(file.string()));
    all += (all.empty() ? "" : ", ") + file.string();
    for (const con::CfgFinding& f : con::check_cfg(console, text)) {
      rows.push_back(json_obj({{"file", json_str(file.string())},
                               {"line", std::to_string(f.line)},
                               {"what", json_str(f.what)},
                               {"next", json_str(f.next)}}));
      lines += file.string() + ":" + std::to_string(f.line) + ": " + f.what + " (" + f.next + ")\n";
    }
  }
  const int rc =
      answer(ctx, json_obj({{"files", json_arr(names)}, {"findings", json_arr(rows)}}), lines,
             rows.empty() ? all + (files.size() == 1 ? " sets" : " set") +
                                " only settings this game has, each to one of its values"
                          : std::to_string(rows.size()) + " findings in " + all,
             rows.empty() ? "" : "fix each line, then " + again);
  return rows.empty() ? rc : 1;
}

// A cfg written back tidy (--comments, --pretty; --defaults adds every setting of `flags` the file
// leaves alone), printed or with --write in place.
int format_file(Ctx& ctx, const con::Console& console, const fs::path& file, uint32_t flags) {
  std::string text;
  if (!read_text(file, text))
    return refuse(ctx, 1, "no cfg file at " + file.string(), "check the path");
  if (ctx.has("defaults") && !ctx.has("pretty"))
    return refuse(ctx, 2, "--defaults writes every setting into a pretty cfg's sections",
                  "add --pretty");
  const std::string tidy = con::format_cfg(console, text,
                                           {.comments = ctx.has("comments"),
                                            .pretty = ctx.has("pretty"),
                                            .defaults = ctx.has("defaults") ? flags : 0u});
  if (ctx.has("write") && tidy != text) {
    if (!core::replace_file(file, tidy))
      return refuse(ctx, 1, file.string() + " cannot be written", "check the folder's permissions");
  }
  return answer(ctx,
                json_obj({{"file", json_str(file.string())},
                          {"changed", json_bool(tidy != text)},
                          {"written", json_bool(ctx.has("write") && tidy != text)},
                          {"text", json_str(tidy)}}),
                ctx.has("write") ? "" : tidy,
                tidy == text ? file.string() + " is already tidy"
                             : (ctx.has("write") ? file.string() + " rewritten tidy"
                                                 : file.string() + " tidied (not written)"),
                tidy != text && !ctx.has("write") ? "--write rewrites the file in place" : "");
}

}  // namespace

int cmd_settings_check(Ctx& ctx) {
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  std::vector<fs::path> files;
  if (!ctx.words.empty()) files.emplace_back(ctx.words[0]);
  for (const Player::File& f : p.files)
    if (ctx.words.empty() && f.there) files.push_back(f.path);
  if (files.empty()) files.push_back(p.files[p.written].path);  // none yet: refused by its path
  return check_files(ctx, *p.console, files, std::string(ctx.spec.cli) + " settings check");
}

int cmd_settings_format(Ctx& ctx) {
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  const fs::path file = ctx.words.empty() ? p.dir / con::kConfigFile : fs::path(ctx.words[0]);
  return format_file(ctx, *p.console, file, con::kArchive);
}

// A classic config read through the game's spellings and written in our names (cfg_tidy.hpp's
// `ours`), printed, or saved with --write=<file> (never over the file it read).
int cmd_settings_import(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "settings import takes the config to import",
                  std::string(ctx.spec.cli) + " settings import autoexec.cfg");
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  const fs::path file = ctx.words[0];
  std::string text;
  if (!read_text(file, text))
    return refuse(ctx, 1, "no cfg file at " + file.string(), "check the path");
  std::vector<std::string> renamed;
  const std::string ours = con::format_cfg(*p.console, text, {.ours = true, .renamed = &renamed});
  const std::string out = ctx.has("write") ? ctx.flag("write") : std::string();
  if (!out.empty()) {
    std::error_code ec;
    if (fs::equivalent(file, out, ec))
      return refuse(ctx, 2, "--write names the file being imported",
                    "name a new file, then exec it from autoexec.cfg");
    if (!core::replace_file(out, ours))
      return refuse(ctx, 1, out + " cannot be written", "check the folder's permissions");
  }
  std::vector<std::string> rows;
  std::string lines;
  for (const std::string& r : renamed) {
    rows.push_back(json_str(r));
    lines += r + "\n";
  }
  return answer(ctx,
                json_obj({{"file", json_str(file.string())},
                          {"renamed", json_arr(rows)},
                          {"written", out.empty() ? "null" : json_str(out)},
                          {"text", json_str(ours)}}),
                out.empty() ? ours : lines,
                std::to_string(renamed.size()) + " settings written in our names" +
                    (out.empty() ? "" : " to " + out),
                out.empty() ? "--write=<file> saves it" : "");
}

int cmd_server_check(Ctx& ctx) {
  ServerSide s;
  if (!load_server(ctx, s)) return 1;
  std::vector<fs::path> files;
  if (!ctx.words.empty()) {
    files = {fs::path(ctx.words[0])};
  } else {
    files = {server_cfg_path(ctx)};
    // The one in the install is read too, before it; either may be missing.
    const fs::path beside =
        fs::path(ctx.places.install) / server_game(ctx)->base_dir / con::kServerFile;
    if (beside != files[0] && fs::exists(beside)) {
      if (!fs::exists(files[0])) files.clear();
      files.insert(files.begin(), beside);
    }
  }
  return check_files(ctx, *s.console, files, std::string(ctx.spec.cli) + " server check");
}

int cmd_server_format(Ctx& ctx) {
  ServerSide s;
  if (!load_server(ctx, s)) return 1;
  const fs::path file = ctx.words.empty() ? server_cfg_path(ctx) : fs::path(ctx.words[0]);
  return format_file(ctx, *s.console, file, con::kServer);
}

}  // namespace ge::gamecli
