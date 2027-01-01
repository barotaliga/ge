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
// file, never written, and a setting it also sets is named, since in most games it is read later.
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
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <sstream>

#include "cli/game/commands.hpp"
#include "cli/game/player_config.hpp"
#include "cli/game/sides.hpp"
#include "console/catalog.hpp"
#include "console/cfg.hpp"
#include "console/cfg_edit.hpp"
#include "console/cfg_lines.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "core/replace_file.hpp"
#include "server/config.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

namespace {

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
                   {"value", json_str(shown(v.name, v.value))},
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
  return v.name + " = \"" + shown(v.name, v.value) + "\"" +
         (v.is_default() && v.shipped_by.empty() ? "" : "  (" + con::default_text(v) + ")") +
         (v.help.empty() ? "" : "  " + v.help) + "\n";
}

// Whether autoexec.cfg sets `name` (most games read it after config.cfg).
bool autoexec_sets(const Ctx& ctx, const fs::path& dir, const std::string& name) {
  std::string text;
  if (ctx.side != Side::client || !read_text(dir / con::kAutoexecFile, text)) return false;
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

// What `name` reads as, in its own values when it is another name for a setting.
std::string value_by(const Player& p, const std::string& name) {
  return p.console->cvars().value_of(name).value_or("");
}

// A value the setting does not take, refused; 0 when it may be set.
int refuse_not_a_value(Ctx& ctx, const con::Cvar& v, const std::string& value) {
  const std::string fault = value_fault(v, value);
  if (fault.empty()) return 0;
  return refuse(ctx, 2, fault, std::string(ctx.spec.cli) + " settings get " + v.name);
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
                std::string(ctx.spec.cli) + " settings list " + name.substr(0, 3) + side_flag(ctx) +
                    " --json");
    return nullptr;
  }
  if (v != nullptr && ctx.side == Side::server && (v->flags & con::kServer) == 0) {
    rc = refuse(ctx, 1, "'" + name + "' is no server setting",
                std::string(ctx.spec.cli) + " settings search " + name + " --side=server");
    return nullptr;
  }
  if (v != nullptr && ctx.side == Side::client && (v->flags & con::kServer) != 0) {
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

// The one game's own lines of `v` that a change for every game took out of a config, told: they
// would have stood over the new value.
std::string taken_out(const con::Cvars& all, const con::Cvar* v, const std::string& before,
                      const std::string& after) {
  if (v == nullptr || before == after) return {};
  const auto own = [&](const con::CfgLine& l) {
    return l.name.kind == con::CfgKind::setting && !l.name.game.empty() && l.shared.empty() &&
           all.find(l.name.name) == v;
  };
  std::vector<std::string> left;
  for (const con::CfgLine& l : con::cfg_lines(after))
    if (own(l)) left.push_back(con::cfg_name_text(l.name));
  std::string out;
  for (const con::CfgLine& l : con::cfg_lines(before)) {
    if (!own(l)) continue;
    const std::string name = con::cfg_name_text(l.name);
    if (const auto at = std::find(left.begin(), left.end(), name); at != left.end()) {
      left.erase(at);
      continue;
    }
    out.append(out.empty() ? "taken out, as it would win for that game: line " : ", line ")
        .append(std::to_string(l.line))
        .append(", ")
        .append(name)
        .append(" \"")
        .append(shown(v->name, l.value))
        .append("\"");
  }
  return out;
}

// One setting changed: by the name it was asked for, with the value it had.
struct Change {
  std::string name, before;
};

// Each change's line edited in the config that decides it, the others untouched (this file's
// header), and each config written once. `reset`: the line taken out, or the default written over a
// config that sets it and is read before.
int save_player(Ctx& ctx, Player& p, const std::vector<Change>& changes, bool reset) {
  p.console->cvars().apply_latched();
  const con::Console& c = *p.console;
  const std::string& game = c.cvars().scope();
  // `--file`: that config instead, whatever the others say.
  const bool one_file = ctx.has("file"), one_game = ctx.has("one-game");
  if (one_file) {
    Player::File f;
    f.path = config_to_write(ctx, p, ctx.flag("file"));
    if (f.path.empty())
      return refuse(ctx, 2, "--file=" + ctx.flag("file") + " leads out of the configs' folder",
                    "name a config (--file=duel), or give its whole path");
    f.there = read_text(f.path, f.text);
    p.files = {std::move(f)};
  }
  std::vector<std::string> was;
  was.reserve(p.files.size());
  for (const Player::File& f : p.files) was.push_back(f.text);
  std::vector<std::string> rows(changes.size()), lines(changes.size());
  std::vector<size_t> where(changes.size());
  std::string said, next, note = p.have_catalog ? "" : no_catalog_note(ctx), typed, first_before,
                          first_after, first_gone;
  bool secret = false, shared = false;
  for (size_t n = 0; n < changes.size(); ++n) {
    const std::string& name = changes[n].name;
    // One each game keeps for itself is that game's line, in the game's own file where it has one.
    const con::Cvar* v = named(p, name);
    const con::Cvar* kept = c.cvars().find(name);
    const bool of_game =
        !game.empty() && (one_game || (kept != nullptr && (kept->flags & con::kPerGame) != 0));
    shared = shared || !of_game;
    const std::string line =
        of_game ? game + ":" + (one_game && v != nullptr ? v->name : name) : name;
    size_t at = of_game && !ctx.places.own.empty() ? p.files.size() - 1 : p.written;
    for (size_t k = at; k < p.files.size(); ++k)
      if (con::cfg_sets(c, p.files[k].text, line)) at = k;
    if (one_file) at = 0;
    // The value as the line's name takes it: the setting's own, but for a name no code registered.
    const std::optional<std::string> value = v != nullptr ? v->value : value_by(p, name);
    std::string text = con::cfg_with(c, p.files[at].text, line, reset ? std::nullopt : value);
    if (reset && !one_game) {
      bool still = con::cfg_sets(c, text, line);
      for (size_t k = 0; k < at; ++k) still = still || con::cfg_sets(c, p.files[k].text, line);
      if (still) text = con::cfg_with(c, p.files[at].text, line, value);
    }
    const std::string gone =
        of_game ? std::string() : taken_out(c.cvars(), v, p.files[at].text, text);
    p.files[at].text = std::move(text);
    where[n] = at;
    secret = secret || secret_name(name) || (v != nullptr && secret_name(v->name));
    const std::string key = v != nullptr && secret_name(v->name) ? v->name : name;
    const std::string before = shown(key, changes[n].before), after = shown(key, value_by(p, name));
    if (n == 0) first_before = before;
    if (n == 0) first_after = after;
    // The line as written, for a change of one game's own value.
    if (of_game) {
      lines[n] = line;
      if (!reset) lines[n].append(" \"").append(after).append("\"");
    }
    if (n == 0) typed = (one_game ? line : name) + " " + (secret ? "<value>" : value.value_or(""));
    if (!p.have_catalog && v != nullptr && (v->flags & con::kCreated) != 0) {
      const std::string near = p.console->suggest(name);
      if (!near.empty() && near != name) {
        std::string what = "'";
        what.append(name).append("' is no setting the CLI knows (the nearest is '").append(near);
        note = what.append("'); ").append(note);
      }
    }
    const std::string file = p.files[at].path.string();
    if (n != 0) said += '\n';
    said += name;
    if (of_game)
      said.append(" for ").append(ctx.places.game.empty() ? game : ctx.places.game).append(" only");
    if (one_file && reset)
      said.append(" taken out of ");
    else if (one_file)
      said.append(" \"").append(after).append("\" in ");
    else
      said.append(": \"").append(before).append("\" -> \"").append(after).append("\" in ");
    said += file;
    if (of_game) said.append(reset ? ", the line " : ", as ").append(lines[n]);
    if (!gone.empty()) said.append("\n").append(gone);
    rows[n] = json_obj({{"name", json_str(name)},
                        {"before", one_file ? "null" : json_str(before)},
                        {"value", json_str(after)},
                        {"game", json_str(of_game ? game : "")},
                        {"line", json_str(lines[n])},
                        {"taken_out", json_str(gone)},
                        {"file", json_str(file)}});
    if (n == 0) first_gone = gone;
    if (next.empty() && !one_file && autoexec_sets(ctx, p.dir, name))
      next.append("autoexec.cfg sets ")
          .append(name)
          .append(" too; if `settings trace ")
          .append(name)
          .append("` shows that it wins, change it there (--file=autoexec)");
  }
  std::string backup;
  for (size_t k = 0; k < p.files.size(); ++k) {
    if (p.files[k].text == was[k]) continue;
    std::string id;
    if (const int rc = write_config(ctx, p.files[k].path, p.files[k].text,
                                    "type `" + typed + "` in its console", id, secret);
        rc != 0)
      return rc;
    if (!id.empty()) backup = id;
  }
  const std::string& first = changes[0].name;
  if (next.empty())
    next = std::string(ctx.spec.cli) + " settings trace " + first + side_flag(ctx) +
           " shows what " + side_reader(ctx) + " ends up with";
  // Every game on one config: an agent asked about one of them must know.
  if (shared && one_file && ctx.side == Side::client && !game.empty())
    note += std::string(note.empty() ? "" : "; ") +
            "every game that loads this config gets it; --one-game writes it for the one game only";
  if (shared && !one_file && ctx.side == Side::client && !game.empty())
    note += std::string(note.empty() ? "" : "; ") +
            "every game here reads this config; --one-game changes it for the one game only";
  return answer(ctx,
                json_obj({{"name", json_str(first)},
                          {"before", one_file ? "null" : json_str(first_before)},
                          {"value", json_str(first_after)},
                          {"line", json_str(lines[0])},
                          {"taken_out", json_str(first_gone)},
                          {"settings", rows.size() > 1 ? json_arr(rows) : "null"},
                          {"file", json_str(p.files[where[0]].path.string())},
                          {"backup", json_str(backup)},
                          {"checked", json_bool(p.have_catalog)},
                          {"note", json_str(note)}}),
                said + (note.empty() ? "" : "\n" + note),
                one_file && ctx.side == Side::client ? "the game reads it when it runs this config"
                                                     : side_takes(ctx, reset ? "" : typed),
                next);
}

}  // namespace

