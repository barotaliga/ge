// Any config file read and changed by its path (commands.hpp): `config get`, `config set` and
// `config remove` with `--path`, a player's or a server's, in the game's folders or not, with the
// game there or not. Where the game is known its settings check the names and the values; a name
// it does not know is a mod's or another program's, and is written all the same.
//
// ALL OR NOTHING: every name and value is read and checked before the one write, which leaves one
// backup (player_config.hpp § WRITING). The text is changed by console/cfg_lines.hpp: the named
// lines, and no other byte.
//
// ge:summary The game CLI's config get, set and remove on any file by its path, with a dry run
// ge:keywords gamecli config-get config-set config-remove stdin heredoc dry-run
// ge:keywords edit-any-config many-values line-number all-or-nothing
// ge:skill agent-interface console
// ge:test tests/gamecli_config_file_test.cpp
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "cli/game/commands.hpp"
#include "cli/game/player_config.hpp"
#include "console/cfg_lines.hpp"
#include "console/lex.hpp"
#include "core/json_write.hpp"
#include "core/num_text.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;
using core::json_strs;

namespace {

// A value as a person means it: a file's `$$` is one `$`.
std::string meant(const std::string& written) {
  return con::expand(written, [](std::string_view, std::string&) { return false; });
}

std::string doubled(const std::string& value) {
  std::string out;
  for (const char ch : value) out.append(ch == '$' ? 2 : 1, ch);
  return out;
}

// What the game of the CLI knows of the names in a file: the player's settings and, where no side
// was named, its server's too, since the file may be either's.
struct Known {
  std::vector<Player> players;
  std::string scope;     // the game loaded, for --one-game
  bool catalog = false;  // the player's settings are all there

