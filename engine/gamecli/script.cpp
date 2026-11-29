// `script help [<topic>]`: how the console language a player's configs are written in works, for
// a player or the agent helping them write an autoexec.cfg (docs/console.md § Scripting and §
// Functions, conditions, variables and game values). The guide is the language's; the lists are
// live, read off a console with the engine's commands and the game's own scripting registered
// (`Spec::add_script`, for the game `--fs_basegame` and the like name), so they never drift from
// what the game runs. Topics: `language` (the default), `commands`, `values`, `functions`,
// `rulesets`; --json gives every topic's rows at once.
//
// ge:summary The game CLI's script help: the console language's guide and its live lists
// ge:keywords gamecli script-help scripting-guide autoexec config-language game-values
// ge:keywords game-functions rulesets team-macro-limit agent-help
// ge:skill agent-interface console
// ge:test tests/gamecli_script_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "console/ruleset.hpp"
#include "core/json_write.hpp"
#include "gamecli/commands.hpp"

namespace ge::gamecli {

namespace {

namespace con = ge::console;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

constexpr const char* kGuide =
    R"(THE CONSOLE LANGUAGE: what config.cfg, autoexec.cfg and every cfg file is written in.

LINES. A command ends at a new line or a ; outside double quotes; // starts a comment. Words are
split on blanks; "two words" is one word (no escapes: a word cannot hold a double quote).
$name is a setting's or game value's value, $$ a $. In an alias, $1..$9 are its arguments.

SETTINGS. name value sets one; name alone says its value. seta also keeps a value the game does
not know, as the player's own; set makes one for this session only.

ALIASES AND BINDS. alias name "commands" makes a command; alias name { ... } over several lines.
bind key "commands" runs them on the key; a bind starting with + runs the - on its release.
bindif key <condition> <commands> [else <commands>] chooses on the press, and the release lets
go of the + button the press took. Write text inside a bindif's condition in single quotes.

IF. if <a> [<op> <b>] then <commands> [else <commands>], op one of == != < <= > >= isin eq ne
=~ (a regular expression). if (<expression>) then ... tests an expression. Blocks run over
several lines: if <condition> { ... } else { ... }, with } else { on one line, and else if.

EXPRESSIONS. Numbers, 'text' or "text", + - * / (+ joins text), comparisons, and or, ( ).
%name reads a setting; a bare name is a variable, then a game value, then a condition, else
text, so quote a word that names a value: ammo('rockets'). name(a, b) calls a function.
eval <expression> prints one; set_eval <setting> <expression> stores one.

VARIABLES. var name value, or var name = <expression>; unvar name; vars lists them. A variable is
never a setting and is never saved. Inside a function var sets the call's own (its parameters
are), else the session's when that has the name, else a new one of the call's.

FUNCTIONS. func name(a, b) {
  commands, if, and return <expression>
}
runs at once when called, as a command line (name 1 2) or in an expression (name(1, 2)), and
answers what return gives ("" without one). A function never waits: a wait in one stops it. One
that calls itself is stopped at 64 calls deep. unfunc name; funcs lists them.

CONDITIONS. cond name <expression> is a test with no arguments: if name { ... }, bindif mouse1
name +attack, if (name and health > 10) ...

LIMITS. No loop runs past a frame: wait spreads a script over frames, and a ruleset may limit how
many frames in a row may end on one. Under a strict ruleset a line that read the player's own state
(a team value or function, below) runs only the team's commands, such as say_team.

See also: script help commands | values | functions | rulesets.)";

// The language's own commands, in the guide's order; those the game has are listed with its help.
constexpr const char* kLanguage[] = {"set",         "seta",
                                     "setinfo",     "alias",
                                     "unalias",     "tempalias",
                                     "bind",        "bindif",
                                     "unbind",      "if",
                                     "if_exists",   "eval",
                                     "set_eval",    "set_calc",
                                     "inc",         "dec",
                                     "mul",         "div",
                                     "toggle",      "cycle",
                                     "var",         "unvar",
                                     "vars",        "func",
                                     "unfunc",      "funcs",
                                     "cond",        "return",
                                     "wait",        "sleep",
                                     "exec",        "echo",
                                     "msg_trigger", "msg_trigger_remove",
                                     "re_trigger",  "cfg_save",
                                     "undo",        "redo"};

constexpr const char* kBuiltins[] = {"min", "max",   "clamp",    "abs",
                                     "len", "lower", "contains", "exists"};

struct Lists {
  std::vector<std::pair<std::string, std::string>> commands;    // name, help
  std::vector<std::pair<std::string, bool>> values, functions;  // name, of the team kind
  std::span<const con::Ruleset> rulesets;
};

