// The console's scripting commands, the part of the language that makes a cfg a program:
//
//   if <a> [<op> <b>] [then] <commands> [else <commands>]
//       op: == = != <> < <= > >= (numbers when both sides are; else text), isin and !isin (a is
//       a substring of b), isini and !isini (the same in any case), eq and ne (text, any case),
//       =~ and !~ (b a regular expression found in a). With no op, a is true
//       unless it is empty or 0. `then` may be left out after `a op b`, as old configs write it.
//       The condition is expanded when `if` runs; the branch runs (and is expanded) after it,
//       before what followed.
//   if (<expression>) then <commands> [else <commands>]     expr.hpp's language
//   if <condition> [then] { <lines> } [else { <lines> } | else if ... | else <commands>]
//       a block over several lines (lex.hpp); a bare condition's or variable's name is its value
//   if_exists <cvar|alias|trigger|command> <name> <commands> [<else commands>]
//   eval <expression>   set_eval <name> <expression>
//   set_calc <name> <a> <op> <b>    op: + - * / % div (whole numbers) and or xor (bits) and the
//       comparisons (1 or 0); a division by zero stores 999, which old configs test for
//   set_calc <name> strlen <s> | substr <s> <from> [<count>] | strstr <s> <find> | pos <s> <find>
//       | int <x> | tobrown <s> | towhite <s> | <a>
//   inc <name> [<by>]   dec <name> [<by>]   mul <name> [<by>]   div <name> [<by>]
//   toggle <name>   flip <name> ...   cycle <name> <v1> <v2> ...
//   msg_trigger [<alias> [<match> [-l <level>]]]   a game line of that print level (0 low, 1
//       medium, 2 high, the default; 3 chat, t the team's chat) holding match runs the alias;
//       $triggermatch is the line
//   msg_trigger_remove <alias>
//   alias_in <alias> <cvar> [<options>]   alias_out ...   cvar_in <cvar1> <cvar2> [<options>]
//       cvar_out ...: a cvar's value put into (at the start; options 1 the end, 2 not when it is
//       there already, 4 say so, 8 make the alias or cvar) or taken out of (the first; options 1
//       only test, 2 quietly) an alias's text or a cvar's value
//   set_alias_str <cvar> <alias>   set_bind_str <cvar> <key>   hash <text>
//   $qt a double quote, $sc a semicolon (inside an argument), $triggermatch
//
// ge:summary The console's scripting: if and its blocks, if_exists, eval, set_calc, inc, triggers
// ge:keywords console script if else then set_calc calc arithmetic strlen substr strstr inc dec
// ge:keywords if_exists eval set_eval div xor tobrown towhite pos regex
// ge:keywords mul div toggle flip cycle msg_trigger trigger conditional compare isin isini eq ne
// ge:keywords triggermatch trigger-level alias_in alias_out cvar_in cvar_out set_alias_str
// ge:keywords set_bind_str hash qt sc
// ge:skill console
// ge:test tests/console_script_test.cpp
#include <cmath>
#include <cstdint>
#include <regex>

#include "console/console.hpp"
#include "console/expr.hpp"
#include "console/lex.hpp"