  // `write`: for a change, which the game may be asked for its settings for.
  void load(const Ctx& ctx, bool write) {
    std::vector<Side> sides{ctx.side};
    if (!ctx.has("side") && ctx.side == Side::client) sides.push_back(Side::server);
    for (const Side side : sides) {
      Ctx one = ctx;  // what it refuses is not this command's answer
      one.side = side;
      Player p;
      if (!load_player(one, p, false, write)) continue;
      if (side == sides[0]) {
        catalog = p.have_catalog;
        scope = p.console->cvars().scope();
      }
      players.push_back(std::move(p));
    }
  }
  // Whether two words name one game ("q2", "baseq2").
  con::SameGame same_game() const {
    return [this](const std::string& a, const std::string& b) {
      return std::any_of(players.begin(), players.end(), [&](const Player& p) {
        const std::string of = p.console->cvars().scope_named(a);
        return !of.empty() && of == p.console->cvars().scope_named(b);
      });
    };
  }
  // The setting `name` is, by this name or another.
  const con::Cvar* find(const std::string& name) {
    for (Player& p : players) {
      const con::Cvar* v = named(p, name);
      if (v != nullptr && (v->flags & con::kCreated) == 0) return v;
    }
    return nullptr;
  }
  bool spelling(const std::string& name) const {
    return std::any_of(players.begin(), players.end(), [&](const Player& p) {
      return p.console->cvars().synonym(name) != nullptr;
    });
  }
  bool command(const std::string& name) {
    return find(name) == nullptr && !spelling(name) &&
           std::any_of(players.begin(), players.end(),
                       [&](const Player& p) { return p.console->has_command(name); });
  }
  std::string nearest(const std::string& name) const {
    return players.empty() ? "" : players[0].console->suggest(name);
  }
};

bool holds_secret(Known& known, const con::CfgName& name, const std::string& value) {
  if (name.kind == con::CfgKind::setting || name.kind == con::CfgKind::command) {
    const con::Cvar* v = known.find(name.name);
    return secret_name(name.name) || (v != nullptr && secret_name(v->name));
  }
  for (const std::string& w : con::tokenize(value))
    if (secret_name(w)) return true;
  return false;
}

std::string shown_value(Known& known, const con::CfgName& name, const std::string& written) {
  return !written.empty() && holds_secret(known, name, written) ? "(set)" : meant(written);
}

const char* kind_word(Known& known, const con::CfgName& name) {
  return name.kind == con::CfgKind::setting && known.command(name.name) ? "command"
                                                                        : cfg_kind_name(name.kind);
}

// A setting as it is asked for ("q2:timelimit"); a key or an alias by its own name.
std::string json_name(const con::CfgName& name) {
  return name.kind == con::CfgKind::setting ? cfg_name_text(name) : name.name;
}

// The games of a line said for several: "q2 q3".
std::string games_text(const con::CfgLine& line) {
  std::string out;
  for (const std::string& g : line.shared) out.append(out.empty() ? "" : " ").append(g);
  return out;
}

std::string lines_json(const std::vector<int>& lines) {
  std::vector<std::string> out;
  out.reserve(lines.size());
  for (const int n : lines) out.push_back(std::to_string(n));
  return json_arr(out);
}

std::string lines_text(const std::vector<int>& lines) {
  std::string out = lines.size() == 1 ? "line " : "lines ";
  for (size_t k = 0; k < lines.size(); ++k)
    out.append(k == 0 ? "" : ", ").append(std::to_string(lines[k]));
  return out;
}

// The file `--path` names, read into `text`; an exit code when it cannot be. `make`: a missing one
// is an empty one.
int open_file(Ctx& ctx, fs::path& file, std::string& text, bool make) {
  const std::string cli(ctx.spec.cli);
  if (ctx.flag("path").empty())
    return refuse(ctx, 2, ctx.command + " takes the file as --path=<file>",
                  cli +
                      " settings set, settings get and config bind find the player's own config "
                      "themselves");
  std::error_code ec;
  file = fs::absolute(ctx.flag("path"), ec).lexically_normal();
  if (read_text(file, text)) {
    if (text.find('\0') == std::string::npos) return 0;
    return refuse(ctx, 1, file.string() + " is no text file", "name a config");
  }
  if (fs::exists(file, ec))
    return refuse(ctx, 1, file.string() + " cannot be read",
                  "check that it is a file you may read");
  if (make && ctx.has("create")) return 0;
  return refuse(ctx, 1, "there is no file " + file.string(),
                make ? "check the path, or --create makes the file" : "check the path");
}

// One thing asked for, and where it was (" (line 3 of duel.txt)"; "" the command line).
struct Ask {
  con::CfgName name;
  std::string value, verb, where;
};

// The later of two that name the same counts, in the place of the first.
void add(std::vector<Ask>& asks, Ask a) {
  const auto at =
      std::find_if(asks.begin(), asks.end(), [&](const Ask& b) { return b.name == a.name; });
  if (at == asks.end())
    asks.push_back(std::move(a));
  else
    *at = std::move(a);
}

// `--from`'s text, from a file or the standard input; an exit code when it cannot be read.
int read_from(Ctx& ctx, std::string& text, std::string& called) {
  const std::string from = ctx.flag("from");
  if (from == "-") {
    called = "the standard input";
    text.assign(std::istreambuf_iterator<char>(std::cin), {});
    return 0;
  }
  called = from;
  if (!from.empty() && read_text(from, text)) return 0;
  return refuse(ctx, from.empty() ? 2 : 1,
                from.empty() ? "--from takes a file, or - for the standard input"
                             : "there is no file " + from + " to take values from",
                std::string(ctx.spec.cli) + " help " + ctx.command);
}

// What `--from` asks for: config lines for a change, a name a line for a removal (a whole config
// line names what it sets).
int asks_from(Ctx& ctx, std::vector<Ask>& asks, bool remove) {
  if (!ctx.has("from")) return 0;
  std::string text, called;
  if (const int rc = read_from(ctx, text, called); rc != 0) return rc;
  for (const con::CfgLine& l : con::cfg_lines(text)) {
    const std::string where = " (line " + std::to_string(l.line) + " of " + called + ")";
    Ask a{l.name, l.value, l.verb, where};
    // A name alone: `timelimit`, or a key or an alias with its word.
    const bool alone =
        remove && con::cfg_name(std::string_view(text).substr(l.from, l.to - l.from), a.name);
    if (!alone && (l.name.kind == con::CfgKind::command || (!remove && l.name.name.empty())))
      return refuse(ctx, 2,
                    "'" + l.name.name + "' sets nothing" + where + ", so nothing was changed",
                    remove ? "write one name a line"
                           : "write config lines: a name and a value, set, bind or alias");
    if (l.shared.empty()) {
      add(asks, std::move(a));
      continue;
    }
    for (const std::string& game : l.shared) {  // one in a scope for several is each one's
      Ask one = a;
      one.name.game = game;
      add(asks, std::move(one));
    }
  }
  return 0;
}

int asks_of_words(Ctx& ctx, std::vector<Ask>& asks, bool remove) {
  const size_t step = remove ? 1 : 2;
  if (ctx.words.size() % step != 0 || (ctx.words.empty() && !ctx.has("from")))
    return refuse(ctx, 2,
                  ctx.command + (remove ? " takes the names to take out, or --from=<file>"
                                        : " takes a name and a value, or several pairs of them "
                                          "(quote a value with spaces), or --from=<file>"),
                  std::string(ctx.spec.cli) + " help " + ctx.command);
  for (size_t k = 0; k < ctx.words.size(); k += step) {
    Ask a;
    if (!con::cfg_name(ctx.words[k], a.name))
      return refuse(ctx, 2, "'" + ctx.words[k] + "' names no setting, key or alias",
                    R"(a setting by its name, "bind <key>" or "alias <name>" in quotes)");
    if (!remove) a.value = doubled(ctx.words[k + 1]);
    add(asks, std::move(a));
  }
  return 0;
}

// Why `v` does not take `value`; "" when it does.
std::string range_fault(const con::Cvar& v, const std::string& value) {
  if (std::string fault = value_fault(v, value); !fault.empty()) return fault;
  double x = 0;
  const bool ranged = v.kind == con::CvarKind::number || v.kind == con::CvarKind::integer;
  if (!ranged || !con::parse_number(value, x) || (x >= v.min && x <= v.max)) return "";
  constexpr double kInf = std::numeric_limits<double>::infinity();
  return v.name + " takes " +
         (v.min == -kInf  ? "at most " + core::num::to_string(v.max)
          : v.max == kInf ? "at least " + core::num::to_string(v.min)
                          : core::num::to_string(v.min) + " to " + core::num::to_string(v.max)) +
         ", not " + value;
}

// Everything asked for, held to what is known before a byte is written.
int check(Ctx& ctx, Known& known, std::vector<Ask>& asks, const std::vector<con::CfgLine>& lines,
          bool remove) {
  const std::string nothing = ", so nothing was changed";
  const con::SameGame same = known.same_game();
  for (Ask& a : asks) {
    if (ctx.has("one-game")) {
      if (known.scope.empty())
        return refuse(ctx, 2, "--one-game is for where several games share a config",
                      "leave it out");
      if (a.name.game.empty()) a.name.game = known.scope;
    }
    if (a.value.find_first_of("\"\n\r") != std::string::npos)
      return refuse(ctx, 2, "a value may not hold a quote or a line break" + a.where + nothing,
                    "write it without one");
    if (a.name.kind != con::CfgKind::setting) continue;
    // A command (map, exec) is no setting; one line of it can still be told from any other.
    if (known.command(a.name.name) &&
        std::count_if(lines.begin(), lines.end(),
                      [&](const con::CfgLine& l) { return con::cfg_same(l, a.name, same); }) != 1)
      return refuse(ctx, 1,
                    std::string(a.name.name)
                        .append(" is a command, not a setting, and no one line of the file is it")
                        .append(a.where)
                        .append(nothing),
                    "write its line in the file yourself");
    const con::Cvar* v = known.find(a.name.name);
    if (remove || v == nullptr || ctx.has("force") || a.name.name != v->name) continue;
    std::string fault = range_fault(*v, meant(a.value));
    if ((v->flags & con::kReadOnly) != 0)
      fault = std::string(v->name).append(" is read-only: the game sets it");
    if (!fault.empty())
      return refuse(ctx, 2, fault.append(a.where).append(nothing),
                    std::string(ctx.spec.cli) + " settings search " + v->name +
                        " says what it takes; --force writes it all the same");
  }
  return 0;
}

// One change as it is told.
struct Row {
  std::string json, text;
  bool changed = false;
};

Row row_of(Known& known, const Ask& a, const std::vector<con::CfgLine>& lines, bool remove) {
  const con::SameGame same = known.same_game();
  const con::CfgLine* last = nullptr;
  const con::CfgLine* shared = nullptr;
  std::vector<int> also;
  for (const con::CfgLine& l : lines) {
    if (con::cfg_said_for(l, a.name, same)) shared = &l;
    if (!con::cfg_same(l, a.name, same)) continue;
    if (last != nullptr) also.push_back(last->line);
    last = &l;
  }
  Row r;
  // This game's own line goes below one said for several, which would win over it.
  const bool below = shared != nullptr && (last == nullptr || last->from < shared->from);
  r.changed = remove ? last != nullptr
                     : last == nullptr || below || !also.empty() || last->value != a.value;
  const std::string before = last == nullptr ? "" : shown_value(known, a.name, last->value);
  const std::string after = shown_value(known, a.name, a.value);
  // The same setting by another name of its, which this change leaves.
  std::string remark;
  if (const con::Cvar* v = known.find(a.name.name); v != nullptr && !remove)
    for (const con::CfgLine& l : lines)
      if (l.name.kind == con::CfgKind::setting && l.name.name != a.name.name &&
          l.name.game == a.name.game && l.shared.empty() && known.find(l.name.name) == v)
        remark =
            "line " + std::to_string(l.line) + " sets it too, by its other name " + l.name.name;
  const std::string clears = a.name.kind == con::CfgKind::bind    ? "unbindall"
                             : a.name.kind == con::CfgKind::alias ? "unaliasall"
                                                                  : "";
  const bool cleared = std::any_of(lines.begin(), lines.end(),
                                   [&](const con::CfgLine& l) { return l.name.name == clears; });
  r.text = cfg_name_text(a.name) + ": ";
  if (last == nullptr && remove)
    r.text += "not in the file, unchanged";
  else if (last == nullptr)
    r.text += "(not in the file) -> \"" + after + "\"  added " +
              (cleared && a.name.game.empty() ? "below " + clears : "at the end");
  else if (remove)
    r.text += "\"" + before + "\" removed, line " + std::to_string(last->line);
  else if (last->value == a.value)
    r.text += "\"" + after + "\"  line " + std::to_string(last->line) + ", unchanged";
  else
    r.text += "\"" + before + "\" -> \"" + after + "\"  line " + std::to_string(last->line);
  if (!also.empty()) r.text += (remove ? " and " : "; taken out: ") + lines_text(also);
  if (shared != nullptr)
    remark = "line " + std::to_string(shared->line) + " says it for several games and is left";
  if (a.name.game.empty())
    for (const con::CfgLine& l : lines) {
      con::CfgName plain = l.name;
      plain.game.clear();
      if (plain != a.name || (l.name.game.empty() && l.shared.empty())) continue;
      remark = "line " + std::to_string(l.line) + " says it for " +
               (l.shared.empty() ? l.name.game : games_text(l)) + " alone and is left";
    }
  if (!remark.empty()) r.text += "  (" + remark + ")";
  r.text += "\n";
  r.json = json_obj({{"name", json_str(json_name(a.name))},
                     {"game", json_str(a.name.game)},
                     {"kind", json_str(kind_word(known, a.name))},
                     {"before", last == nullptr ? "null" : json_str(before)},
                     {"after", remove ? "null" : json_str(after)},
                     {"line", last == nullptr ? "null" : std::to_string(last->line)},
                     {"also", lines_json(also)},
                     {"changed", json_bool(r.changed)},
                     {"remark", json_str(remark)}});
  return r;
}

// The names nobody here knows, in one sentence: a mod's are written as they were given.
std::string unknown_note(const Ctx& ctx, Known& known, const std::vector<Ask>& asks) {
  std::string names, near;
  int count = 0;
  for (const Ask& a : asks) {
    if (a.name.kind != con::CfgKind::setting || known.find(a.name.name) != nullptr ||
        known.spelling(a.name.name) || known.command(a.name.name))
      continue;
    names.append(count == 0 ? "" : ", ").append(cfg_name_text(a.name));
    if (count++ == 0) near = known.nearest(a.name.name);
  }
  if (count == 0) return "";
  if (!known.catalog) return "not checked: " + names + "; " + no_catalog_note(ctx);
  return "no setting of the game, written as given: " + names +
         (count == 1 && !near.empty() && near != names ? " (the nearest is " + near + ")" : "");
}

int change(Ctx& ctx, bool remove) {
  fs::path file;
  std::string text;
  if (const int rc = open_file(ctx, file, text, !remove); rc != 0) return rc;
  std::vector<Ask> asks;
  if (const int rc = asks_from(ctx, asks, remove); rc != 0) return rc;
  if (const int rc = asks_of_words(ctx, asks, remove); rc != 0) return rc;
  try_places(ctx);
  Known known;
  known.load(ctx, true);
  const std::vector<con::CfgLine> lines = con::cfg_lines(text);
  if (const int rc = check(ctx, known, asks, lines, remove); rc != 0) return rc;

  std::string now = text, said;
  std::vector<std::string> rows;
  size_t changed = 0;
  bool secret = false;
  for (const Ask& a : asks) {
    const Row r = row_of(known, a, lines, remove);
    rows.push_back(r.json);
    said += r.text;
    if (!r.changed) continue;
    ++changed;
    secret = secret || holds_secret(known, a.name, a.value);
    // `set` makes a name nobody has registered, in every program that reads configs.
    const std::string verb =
        !a.verb.empty() || known.find(a.name.name) != nullptr || known.spelling(a.name.name)
            ? a.verb
            : "set";
    now = con::cfg_with_line(now, a.name, remove ? std::nullopt : std::optional(a.value), verb,
                             known.same_game());
  }
  const bool dry = ctx.has("dry-run");
  std::string backup;
  if (!dry && now != text) {
    // The player's own configs are the game's to write while it runs, whatever side was named.
    const Side side = ctx.side;
    ctx.side = Side::client;
    int rc = refuse_while_running(ctx, file, "type it in its console");
    ctx.side = side;
    if (rc == 0) rc = write_config(ctx, file, now, "", backup, secret);
    if (rc != 0) return rc;
  }
  const std::string note = remove ? "" : unknown_note(ctx, known, asks);
  const std::string cli(ctx.spec.cli);
  const std::string lines_changed = std::to_string(changed) + " of " + std::to_string(asks.size());
  return answer(ctx,
                json_obj({{"path", json_str(file.string())},
                          {"dry_run", json_bool(dry)},
                          {"written", json_bool(!backup.empty())},
                          {"backup", json_str(backup)},
                          {"changes", json_arr(rows)},
                          {"note", json_str(note)}}),
                said + (note.empty() ? "" : note + "\n"),
                changed == 0 ? file.string() + " says so already"
                : dry        ? "a dry run: " + lines_changed + " would change in " + file.string()
                      : lines_changed + " changed in " + file.string() + ", backup " + backup,
                changed == 0 ? ""
                : dry        ? "the same without --dry-run writes it"
                             : cli + " config restore " + backup + " puts the file back as it was");
}

}  // namespace