namespace {

// `settings list` of a side that keeps no config, or of every side: what there is, at no value.
int list_found(Ctx& ctx) {
  std::vector<Setting> all;
  std::string note, text;
  if (!gather(ctx, all, note)) return 1;
  const std::string part = ctx.words.empty() ? "" : ctx.words[0];
  std::vector<std::string> rows;
  for (const Setting& x : all) {
    if (!on_side(x, ctx.side) || x.name.find(part) == std::string::npos) continue;
    rows.push_back(found_json(ctx, x));
    text += found_text(ctx, x);
  }
  return answer(ctx, json_obj({{"settings", json_arr(rows)}, {"note", json_str(note)}}),
                text + (note.empty() ? "" : "(" + note + ")\n"),
                std::to_string(rows.size()) + " settings", "");
}

}  // namespace

int cmd_settings_list(Ctx& ctx) {
  if (ctx.side != Side::client && ctx.side != Side::server && ctx.side != Side::hub)
    return list_found(ctx);
  Player p;
  if (!load_player(ctx, p)) return 1;
  const std::string prefix = ctx.words.empty() ? "" : ctx.words[0];
  const bool changed = ctx.has("changed");
  std::vector<std::string> rows;
  std::string text;
  int count = 0;
  for (const con::Cvar* v : p.console->cvars().sorted()) {
    if (!prefix.empty() && v->name.find(prefix) == std::string::npos) continue;
    const bool server = (v->flags & con::kServer) != 0;
    if (ctx.side == Side::client && (server || (v->flags & con::kReadOnly) != 0)) continue;
    if (ctx.side == Side::server && !server) continue;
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
      count == 0 && !prefix.empty() ? std::string(ctx.spec.cli) + " settings search " + prefix +
                                          side_flag(ctx) + " looks in what each one does too"
                                    : "");
}