namespace ge::console {

namespace {

// 1 when the comparison holds, 0 when not, -1 when `op` is not one.
int compare(const std::string& a, const std::string& op, const std::string& b) {
  double x = 0, y = 0;
  const bool nums = parse_number(a, x) && parse_number(b, y);
  if (op == "isin") return b.find(a) != std::string::npos ? 1 : 0;
  if (op == "!isin") return b.find(a) == std::string::npos ? 1 : 0;
  const std::string lop = lower(op);
  if (lop == "isini") return lower(b).find(lower(a)) != std::string::npos ? 1 : 0;
  if (lop == "!isini") return lower(b).find(lower(a)) == std::string::npos ? 1 : 0;
  if (lop == "eq") return lower(a) == lower(b) ? 1 : 0;
  if (lop == "ne") return lower(a) != lower(b) ? 1 : 0;
  if (op == "==" || op == "=") return (nums ? x == y : a == b) ? 1 : 0;
  if (op == "!=" || op == "<>") return (nums ? x != y : a != b) ? 1 : 0;
  if (op == "<") return (nums ? x < y : a < b) ? 1 : 0;
  if (op == "<=") return (nums ? x <= y : a <= b) ? 1 : 0;
  if (op == ">") return (nums ? x > y : a > b) ? 1 : 0;
  if (op == ">=") return (nums ? x >= y : a >= b) ? 1 : 0;
  if (op == "=~" || op == "!~") {
    try {
      return std::regex_search(a, std::regex(b)) == (op == "=~") ? 1 : 0;
    } catch (const std::regex_error&) {
      return -2;
    }
  }
  return -1;
}

bool is_compare_op(const std::string& op) {
  static const char* const kOps[] = {"==",   "=",     "!=",    "<>",     "<",  ">=", "<=", ">",
                                     "isin", "!isin", "isini", "!isini", "eq", "ne", "=~", "!~"};
  const std::string lop = lower(op);
  for (const char* o : kOps)
    if (op == o || lop == o) return true;
  return false;
}

bool truthy(const std::string& a) {
  double x = 0;
  if (parse_number(a, x)) return x != 0;
  return !a.empty();
}

// The words from..to-1 joined by blanks.
std::string join_words(const Args& a, size_t from, size_t to) {
  std::string s;
  for (size_t i = from; i < to; ++i) {
    if (i > from) s += ' ';
    s += a[i];
  }
  return s;
}

// The expression form's condition as written: the text before the first `then` that stands as a
// word outside quotes.
std::string condition_text(const std::string& raw) {
  char quote_ch = 0;
  for (size_t i = 0; i < raw.size(); ++i) {
    const char ch = raw[i];
    if (quote_ch != 0) {
      if (ch == quote_ch) quote_ch = 0;
      continue;
    }
    if (ch == '"' || ch == '\'') {
      quote_ch = ch;
      continue;
    }
    const bool starts = i == 0 || raw[i - 1] == ' ' || raw[i - 1] == '\t';
    const bool ends = i + 4 == raw.size() || raw[i + 4] == ' ' || raw[i + 4] == '\t';
    if (starts && i + 4 <= raw.size() && ends && lower(raw.substr(i, 4)) == "then")
      return raw.substr(0, i);
  }
  return raw;
}

// A condition as `if` reads it: an expression when it starts with `(` (expr.hpp, with the
// script's variables, conditions and functions), else the classic `a`, or `a op b`. False, the
// fault said, when it cannot be tested.
bool test(Console& c, const std::string& text, bool& yes) {
  if (!text.empty() && text[0] == '(') {
    ExprValue v;
    std::string why;
    if (!c.eval(c.expand_text(text), v, why)) {
      c.error("if: " + why, "check the expression between ( and then");
      return false;
    }
    yes = expr_truthy(v);
    return true;
  }
  std::vector<std::string> cond;
  for (const std::string& w : tokenize(text)) cond.push_back(c.expand_text(w));
  if (cond.size() == 1) {
    // A bare name of a condition or a variable is that; any other word its own truth.
    std::string why;
    ExprValue v;
    if ((c.funcs().count(lower(cond[0])) != 0 || c.var(cond[0]) != nullptr) &&
        !tokenize(text).empty() && tokenize(text)[0] == cond[0]) {
      if (!c.eval(cond[0], v, why)) {
        c.error("if: " + why, "check the condition " + lower(cond[0]));
        return false;
      }
      yes = expr_truthy(v);
      return true;
    }
    yes = truthy(cond[0]);
    return true;
  }
  if (cond.size() == 3) {
    const int r = compare(cond[0], cond[1], cond[2]);
    if (r == -1) {
      c.error("if: '" + cond[1] + "' is not a comparison",
              "use == = != <> < <= > >= isin !isin isini !isini eq ne =~ or !~");
      return false;
    }
    if (r == -2) {
      c.error("if: '" + cond[2] + "' is not a regular expression",
              "check the pattern after " + cond[1]);
      return false;
    }
    yes = r == 1;
    return true;
  }
  c.error("if: the condition is " + std::to_string(cond.size()) + " words",
          "usage: if <a> then ... or if <a> <op> <b> then ...; quote a value with spaces");
  return false;
}

// The word `w` at the start of `s` (any case), followed by a blank or the end.
bool starts_word(std::string_view s, std::string_view w) {
  return s.size() >= w.size() && lower(s.substr(0, w.size())) == w &&
         (s.size() == w.size() || s[w.size()] == ' ' || s[w.size()] == '\t' ||
          s[w.size()] == '\n' || s[w.size()] == '{');
}

std::string strip(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\n'))
    s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\n'))
    s.remove_suffix(1);
  return std::string(s);
}

// THE BLOCK FORM: `if <condition> [then] { ... } [else { ... } | else if ... | else <command>]`.
bool block_pick(Console& c, const std::string& raw, std::string& body) {
  const size_t open = find_block_open(raw);
  std::string cond = strip(std::string_view(raw).substr(0, open));
  if (cond.size() >= 4 && lower(cond.substr(cond.size() - 4)) == "then" &&
      (cond.size() == 4 || cond[cond.size() - 5] == ' ' || cond[cond.size() - 5] == '\t'))
    cond = strip(std::string_view(cond).substr(0, cond.size() - 4));
  const size_t close = find_block_close(raw, open);
  if (close == std::string::npos) {
    c.error("if: the { has no }; every line after it was read into the branch",
            "close the branch with a } (} else { on one line)");
    return false;
  }
  if (cond.empty()) {
    c.error("if needs a condition before its {", "usage: if <condition> { <commands> }");
    return false;
  }
  const std::string after = strip(std::string_view(raw).substr(close + 1));
  std::string other;
  if (!after.empty()) {
    if (!starts_word(after, "else")) {
      c.error("if: there is text after the } that is no else",
              "write } else { on one line, or end the if at its }");
      return false;
    }
    other = strip(std::string_view(after).substr(4));
    if (find_block_open(other) == 0) {
      const size_t end = find_block_close(other, 0);
      if (end == std::string::npos) {
        c.error("if: the else's { has no }", "close the else with a }");
        return false;
      }
      if (!strip(std::string_view(other).substr(end + 1)).empty()) {
        c.error("if: there is text after the else's }", "end the if at the else's }");
        return false;
      }
      other = block_body(other, 0, end);
    }  // else `else if ...` or one command: run as written
  }
  bool yes = false;
  if (!test(c, cond, yes)) return false;
  body = yes ? block_body(raw, open, close) : other;
  return true;
}

// THE TWO FORMS OF `if`. The classic one tests `a op b` (or one word's truth); `then` may be
// left out when the condition is three words with a comparison in the middle, as old configs
// write it. The expression form starts with `(` and runs to `then` (expr.hpp). With a `{` of its
// own, the block form above.
bool if_pick(Console& c, const Args& a, std::string& body) {
  if (const std::string raw = a.rest(0); find_block_open(raw) != std::string::npos) {
    return block_pick(c, raw, body);
  }
  size_t then = 0;
  for (size_t i = 1; i < a.size(); ++i) {
    if (lower(a[i]) == "then") {
      then = i;
      break;
    }
  }
  const bool expression = a.size() > 1 && !a[1].empty() && a[1][0] == '(';
  size_t cond_end = then, branch = then + 1;
  if (then == 0) {
    if (expression || a.size() < 5 || !is_compare_op(a[2])) {
      c.error("if needs \"then\"", "usage: if <a> <op> <b> [then] <commands> [else <commands>]");
      return false;
    }
    cond_end = 4;
    branch = 4;
  }
  size_t els = 0;
  for (size_t i = branch; i < a.size(); ++i) {
    if (lower(a[i]) == "else") {
      els = i;
      break;
    }
  }
  bool yes = false;
  if (expression) {
    if (!test(c, condition_text(a.rest(0)), yes)) return false;
  } else {
    std::string cond;
    for (size_t i = 1; i < cond_end; ++i) cond += (i > 1 ? " " : "") + quote(a[i]);
    if (!test(c, cond, yes)) return false;
  }
  body = yes ? join_words(a, branch, els == 0 ? a.size() : els)
             : (els == 0 ? "" : join_words(a, els + 1, a.size()));
  return true;
}

void if_cmd(Console& c, const Args& a) {
  std::string body;
  if (if_pick(c, a, body) && !body.empty()) c.insert(body, a.source, a.where);
}

// if_exists <cvar|alias|trigger|command> <name> <then> [<else>]
void if_exists(Console& c, const Args& a) {
  if (a.size() < 4) {
    c.error("if_exists needs a kind, a name and a command",
            "usage: if_exists <cvar|alias|trigger|command> <name> <command> [<else command>]");
    return;
  }
  const std::string kind = lower(a[1]), name = lower(a[2]);
  bool yes = false;
  if (kind == "cvar") {
    yes = c.cvars().find(name) != nullptr;
  } else if (kind == "alias") {
    yes = c.aliases().count(name) != 0;
  } else if (kind == "trigger") {
    for (const auto& t : c.triggers()) yes = yes || t.alias == name;
  } else if (kind == "command") {
    yes = c.has_command(name);
  } else {
    c.error("if_exists: '" + kind + "' is not a kind", "use cvar, alias, trigger or command");
    return;
  }
  const std::string& body = yes ? a[3] : a[4];
  if (!body.empty()) c.insert(body, a.source, a.where);
}

void store(Console& c, const Args& a, const std::string& name, const std::string& value) {
  const SetResult r = c.cvars().set(name, value, a.source, true);
  const std::string why =
      (c.cvars().find(name) != nullptr ? set_result_text(r, *c.cvars().find(name))
                                       : set_result_text(r, lower(name)));
  if (!why.empty()) c.error(why, "");
}

std::string value_of(Console& c, const std::string& name) {
  const Cvar* v = c.cvars().find(name);
  return v == nullptr ? std::string() : v->value;
}

void set_calc(Console& c, const Args& a) {
  if (a.size() < 3) {
    c.error("set_calc needs a name and an expression", "usage: set_calc <name> <a> <op> <b>");
    return;
  }
  const std::string fn = lower(a[2]);
  auto num = [&](const std::string& s, double& x) {
    if (parse_number(s, x)) return true;
    c.error("set_calc: '" + s + "' is not a number", "check the cvar expanded to a number");
    return false;
  };
  if (fn == "strlen" && a.size() == 4) return store(c, a, a[1], std::to_string(a[3].size()));
  if ((fn == "strstr" || fn == "pos") && a.size() == 5) {
    const size_t at = a[3].find(a[4]);
    return store(c, a, a[1], at == std::string::npos ? "-1" : std::to_string(at));
  }
  if (fn == "substr" && (a.size() == 5 || a.size() == 6)) {
    double from = 0, count = 1;
    if (!num(a[4], from) || (a.size() == 6 && !num(a[5], count))) return;
    const size_t f = from < 0 ? 0 : static_cast<size_t>(from);
    const size_t n = count < 0 ? 0 : static_cast<size_t>(count);
    return store(c, a, a[1], f >= a[3].size() ? std::string() : a[3].substr(f, n));
  }
  if (fn == "int" && a.size() == 4) {
    double x = 0;
    if (!num(a[3], x)) return;
    return store(c, a, a[1], number_text(std::trunc(x)));
  }
  if ((fn == "tobrown" || fn == "towhite") && a.size() == 4) {
    // The font's two halves: brown sets each character's top bit, white clears it.
    std::string t = a[3];
    for (char& ch : t) {
      const auto u = static_cast<unsigned char>(ch);
      ch = static_cast<char>(fn == "tobrown" ? (u | 0x80u) : (u & 0x7fu));
    }
    return store(c, a, a[1], t);
  }
  if (a.size() == 3) return store(c, a, a[1], a[2]);
  if (a.size() != 5) {
    c.error("set_calc: cannot read '" + a.rest(1) + "'",
            "usage: set_calc <name> <a> <op> <b>, or strlen, substr, strstr or int");
    return;
  }
  const std::string& op = a[3];
  const int cmp = compare(a[2], op, a[4]);
  if (cmp >= 0 && op != "isin" && op != "!isin" && lower(op) != "isini" && lower(op) != "!isini")
    return store(c, a, a[1], cmp ? "1" : "0");
  double x = 0, y = 0;
  if (!num(a[2], x) || !num(a[4], y)) return;
  double r = 0;
  if (op == "+") {
    r = x + y;
  } else if (op == "-") {
    r = x - y;
  } else if (op == "*") {
    r = x * y;
  } else if (op == "/" || op == "%" || op == "div") {
    if (y == 0) {
      // Old configs test for the 999 a division by zero has always left.
      c.error("set_calc: division by zero", "check the divisor's cvar; " + a[1] + " is set to 999");
      return store(c, a, a[1], "999");
    }
    if (op == "/") {
      r = x / y;
    } else if (op == "div") {
      r = std::trunc(std::trunc(x) / std::trunc(y));
    } else {
      r = std::fmod(x, y);
    }
  } else if (op == "and" || op == "or" || op == "xor") {
    const auto i = static_cast<int64_t>(x), j = static_cast<int64_t>(y);
    r = static_cast<double>(op == "and" ? (i & j) : op == "or" ? (i | j) : (i ^ j));
  } else {
    c.error("set_calc: '" + op + "' is not an operator",
            "use + - * / % div and or xor or a comparison");
    return;
  }
  store(c, a, a[1], number_text(r));
}

void step(Console& c, const Args& a, double sign) {
  if (a.size() < 2) {
    c.error(a[0] + " needs a cvar", "write `" + a[0] + " <name> [<by>]`");
    return;
  }
  double x = 0, by = 1;
  parse_number(value_of(c, a[1]), x);
  if (a.size() > 2 && !parse_number(a[2], by)) {
    c.error(a[0] + ": '" + a[2] + "' is not a number", "write `" + a[0] + " <name> [<by>]`");
    return;
  }
  store(c, a, a[1], number_text(x + sign * by));
}

// `mul` and `div`: a cvar times or over a number (1 when left out).
void scale(Console& c, const Args& a, bool over) {
  if (a.size() < 2) {
    c.error(a[0] + " needs a cvar", "write `" + a[0] + " <name> [<by>]`");
    return;
  }
  double x = 0, by = 1;
  parse_number(value_of(c, a[1]), x);
  if (a.size() > 2 && !parse_number(a[2], by)) {
    c.error(a[0] + ": '" + a[2] + "' is not a number", "write `" + a[0] + " <name> [<by>]`");
    return;
  }
  if (over && by == 0) {
    c.error("div: can't divide by 0", a[1] + " is kept");
    return;
  }
  store(c, a, a[1], number_text(over ? x / by : x * by));
}

}  // namespace

bool if_branch(Console& c, std::string_view command, std::string& branch) {
  Args a;
  a.raw = std::string(command);
  a.words = tokenize(command);
  branch.clear();
  if (a.words.empty() || lower(a.words[0]) != "if") return false;
  return if_pick(c, a, branch);
}

void register_script(Console& con) {
  con.add_command("if",
                  "if <a> [<op> <b>] then <commands> [else <commands>]: Runs the commands when the "
                  "test holds, else the ones after else.",
                  if_cmd, kNoExpand);
  con.add_command("if_exists",
                  "if_exists <cvar|alias|trigger|command> <name> <cmd> [<else>]: Runs the command "
                  "when a setting, alias, trigger or command of that name exists, else the other.",
                  if_exists);
  con.add_command("set_calc", "set_calc <name> <a> <op> <b>: Sets the setting to a calculation.",
                  set_calc);
  con.add_command("eval", "eval <expression>: Prints the expression's value and its kind.",
                  [](Console& c, const Args& a) {
                    ExprValue v;
                    std::string why;
                    if (!c.eval(a.rest(0), v, why)) {
                      c.error("eval: " + why, "check the expression");
                      return;
                    }
                    c.print("Result: " + expr_describe(v));
                  });
  con.set_command_related("eval", "var");
  con.add_command(
      "set_eval", "set_eval <name> <expression>: Sets the setting to an expression's value.",
      [](Console& c, const Args& a) {
        if (a.size() < 3) {
          c.error("set_eval needs a name and an expression", "usage: set_eval <name> <expression>");
          return;
        }
        ExprValue v;
        std::string why;
        if (!c.eval(a.rest(1), v, why)) {
          c.error("set_eval: " + why, a[1] + " is kept; check the expression");
          return;
        }
        store(c, a, a[1], expr_text(v));
      });
  con.add_command("inc",
                  "inc <name> [<by>]: Adds a number to a setting, 1 unless you give another.",
                  [](Console& c, const Args& a) { step(c, a, 1); });
  con.set_command_related("inc", "dec cycle");
  con.add_command("dec",
                  "dec <name> [<by>]: Takes a number from a setting, 1 unless you give another.",
                  [](Console& c, const Args& a) { step(c, a, -1); });
  con.set_command_related("dec", "inc mul div");
  con.add_command("mul", "mul <name> [<by>]: Multiplies a setting by a number.",
                  [](Console& c, const Args& a) { scale(c, a, false); });
  con.set_command_related("mul", "div inc");
  con.add_command("div", "div <name> [<by>]: Divides a setting by a number.",
                  [](Console& c, const Args& a) { scale(c, a, true); });
  con.set_command_related("div", "mul inc dec");
  // The value after the cvar's own among a[2..]; the first when its own is none of them.
  const auto cycle = [](Console& c, const Args& a) {
    const std::string now = value_of(c, a[1]);
    size_t next = 2;
    for (size_t i = 2; i < a.size(); ++i) {
      if (compare(now, "==", a[i]) == 1) {
        next = i + 1 < a.size() ? i + 1 : 2;
        break;
      }
    }
    store(c, a, a[1], a[next]);
  };
  con.add_command(
      "toggle",
      "toggle <name> [<v1> <v2> ...]: Turns a setting between 0 and 1, or on to the next value in "
      "the list.",
      [](Console& c, const Args& a) {
        if (a.size() < 2) {
          c.error("toggle needs a cvar", "usage: toggle <name> [<v1> <v2> ...]");
          return;
        }
        if (a.size() > 2) {  // the value after its own; none moves when it is none
          const std::string now = lower(value_of(c, a[1]));
          for (size_t i = 2; i < a.size(); ++i) {
            if (lower(a[i]) == now) {
              store(c, a, a[1], a[i + 1 < a.size() ? i + 1 : 2]);
              return;
            }
          }
          c.print("\"" + lower(a[1]) + "\" is \"" + value_of(c, a[1]) + "\", can't cycle");
          return;
        }
        store(c, a, a[1], truthy(value_of(c, a[1])) ? "0" : "1");
      });
  con.add_command("flip", "flip <name> [<name> ...]: Turns each setting between 0 and 1.",
                  [](Console& c, const Args& a) {
                    if (a.size() < 2) {
                      c.error("flip needs a cvar", "usage: flip <name> [<name> ...]");
                      return;
                    }
                    for (size_t i = 1; i < a.size(); ++i)
                      store(c, a, a[i], truthy(value_of(c, a[i])) ? "0" : "1");
                  });
  con.set_command_related("flip", "cycle");
  con.add_command(
      "cycle",
      "cycle <name> <v1> <v2> ...: Moves a setting on to the value after its own in the list.",
      [cycle](Console& c, const Args& a) {
        if (a.size() < 3) {
          c.error("cycle needs a cvar and values", "usage: cycle <name> <v1> <v2>");
          return;
        }
        cycle(c, a);
      });
  con.set_command_related("cycle", "flip inc");
  con.add_command(
      "msg_trigger",
      "msg_trigger <alias> <match> [-l <level>]: Runs the alias when a game line holds the text.",
      [](Console& c, const Args& a) {
        auto& t = c.triggers();
        const auto level_text = [](int l) {
          return l == kTriggerTeam ? std::string("t") : std::to_string(l);
        };
        if (a.size() < 3) {
          bool any = false;
          for (const auto& tr : t)
            if (a.size() < 2 || tr.alias == lower(a[1])) {
              any = true;
              c.print(tr.alias + " : \"" + tr.match + "\"" +
                      (tr.level == kTriggerHigh ? std::string() : " -l " + level_text(tr.level)));
            }
          if (!any)
            c.print(a.size() < 2 ? "no triggers defined" : "trigger \"" + a[1] + "\" not found");
          return;
        }
        int level = -1;  // kept when left out
        if (a.size() >= 5 && lower(a[3]) == "-l") {
          const std::string& l = a[4];
          double n = 0;
          level = lower(l) == "t"       ? kTriggerTeam
                  : !parse_number(l, n) ? kTriggerLow
                  : n > 3 || n < 0      ? kTriggerHigh
                                        : static_cast<int>(n);
        }
        for (auto& tr : t) {
          if (tr.alias == lower(a[1])) {
            tr.match = a[2];
            if (level >= 0) tr.level = level;
            return;
          }
        }
        t.push_back({lower(a[1]), a[2], level >= 0 ? level : kTriggerHigh});
      },
      kNoExpand);
  con.add_command("msg_trigger_remove", "msg_trigger_remove <alias>: Stops a message trigger.",
                  [](Console& c, const Args& a) {
                    auto& t = c.triggers();
                    const auto before = t.size();
                    std::erase_if(
                        t, [&](const Console::Trigger& tr) { return tr.alias == lower(a[1]); });
                    if (t.size() == before)
                      c.error("no trigger '" + lower(a[1]) + "'", "type msg_trigger to list them");
                  });
  con.add_macro(
      "triggermatch", [&con] { return con.trigger_match(); }, MacroKind::plain,
      "The game line the last trigger fired on (a chat line's words after its speaker).");
  con.add_macro(
      "qt", [] { return std::string("\""); }, MacroKind::plain,
      "A double quote, for text that needs one.");
  con.add_macro(
      "sc", [] { return std::string(";"); }, MacroKind::plain,
      "A semicolon, for text that needs one.");
  register_script_strings(con);
}

}  // namespace ge::console
