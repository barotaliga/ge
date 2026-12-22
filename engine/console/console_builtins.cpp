// The console's built-in commands for variables, aliases, files and listing: echo, set, seta,
// setinfo, serverinfo, reset, cvarlist, cmdlist, aliaslist, alias, tempalias, unalias,
// unaliasall, exec, cfg_load, cfg_save, wait, help; and a recipe's `sleep` (add_recipe_commands).
// Each command's syntax is docs/console.md's.
//
// ge:summary The console's built-ins: set, seta, setinfo, alias, exec, cfg_save, cvarlist, help
// ge:keywords console builtins echo set seta setinfo serverinfo reset cvarlist cmdlist aliaslist
// ge:keywords alias tempalias unalias unaliasall exec cfg_load cfg_save wait sleep recipe help
// ge:keywords flags_text
// ge:skill console
// ge:test tests/console_console_test.cpp
#include <cmath>
#include <cstdlib>

#include "console/cfg.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/lex.hpp"
#include "console/markup.hpp"
#include "console/type.hpp"
#include "core/safe_path.hpp"

namespace ge::console {

namespace {

void set_cmd(Console& c, const Args& a, uint32_t extra, std::string_view cmd) {
  if (a.size() < 3) {
    c.error(std::string(cmd) + " needs a name and a value",
            "usage: " + std::string(cmd) + " <name> <value>");
    return;
  }
  // A preset's name reads as a setting's and is a command: its level is what was meant. Another
  // command's name would make a setting nothing reads.
  const Cvar* made = c.cvars().find(a[1]);  // one an earlier line made is no setting of the game's
  const bool real =
      made != nullptr ? (made->flags & kCreated) == 0 : c.cvars().value_of(a[1]).has_value();
  if (!real && c.has_command(a[1])) {
    if (c.preset(lower(a[1])) != nullptr) {
      std::string line = lower(a[1]);
      for (size_t i = 2; i < a.size(); ++i) line += " \"" + a[i] + "\"";
      c.execute(line, a.source, a.where);
      return;
    }
    c.error(lower(a[1]) + " is a command, not a setting", "type `" + lower(a[1]) + "` alone");
    return;
  }
  // A preset's name reads as a setting's and is a command: its level is what was meant. Another
  // command's name would make a setting nothing reads.
  const Cvar* made = c.cvars().find(a[1]);  // one an earlier line made is no setting of the game's
  const bool real =
      made != nullptr ? (made->flags & kCreated) == 0 : c.cvars().value_of(a[1]).has_value();
  if (!real && c.has_command(a[1])) {
    if (c.preset(lower(a[1])) != nullptr) {
      std::string line = lower(a[1]);
      for (size_t i = 2; i < a.size(); ++i) line += " \"" + a[i] + "\"";
      c.execute(line, a.source, a.where);
      return;
    }
    c.error(lower(a[1]) + " is a command, not a setting", "type `" + lower(a[1]) + "` alone");
    return;
  }
  // The value is every word after the name, as `set name a b` sets "a b".
  std::string value = a[2];
  for (size_t i = 3; i < a.size(); ++i) value += " " + a[i];
  std::string scope, base;  // `<game>:<name>`: a game's own value, never a new cvar
  const bool known =
      c.cvars().value_of(a[1]).has_value() || c.cvars().split_scoped(a[1], scope, base);
  const SetResult r = c.cvars().set(a[1], value, a.source, true, extra);
  if (!known && r == SetResult::changed) c.note_created(a[1], a.where);
  if (r == SetResult::latched) {
    const Cvar* v = c.cvars().find(a[1]);
    c.print(v->name + " will be \"" + v->latched + "\" after a restart (it is latched)");
  }
  const std::string why =
      (c.cvars().find(a[1]) != nullptr ? set_result_text(r, *c.cvars().find(a[1]))
                                       : set_result_text(r, lower(a[1])));
  if (!why.empty()) c.error(why, "");
}

void info_cmd(Console& c, const Args& a, uint32_t flag, uint32_t extra) {
  if (a.size() == 1) {
    c.print(c.cvars().info_string(flag));
    return;
  }
  if (a.size() < 3) {
    c.error(a[0] + " needs a key and a value", "usage: " + a[0] + " <key> <value>");
    return;
  }
  Cvar* v = c.cvars().find(a[1]);
  if (v == nullptr) {
    c.cvars().set(a[1], a[2], a.source, true, flag | extra);
    return;
  }
  if ((v->flags & flag) == 0) {
    c.error(v->name + " is not part of the " + std::string(flag == kUserInfo ? "user" : "server") +
                " info",
            "use `set " + v->name + "`");
    return;
  }
  const std::string why = set_result_text(c.cvars().set(*v, a[2], a.source), *v);
  if (!why.empty()) c.error(why, "");
}

void alias_cmd(Console& c, const Args& a, bool temp) {
  if (a.size() == 1) {
    for (const auto& [n, al] : c.aliases()) c.print(n + " : " + al.body);
    return;
  }
  const std::string name = lower(a[1]);
  if (!valid_name(name)) {
    c.error("'" + name + "' is not an alias name", "use 1-63 of a-z 0-9 _ + - . ");
    return;
  }
  if (a.size() == 2) {
    const auto it = c.aliases().find(name);
    if (it == c.aliases().end()) {
      c.error("no alias '" + name + "'", "type aliaslist to list them");
    } else {
      c.print(name + " : " + it->second.body);
    }
    return;
  }
  if (c.has_command(name)) {
    c.error("'" + name + "' is a command and cannot be an alias", "pick another name");
    return;
  }
  if (c.cvars().find(name) != nullptr) {
    c.error("'" + name + "' is a cvar and cannot be an alias", "pick another name");
    return;
  }
  if (c.funcs().count(name) != 0 || Console::builtin_func(name)) {
    c.error("'" + name + "' is a function and cannot be an alias", "pick another name");
    return;
  }
  const std::string body = a.rest(1);
  if (find_block_open(body) == 0) {  // `alias name { ... }`: the lines in the braces
    const size_t close = find_block_close(body, 0);
    if (close == std::string::npos) {
      c.error("alias " + name + ": the { has no }; every line after it was read into the alias",
              "close the alias with a } on a line of its own");
      return;
    }
    c.set_alias(name, block_body(body, 0, close), temp);
    return;
  }
  c.set_alias(name, body.front() == '"' ? a[2] : body, temp);
}

// A level's body, "sv_fps 77; sv_maxrate 0", as its sets: each part a name and the rest as its
// value (quotes around it dropped).
bool level_sets(std::string_view body, std::vector<MetaSet>& out, std::string& bad) {
  size_t at = 0;
  while (at <= body.size()) {
    size_t end = body.find(';', at);
    if (end == std::string_view::npos) end = body.size();
    std::string_view part = body.substr(at, end - at);
    at = end + 1;
    while (!part.empty() && (part.front() == ' ' || part.front() == '\t')) part.remove_prefix(1);
    while (!part.empty() && (part.back() == ' ' || part.back() == '\t')) part.remove_suffix(1);
    if (part.empty()) continue;
    const size_t gap = part.find_first_of(" \t");
    if (gap == std::string_view::npos) {
      bad = std::string(part);
      return false;
    }
    std::string_view value = part.substr(gap + 1);
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
      value.remove_prefix(1);
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
      value = value.substr(1, value.size() - 2);
    out.push_back({lower(part.substr(0, gap)), std::string(value)});
  }
  return true;
}

void macro_cmd(Console& c, const Args& a) {
  if (a.size() < 2) {
    c.error("macro needs a name", "write macro, its name, then each level and its sets in quotes");
    return;
  }
  if (a.size() == 2) {
    c.print(describe(c, a[1]));
    return;
  }
  if (a.size() % 2 != 0) {
    c.error("macro " + lower(a[1]) + ": level " + a[a.size() - 1] + " has no sets",
            "give each level its sets in quotes, \"\" for none");
    return;
  }
  std::vector<MetaLevel> levels;
  for (size_t i = 2; i + 1 < a.size(); i += 2) {
    MetaLevel l{a[i], {}};
    std::string bad;
    if (!level_sets(a[i + 1], l.sets, bad)) {
      c.error("macro " + lower(a[1]) + ": '" + bad + "' in level " + a[i] + " has no value",
              "write each set as a name and a value, ; between them");
      return;
    }
    levels.push_back(std::move(l));
  }
  std::string why;
  if (!c.cvars().add_meta(a[1], std::move(levels), why))
    c.error("macro " + lower(a[1]) + " refused: " + why, "");
}

}  // namespace

// The flags as letters: A archived, U user info, S server info, V server's, C cheat, L latched,
// R read-only, * created at run time.
std::string flags_text(uint32_t f) {
  std::string s;
  s += (f & kArchive) ? 'A' : '.';
  s += (f & kUserInfo) ? 'U' : '.';
  s += (f & kServerInfo) ? 'S' : '.';
  s += (f & kServer) ? 'V' : '.';
  s += (f & kCheat) ? 'C' : '.';
  s += (f & kLatch) ? 'L' : '.';
  s += (f & kReadOnly) ? 'R' : '.';
  s += (f & kCreated) ? '*' : '.';
  return s;
}

std::string cvar_list_line(const Cvars& cvars, const Cvar& v) {
  std::string mark;
  if (cvars.meta(v.name) != nullptr) mark = " [macro]";
  if (!v.implied_by.empty()) mark = " [by " + v.implied_by + "]";
  return flags_text(v.flags) + " " + v.name + " \"" + v.value + "\"" + mark +
         (v.help.empty() ? std::string() : "  " + v.help);
}

void register_builtin_commands(Console& con) {
  con.add_command(
      "echo", "echo <words>: Prints the words with one space between each.",
      [](Console& c, const Args& a) {
        std::string line;
        for (size_t i = 1; i < a.size(); ++i) line += (i > 1 ? " " : "") + a[i];
        c.print(c.markup().escapes ? glyph_escapes(line) : line);  // con_escapes
      },
      kStuffable);
  con.set_command_related("echo", "_echo cl_parsesay con_escapes");
  add_markup_cvars(con.cvars_, con.markup_);
  con.add_command(
      "set", "set <name> <value>: Sets a setting, making it when no game has one by that name.",
      [](Console& c, const Args& a) { set_cmd(c, a, 0, "set"); }, kStuffable);
  con.add_command("seta",
                  "seta <name> <value>: Sets a setting and keeps it in the config cfg_save writes.",
                  [](Console& c, const Args& a) { set_cmd(c, a, kArchive, "seta"); });
  con.add_command("setinfo",
                  "setinfo [<key> <value>]: Prints your user info, or sets one of its keys.",
                  [](Console& c, const Args& a) { info_cmd(c, a, kUserInfo, kArchive); });
  con.set_command_related("setinfo", "userinfo fullinfo serverinfo");
  con.add_command("serverinfo",
                  "serverinfo [<key> <value>]: Prints the server's info, or sets one of its keys.",
                  [](Console& c, const Args& a) {
                    if (a.size() > 1 && !c.cvars().is_server()) {
                      c.error("serverinfo is set on the server", "put it in the server's cfg");
                      return;
                    }
                    info_cmd(c, a, kServerInfo, kServer);
                  });
  con.set_command_related("serverinfo", "setinfo serverstatus");
  con.add_command("unset",
                  "unset <name>: Takes away a setting made by set. With a game's name in front, it "
                  "takes away that game's own value and the common one is used.",
                  [](Console& c, const Args& a) {
                    std::string scope, base;
                    if (!c.cvars().split_scoped(a[1], scope, base)) {
                      if (c.cvars().remove_created(a[1])) return;
                      c.error(c.cvars().find(a[1]) != nullptr
                                  ? lower(a[1]) + " is the game's own setting; reset sets it back"
                                  : "no setting called " + lower(a[1]) + " was made by set",
                              "");
                      return;
                    }
                    if (!c.cvars().unset_scoped(scope, base))
                      c.print(scope + " has no value of its own for " + base);
                  });
  con.add_command(
      "reset", "reset <name>: Puts a setting back to its default.", [](Console& c, const Args& a) {
        const std::string why = set_result_text(c.cvars().reset(a[1], a.source), lower(a[1]));
        if (!why.empty()) c.error(why, "");
      });
  con.set_command_related("reset", "resetall cvar_reset_re");
  con.add_command("cvarlist",
                  "cvarlist [<prefix>]: Lists every setting, its value, its flags and what it "
                  "does, or those starting with the prefix.",
                  [](Console& c, const Args& a) {
                    const std::string p = lower(a[1]);
                    int n = 0;
                    for (const Cvar* v : c.cvars().sorted()) {
                      if (v->name.compare(0, p.size(), p) != 0) continue;
                      c.print(cvar_list_line(c.cvars(), *v));
                      ++n;
                    }
                    c.print(std::to_string(n) + " cvars");
                  });
  con.add_command("cmdlist",
                  "cmdlist [<prefix>]: Lists every command and what it does, or those starting "
                  "with the prefix.",
                  [](Console& c, const Args& a) {
                    const std::string p = lower(a[1]);
                    int n = 0;
                    for (const auto& [name, cmd] : c.commands()) {
                      if (name.compare(0, p.size(), p) != 0) continue;
                      c.print(name + "  " + cmd.help);
                      ++n;
                    }
                    c.print(std::to_string(n) + " commands");
                  });
  con.add_command("aliaslist", "aliaslist: Lists every alias and what it runs.",
                  [](Console& c, const Args&) {
                    for (const auto& [n, al] : c.aliases())
                      c.print(n + (al.temp ? " (temp)" : "") + " : " + al.body);
                  });
  con.set_command_related("aliaslist", "alias unaliasall");
  con.add_command(
      "alias",
      "alias <name> \"<commands>\": Makes a new command out of others. $1 to $9 are the words "
      "typed after it, $* all of them.",
      [](Console& c, const Args& a) { alias_cmd(c, a, false); }, kNoExpand);
  con.add_command(
      "tempalias", "tempalias <name> \"<commands>\": Makes an alias that cfg_save does not keep.",
      [](Console& c, const Args& a) { alias_cmd(c, a, true); }, kNoExpand);
  con.add_command("unalias", "unalias <name>: Takes an alias away.", [](Console& c, const Args& a) {
    if (!c.remove_alias(a[1]))
      c.error("no alias '" + lower(a[1]) + "'", "type aliaslist to list them");
  });
  con.add_command("unaliasall", "unaliasall: Takes away every alias.",
                  [](Console& c, const Args&) { c.clear_aliases(); });
  con.set_command_related("unaliasall", "aliaslist");
  con.add_command("exec", "exec <file>: Runs the commands in a config file; .cfg may be left off.",
                  [](Console& c, const Args& a) {
                    if (a.size() < 2) {
                      c.error("exec needs a file", "usage: exec <name>");
                      return;
                    }
                    c.exec_file(a[1], a.source, a.where);
                  });
  con.set_command_related("exec", "cfg_load cfg_save");
  con.add_command("cfg_load",
                  "cfg_load [<name>]: Runs a saved config, config.cfg unless you name another "
                  "(.cfg may be left off).",
                  [](Console& c, const Args& a) {
                    c.exec_file(cfg_file_name(a.size() > 1 ? a[1] : kConfigFile), a.source,
                                a.where);
                  });
  con.set_command_related("cfg_load", "cfg_save exec");
  con.add_command(
      "cfg_save",
      "cfg_save [<name>]: Saves what you changed from the defaults (settings, aliases and key "
      "binds) to config.cfg, or to the config you name (.cfg may be left off), each setting with "
      "its description beside it. A setting left at its default is not saved, so a new default "
      "reaches it. With a name, the settings this game means its own way go beside it in "
      "<name>.<game>.cfg.",
      [](Console& c, const Args& a) {
        const std::string file = cfg_file_name(a.size() > 1 ? a[1] : kConfigFile);
        // A named save under a loaded game is a pair: the common values, and the game's own beside
        // them in name.<game>.cfg (exec reads both).
        const std::string game = c.cvars().scope();
        const std::string own = a.size() > 1 ? game_file(file, game) : std::string();
        const auto mine = [&game](std::string_view s) { return s == game; };
        const auto others = [&game](std::string_view s) { return s != game; };
        const auto pretty = [&c](const std::string& text) { return saved_pretty(c, text); };
        if (!operators_words(a.source, a.where) && !core::stays_inside(file)) {
          c.error("couldn't write " + file + ": the name leads out of the game's folders",
                  "name a file inside them, without a drive, a leading / or ..");
          return;
        }
        const bool ok =
            own.empty()
                ? c.write_file(file, pretty(c.save_text()))
                : c.write_file(file, pretty(c.save_text({.scopes = others}))) &&
                      c.write_file(
                          own, pretty(c.save_text({.binds = false,
                                                   .layers = [](std::string_view) { return false; },
                                                   .scopes = mine})));
        if (ok) {
          c.print("wrote " + file + (own.empty() ? std::string() : " and " + own));
        } else {
          c.error("couldn't write " + file, "check the directory exists and is writable");
        }
      });
  con.set_command_related("cfg_save", "cfg_load cfg_reset exec");
  con.add_command(
      "wait", "wait [frames]: Runs the rest of the line on the next frame, or that many later.",
      [](Console& c, const Args& a) {
        int frames = 1;
        if (a.size() >= 2) {
          frames = 0;
          for (const char ch : a[1]) {
            if (ch < '0' || ch > '9' || frames > 100000) break;
            frames = frames * 10 + (ch - '0');
          }
        }
        c.wait(frames);
      },
      kStuffable);
  con.set_command_related("wait", "text");
  con.add_command("macro",
                  "macro <name> <level> \"<name> <value>; ...\" ...: Makes a setting whose levels "
                  "set other settings.",
                  macro_cmd);
  con.set_command_related("macro", "r_quality");
  // With no name, the game's help pages where it has them (`menu_help`: the classic games' F1).
  con.add_command("help",
                  "help [<name>]: Says what a setting, command or alias does and what its values "
                  "mean. With no name it opens the game's help pages.",
                  [](Console& c, const Args& a) {
                    if (a.size() >= 2)
                      for (const std::string& line : help_answer(c, a[1])) c.print(line);
                    else if (c.has_command("menu_help"))
                      c.insert("menu_help");
                    else
                      c.print("Usage: help <name>: what a setting, command or alias is");
                  });
  con.set_command_related("help", "cvarlist cmdlist type");
  add_type_command(con);
}

void add_recipe_commands(Console& con) {
  con.add_command("con_type",
                  "con_type <line>: Opens the console and types the line into it as a player "
                  "would, then presses Enter.",
                  [](Console& c, const Args& a) {
                    if (a.size() < 2)
                      c.print("Usage: con_type <line>");
                    else if (c.typist())
                      c.typist()(a.size() == 2 ? a[1] : a.rest(1));
                    else
                      c.print("con_type: this game has no console to type into");
                  });
  con.add_command(
      "sleep",
      "sleep <seconds>: the rest of the buffer runs once that many seconds have passed (a "
      "recipe's pause; one frame where the host keeps no clock)",
      [](Console& c, const Args& a) {
        if (a.size() != 2) {
          c.error("sleep needs one number of seconds", "usage: sleep <seconds>, such as sleep 2.5");
          return;
        }
        char* end = nullptr;
        const double s = std::strtod(a[1].c_str(), &end);
        if (end == a[1].c_str() || *end != '\0' || !std::isfinite(s) || s < 0) {
          c.error("sleep takes seconds, not '" + a[1] + "'",
                  "usage: sleep <seconds>, such as sleep 2.5");
          return;
        }
        c.sleep(s);
      });
}

}  // namespace ge::console