int cmd_settings_get(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "settings get takes one name",
                  std::string(ctx.spec.cli) + " settings get sensitivity");
  Player p;
  if (!load_player(ctx, p)) return 1;
  const con::Cvar* v = named(p, ctx.words[0]);
  if (v == nullptr)
    return refuse_unknown(ctx, ctx.words[0], p.console->suggest(ctx.words[0]), p.have_catalog);
  const bool autoexec = autoexec_sets(ctx, p.dir, v->name);
  return answer(
      ctx, row_json(*v),
      row_text(*v) + "  " + tier_of(v->flags) + ", " + con::kind_name(v->kind) + " " +
          range_words(*v),
      "", autoexec ? "autoexec.cfg sets " + v->name + " too, and most games read it later" : "");
}

namespace {

// `--one-game` needs a game to be for; 0 when it may go on.
int refuse_one_game(Ctx& ctx, const Player& p) {
  if (!ctx.has("one-game") || !p.console->cvars().scope().empty()) return 0;
  return refuse(ctx, 2, "--one-game is for a player's setting where several games share a config",
                "leave it out");
}

}  // namespace

int cmd_settings_set(Ctx& ctx) {
  const std::string cli(ctx.spec.cli);
  if (ctx.words.size() < 2 || ctx.words.size() % 2 != 0)
    return refuse(ctx, 2,
                  ctx.command +
                      " takes a name and a value, or several pairs of them (quote a value "
                      "with spaces)",
                  cli + " settings set name \"Big Ben\"");
  Player p;
  if (!load_player(ctx, p)) return 1;
  if (const int rc = refuse_one_game(ctx, p); rc != 0) return rc;
  std::vector<Change> changes;
  for (size_t k = 0; k < ctx.words.size(); k += 2) {
    const std::string &name = ctx.words[k], &value = ctx.words[k + 1];
    int rc = 0;
    con::Cvar* v = settable(ctx, p, name, rc);
    if (v == nullptr && rc != 0) return rc;
    // A value left unquoted reads as pairs: a name nobody knows is not made up from one.
    if (v == nullptr && ctx.words.size() > 2)
      return refuse(ctx, 1, "no setting is called '" + name + "'",
                    "quote a value with spaces, or set '" + name + "' alone");
    if (value.find_first_of("\"\n\r") != std::string::npos)
      return refuse(ctx, 2, "a value may not hold a quote or a line break", "write it without one");
    // By another name with values of its own, the set itself refuses what the name does not take.
    if (v != nullptr && p.console->cvars().find(name) == v) {
      rc = refuse_not_a_value(ctx, *v, value);
      if (rc != 0) return rc;
    }
    changes.push_back({name, value_by(p, name)});
    con::Cvars& all = p.console->cvars();
    const con::SetResult r =
        ctx.has("one-game") && v != nullptr
            ? all.set_scoped(all.scope(), v->name, value, con::Source::local)
            : all.set(name, value, con::Source::local, v == nullptr, con::kArchive);
    if (r != con::SetResult::changed && r != con::SetResult::same && r != con::SetResult::latched)
      return refuse(ctx, 1,
                    v != nullptr ? con::set_result_text(r, *v) : con::set_result_text(r, name),
                    std::string(cli).append(" settings get ").append(name));
  }
  return save_player(ctx, p, changes, false);
}