int cmd_config_set(Ctx& ctx) { return change(ctx, false); }
int cmd_config_remove(Ctx& ctx) { return change(ctx, true); }

int cmd_config_get(Ctx& ctx) {
  fs::path file;
  std::string text;
  if (const int rc = open_file(ctx, file, text, false); rc != 0) return rc;
  try_places(ctx);
  Known known;
  known.load(ctx, false);
  const std::vector<con::CfgLine> lines = con::cfg_lines(text);
  // A name asked for shows what it is, a password too; a list does not.
  std::vector<con::CfgName> names;
  for (const std::string& w : ctx.words) {
    con::CfgName n;
    if (!con::cfg_name(w, n))
      return refuse(ctx, 2, "'" + w + "' names no setting, key or alias",
                    R"(a setting by its name, "bind <key>" or "alias <name>" in quotes)");
    if (ctx.has("one-game") && n.game.empty()) n.game = known.scope;
    names.push_back(std::move(n));
  }
  const con::SameGame same = known.same_game();
  std::vector<std::string> rows, missing;
  std::string said;
  const auto tell = [&](const con::CfgLine& l, const std::vector<int>& also, bool whole) {
    const std::string value = whole ? meant(l.value) : shown_value(known, l.name, l.value);
    rows.push_back(json_obj({{"name", json_str(json_name(l.name))},
                             {"game", json_str(l.shared.empty() ? l.name.game : games_text(l))},
                             {"kind", json_str(kind_word(known, l.name))},
                             {"value", json_str(value)},
                             {"line", std::to_string(l.line)},
                             {"also", lines_json(also)}}));
    said += (l.shared.empty() ? "" : games_text(l) + ": ") + cfg_name_text(l.name) +
            (l.name.kind == con::CfgKind::command ? "" : " \"" + value + "\"") + "  line " +
            std::to_string(l.line) + (also.empty() ? "" : "; also " + lines_text(also)) + "\n";
  };
  // The last line that says `name`, those before it in `also`.
  const auto last_of = [&](const con::CfgName& name, std::vector<int>& also) {
    const con::CfgLine* last = nullptr;
    for (const con::CfgLine& l : lines) {
      if (!con::cfg_same(l, name, same) && !con::cfg_said_for(l, name, same)) continue;
      if (last != nullptr) also.push_back(last->line);
      last = &l;
    }
    return last;
  };
  for (const con::CfgName& n : names) {
    std::vector<int> also;
    if (const con::CfgLine* l = last_of(n, also); l != nullptr) {
      tell(*l, also, true);
      continue;
    }
    missing.push_back(cfg_name_text(n));
    said += cfg_name_text(n) + ": not in the file\n";
  }
  if (names.empty())
    for (const con::CfgLine& l : lines) {
      // A command may stand there often, each line of it its own.
      const bool each =
          !l.shared.empty() || l.name.kind == con::CfgKind::command || known.command(l.name.name);
      std::vector<int> also;
      if (each || last_of(l.name, also) == &l) tell(l, also, false);
    }
  answer(ctx,
         json_obj({{"path", json_str(file.string())},
                   {"values", json_arr(rows)},
                   {"not_there", json_strs(missing)}}),
         said,
         std::to_string(rows.size()) + (rows.size() == 1 ? " line" : " lines") + " of " +
             file.string(),
         "");
  return missing.empty() ? 0 : 1;
}

}  // namespace ge::gamecli