Lists read_lists(const Ctx& ctx) {
  Lists out;
  con::Console c(false);  // a player's console
  c.set_sink([](std::string_view) {});
  if (ctx.spec.add_cvars != nullptr) ctx.spec.add_cvars(c);
  if (ctx.spec.add_script != nullptr) ctx.spec.add_script(ctx, c);
  for (const char* name : kLanguage)
    if (const auto it = c.commands().find(name); it != c.commands().end())
      out.commands.emplace_back(name, it->second.help);
  for (const auto& [name, fn] : c.macros()) out.values.emplace_back(name, c.is_team_macro(name));
  for (const char* name : kBuiltins) out.functions.emplace_back(name, false);
  for (const auto& f : c.game_funcs()) out.functions.push_back(f);
  if (ctx.spec.rulesets != nullptr) out.rulesets = ctx.spec.rulesets(ctx);
  return out;
}

std::string commands_text(const Lists& l) {
  std::string t;
  for (const auto& [name, help] : l.commands) t.append(name).append("  ").append(help).append("\n");
  return t;
}

std::string names_text(const std::vector<std::pair<std::string, bool>>& rows, bool calls) {
  std::string t;
  for (const auto& [name, team] : rows)
    t += name + (calls ? "()" : "") +
         (team ? "  (the player's own state: a strict ruleset holds it)" : "") + "\n";
  return t;
}

std::string rulesets_text(const Lists& l) {
  if (l.rulesets.empty()) return "This game has no rulesets: no script is limited.\n";
  std::string t;
  for (const con::Ruleset& r : l.rulesets) {
    t += std::string(r.name) + ": " + std::string(r.title) + "\n";
    if (r.team_macro_commands.empty()) {
      t += "  scripts: nothing limited\n";
    } else {
      t += "  scripts: a line that read the player's own state runs only";
      for (std::string_view c : r.team_macro_commands) t += " " + std::string(c);
      t += "\n";
    }
    if (r.wait_limit > 0)
      t += "  waits: at most " + std::to_string(r.wait_limit) + " frames in a row\n";
    if (r.quiet_triggers) t += "  triggers: quiet while a match is played\n";
  }
  return t;
}

std::string rows_json(const std::vector<std::pair<std::string, bool>>& rows) {
  std::vector<std::string> out;
  out.reserve(rows.size());
  for (const auto& [name, team] : rows)
    out.push_back(json_obj({{"name", json_str(name)}, {"team", json_bool(team)}}));
  return json_arr(out);
}

std::string rulesets_json(const Lists& l) {
  std::vector<std::string> out;
  for (const con::Ruleset& r : l.rulesets) {
    std::vector<std::string> allowed;
    for (std::string_view c : r.team_macro_commands) allowed.push_back(json_str(c));
    out.push_back(json_obj({{"name", json_str(r.name)},
                            {"title", json_str(r.title)},
                            {"limits_scripts", json_bool(!r.team_macro_commands.empty())},
                            {"team_commands", json_arr(allowed)},
                            {"wait_limit", std::to_string(r.wait_limit)},
                            {"quiet_triggers", json_bool(r.quiet_triggers)}}));
  }
  return json_arr(out);
}

}  // namespace

int cmd_script_help(Ctx& ctx) {
  const std::string topic = ctx.words.empty() ? "language" : con::lower(ctx.words[0]);
  constexpr const char* kTopics[] = {"language", "commands", "values", "functions", "rulesets"};
  if (ctx.words.size() > 1 ||
      std::find(std::begin(kTopics), std::end(kTopics), topic) == std::end(kTopics))
    return refuse(ctx, 2,
                  "script help takes one topic: language, commands, values, functions or rulesets",
                  std::string(ctx.spec.cli) + " script help values");
  const Lists l = read_lists(ctx);
  std::vector<std::string> cmds;
  cmds.reserve(l.commands.size());
  for (const auto& [name, help] : l.commands)
    cmds.push_back(json_obj({{"name", json_str(name)}, {"help", json_str(help)}}));
  const std::string result = json_obj({{"topic", json_str(topic)},
                                       {"guide", json_str(kGuide)},
                                       {"commands", json_arr(cmds)},
                                       {"values", rows_json(l.values)},
                                       {"functions", rows_json(l.functions)},
                                       {"rulesets", rulesets_json(l)}});
  std::string text;
  if (topic == "language") text = std::string(kGuide) + "\n";
  if (topic == "commands") text = commands_text(l);
  if (topic == "values") text = names_text(l.values, false);
  if (topic == "functions") text = names_text(l.functions, true);
  if (topic == "rulesets") text = rulesets_text(l);
  const std::string summary =
      topic == "language"    ? std::string()
      : topic == "commands"  ? std::to_string(l.commands.size()) + " scripting commands"
      : topic == "values"    ? std::to_string(l.values.size()) + " values"
      : topic == "functions" ? std::to_string(l.functions.size()) + " functions"
                             : std::to_string(l.rulesets.size()) + " rulesets";
  return answer(ctx, result, text, summary,
                topic == "language" ? std::string(ctx.spec.cli) + " script help values" : "");
}

}  // namespace ge::gamecli