int cmd_settings_reset(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "settings reset takes one name",
                  std::string(ctx.spec.cli) + " settings reset sensitivity");
  Player p;
  if (!load_player(ctx, p)) return 1;
  int rc = refuse_one_game(ctx, p);
  if (rc != 0) return rc;
  con::Cvar* v = settable(ctx, p, ctx.words[0], rc);
  if (v == nullptr)
    return rc != 0 ? rc
                   : refuse(ctx, 1, "'" + ctx.words[0] + "' is not in the config",
                            std::string(ctx.spec.cli) + " settings list --changed");
  const std::string before = v->value;
  con::Cvars& all = p.console->cvars();
  if (ctx.has("one-game"))
    all.unset_scoped(all.scope(), v->name);
  else
    all.reset(*v, con::Source::local);
  return save_player(ctx, p, {{v->name, before}}, true);
}

int cmd_server_settings(Ctx& ctx) {
  Player s;
  if (!load_player(ctx, s)) return 1;
  const server::ServerCfg& cfg = *server_cfg_of(s);
  const std::string prefix = ctx.words.empty() ? "" : ctx.words[0];
  std::vector<std::string> rows;
  std::string text;
  for (const con::Cvar* v : s.console->cvars().sorted()) {
    if ((v->flags & con::kServer) == 0) continue;
    if (!prefix.empty() && v->name.find(prefix) == std::string::npos) continue;
    const auto h = cfg.history.find(v->name);
    const std::string from = h == cfg.history.end() || h->second.empty()
                                 ? "default"
                                 : server::where_text(h->second.back());
    rows.push_back(json_obj({{"name", json_str(v->name)},
                             {"value", json_str(shown(v->name, v->value))},
                             {"default", json_str(v->fallback)},
                             {"from", json_str(from)},
                             {"help", json_str(v->help)}}));
    text += v->name + " = \"" + shown(v->name, v->value) + "\"  " + from + "\n";
  }
  const std::string file = s.files[s.written].path.string();
  return answer(ctx,
                json_obj({{"settings", json_arr(rows)},
                          {"server_cfg", json_str(file)},
                          {"read", core::json_strs(cfg.read)}}),
                text, std::to_string(rows.size()) + " server settings; a change goes to " + file,
                std::string(ctx.spec.cli) + " server set <name> <value> changes one");
}

int cmd_server_set(Ctx& ctx) { return cmd_settings_set(ctx); }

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
  return check_files(ctx, *p.console, files, std::string(ctx.spec.cli) + " " + ctx.command);
}

int cmd_settings_format(Ctx& ctx) {
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  const bool client = ctx.side == Side::client;
  const fs::path own = client ? p.dir / con::kConfigFile : p.files[p.written].path;
  return format_file(ctx, *p.console, ctx.words.empty() ? own : fs::path(ctx.words[0]),
                     client ? con::kArchive : con::kServer);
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

int cmd_server_check(Ctx& ctx) { return cmd_settings_check(ctx); }
int cmd_server_format(Ctx& ctx) { return cmd_settings_format(ctx); }

}  // namespace ge::gamecli
