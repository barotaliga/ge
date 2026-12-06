// The console's bind commands:
//
//   bind [-<mode>] <key> [<command>]   bind a key (no command: print its bind)
//   unbind [-<mode>] <key>             unbindall                bindlist [-<mode>]
//   bindif [-<mode>] <key> <condition> <commands> [else <commands>]
//       the key's bind becomes `if <condition> then <commands> [else <commands>]`: the condition
//       (a condition's or variable's name, a word, or an expression in brackets) is tested on the
//       press, and the release lets go of the `+` button the press's branch held
//
// ge:summary The console's bind commands: bind, bindif, unbind, unbindall, bindlist
// ge:keywords console bind unbind unbindall bindlist mode key bindif conditional-bind
// ge:skill console
// ge:test tests/console_binds_test.cpp
#include "console/console.hpp"
#include "console/lex.hpp"

namespace ge::console {

namespace {

// A leading `-mode` word read off `a`; returns the index of the next word, 0 on an error.
size_t read_mode(Console& c, const Args& a, BindMode& mode) {
  mode = BindMode::game;
  if (a.size() > 1 && a[1].size() > 1 && a[1][0] == '-') {
    if (!parse_mode(lower(a[1].substr(1)), mode)) {
      c.error("'" + a[1] + "' is not a bind mode", "use -game, -console, -menu or -demo");
      return 0;
    }
    return 2;
  }
  return 1;
}

bool read_key(Console& c, const Args& a, size_t i, std::string& key) {
  if (i >= a.size()) {
    c.error(a[0] + " needs a key", "write `" + a[0] + " <key>`; key names are in docs/console.md");
    return false;
  }
  if (!normalize_key(a[i], key)) {
    c.error("'" + a[i] + "' is not a key",
            "use a key's name (a, f1, space, mouse1, mwheelup, pad_a, ctrl+s): docs/console.md");
    return false;
  }
  return true;
}

// `bindif`'s words after the key, as the `if` its bind runs: "" with `why` when they are not one.
std::string bindif_text(std::string_view rest, std::string& why) {
  size_t end = 0;
  if (!rest.empty() && rest[0] == '(') {  // an expression: to its closing bracket
    int depth = 0;
    char quote_ch = 0;
    for (; end < rest.size(); ++end) {
      const char ch = rest[end];
      if (quote_ch != 0) {
        if (ch == quote_ch) quote_ch = 0;
      } else if (ch == '\'' || ch == '"') {
        quote_ch = ch;
      } else if (ch == '(') {
        ++depth;
      } else if (ch == ')' && --depth == 0) {
        ++end;
        break;
      }
    }
    if (depth != 0) {
      why = "bindif: the condition's ( has no )";
      return {};
    }
  }
  std::string cond(rest.substr(0, end));
  if (end == 0 && !rest.empty() && rest[0] == '"') {  // a quoted word: its text
    end = rest.find('"', 1);
    end = end == std::string_view::npos ? rest.size() : end + 1;
    cond = std::string(rest.substr(1, end - 1 - (rest[end - 1] == '"' ? 1 : 0)));
  } else if (end == 0) {
    while (end < rest.size() && rest[end] != ' ' && rest[end] != '\t') ++end;
    cond = std::string(rest.substr(0, end));
  }
  std::vector<std::string> w = tokenize(rest.substr(end));
  if (!w.empty() && lower(w[0]) == "then") w.erase(w.begin());
  std::string yes, no;
  bool in_else = false;
  for (const std::string& word : w) {
    if (!in_else && lower(word) == "else") {
      in_else = true;
      continue;
    }
    std::string& to = in_else ? no : yes;
    to += (to.empty() ? "" : " ") + word;
  }
  if (cond.empty() || yes.empty()) {
    why = "bindif needs a condition and the commands it runs";
    return {};
  }
  return "if " + cond + " then " + yes + (in_else ? " else " + no : "");
}

}  // namespace

void register_bind_commands(Console& con) {
  con.add_command(
      "bindif",
      "bindif [-<mode>] <key> <condition> <commands> [else <commands>]: Makes a key whose command "
      "is chosen when it is pressed, by a condition.",
      [](Console& c, const Args& a) {
        BindMode mode;
        const size_t i = read_mode(c, a, mode);
        std::string key, why;
        if (i == 0 || !read_key(c, a, i, key)) return;
        const std::string text = bindif_text(rest_after(a.raw, i + 1), why);
        if (text.empty()) {
          c.error(why, "usage: bindif <key> <condition> <commands> [else <commands>]");
          return;
        }
        c.binds().set(mode, key, text);
      },
      kNoExpand);
  con.set_command_related("bindif", "bind cond");
  con.add_command(
      "bind",
      "bind [-<mode>] <key> [<command>]: Makes a key run a command when you press it; with no "
      "command it says what the key runs now. A mode (-menu, -chat) binds the key only there.",
      [](Console& c, const Args& a) {
        BindMode mode;
        const size_t i = read_mode(c, a, mode);
        std::string key;
        if (i == 0 || !read_key(c, a, i, key)) return;
        if (a.size() == i + 1) {
          const std::string& cmd = c.binds().get(mode, key);
          c.print(cmd.empty() ? key + " is not bound" : key + " = \"" + cmd + "\"");
          return;
        }
        const std::string rest = rest_after(a.raw, i + 1);
        c.binds().set(mode, key, !rest.empty() && rest.front() == '"' ? a[i + 1] : rest);
      },
      kNoExpand);
  con.add_command("unbind", "unbind [-<mode>] <key>: Makes a key run nothing.",
                  [](Console& c, const Args& a) {
                    BindMode mode;
                    const size_t i = read_mode(c, a, mode);
                    std::string key;
                    if (i == 0 || !read_key(c, a, i, key)) return;
                    c.binds().remove(mode, key);
                  });
  con.set_command_related("unbind", "bind unbindall");
  con.add_command("unbindall",
                  "unbindall: Makes every key run nothing, but the console's own keys stay.",
                  [](Console& c, const Args&) { c.binds().unbind_all(); });
  con.set_command_related("unbindall", "unbind bind");
  con.add_command("bindlist",
                  "bindlist [-<mode>]: Lists every bound key and what it runs, in one mode or all.",
                  [](Console& c, const Args& a) {
                    BindMode mode;
                    const size_t i = read_mode(c, a, mode);
                    if (i == 0) return;
                    int n = 0;
                    for (const auto& [k, cmd] : c.binds().table(mode)) {
                      c.print(std::string(k).append(" \"").append(cmd).append("\""));
                      ++n;
                    }
                    c.print(std::to_string(n) + " binds (" + std::string(mode_name(mode)) + ")");
                  });
  con.set_command_related("bindlist", "bind unbind");
  con.set_command_related("bind", "unbind unbindall bindlist");
}

}  // namespace ge::console
