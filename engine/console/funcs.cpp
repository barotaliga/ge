// Functions, conditions and variables: the console language's `func`, `cond`, `return`, `var`,
// `unvar` and their lists (console.hpp § FUNCTIONS; docs/console.md § Functions, conditions and
// variables). A function's body runs at once, in a buffer of its own, with a frame of its own
// variables; the buffer the caller was running waits behind it untouched. The pure functions an
// expression may call anywhere (min, max, clamp, abs, len, lower, contains, exists) are here too.
//
// ge:summary The console's functions, conditions and variables: func, cond, return, var, eval
// ge:keywords console func function cond condition return var variable unvar funcs vars
// ge:keywords call-frame local-variable session-variable expression-call min max clamp len exists
// ge:skill console
// ge:test tests/console_funcs_test.cpp
#include <algorithm>
#include <string>
#include <utility>

#include "console/console.hpp"
#include "console/lex.hpp"

namespace ge::console {

namespace {

constexpr size_t kMaxName = 63;

bool name_ok(std::string_view n) {
  if (n.empty() || n.size() > kMaxName) return false;
  if (!((n[0] >= 'a' && n[0] <= 'z') || n[0] == '_')) return false;
  for (char ch : n)
    if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) return false;
  return true;
}

std::string trimmed(std::string_view s) {
  while (!s.empty() &&
         (s.front() == ' ' || s.front() == '\t' || s.front() == '\n' || s.front() == '\r'))
    s.remove_prefix(1);
  while (!s.empty() &&
         (s.back() == ' ' || s.back() == '\t' || s.back() == '\n' || s.back() == '\r'))
    s.remove_suffix(1);
  return std::string(s);
}

ExprValue integer(double v) { return {ExprValue::Kind::integer, v, {}}; }

bool number_of(const ExprValue& v, double& out) {
  if (v.kind != ExprValue::Kind::text) {
    out = v.num;
    return true;
  }
  const ExprValue n = expr_from_text(v.text);
  out = n.num;
  return n.kind != ExprValue::Kind::text;
}

// The pure functions every script has. True when `name` is one (its answer or a fault set).
bool builtin(const Console& c, const std::string& name, const std::vector<ExprValue>& a,
             ExprValue& out, std::string& why, bool& ok) {
  const auto count = [&](size_t lo, size_t hi) {
    if (a.size() >= lo && a.size() <= hi) return true;
    why = name + " takes " +
          (lo == hi ? std::to_string(lo) : std::to_string(lo) + " to " + std::to_string(hi)) +
          (hi == 1 ? " value" : " values") + ", not " + std::to_string(a.size());
    ok = false;
    return false;
  };
  const auto numbers = [&](std::vector<double>& n) {
    for (const ExprValue& v : a) {
      double x = 0;
      if (!number_of(v, x)) {
        why = name + " needs numbers, and \"" + expr_text(v) + "\" is not one";
        ok = false;
        return false;
      }
      n.push_back(x);
    }
    return true;
  };
  // A result keeps its arguments' kind: whole numbers in, a whole number out.
  const auto kind_of = [&](double r) {
    for (const ExprValue& v : a)
      if (v.kind == ExprValue::Kind::number ||
          (v.kind == ExprValue::Kind::text &&
           expr_from_text(v.text).kind == ExprValue::Kind::number))
        return ExprValue{ExprValue::Kind::number, r, {}};
    return integer(r);
  };
  ok = true;
  std::vector<double> n;
  if (name == "min" || name == "max") {
    if (!count(1, 64) || !numbers(n)) return true;
    out = kind_of(name == "min" ? *std::min_element(n.begin(), n.end())
                                : *std::max_element(n.begin(), n.end()));
  } else if (name == "clamp") {
    if (!count(3, 3) || !numbers(n)) return true;
    out = kind_of(std::min(std::max(n[0], n[1]), n[2]));
  } else if (name == "abs") {
    if (!count(1, 1) || !numbers(n)) return true;
    out = kind_of(n[0] < 0 ? -n[0] : n[0]);
  } else if (name == "len") {
    if (!count(1, 1)) return true;
    out = integer(static_cast<double>(expr_text(a[0]).size()));
  } else if (name == "lower") {
    if (!count(1, 1)) return true;
    out = {ExprValue::Kind::text, 0, lower(expr_text(a[0]))};
  } else if (name == "contains") {
    if (!count(2, 2)) return true;
    out = integer(lower(expr_text(a[0])).find(lower(expr_text(a[1]))) != std::string::npos);
  } else if (name == "exists") {
    if (!count(1, 1)) return true;
    const std::string w = lower(expr_text(a[0]));
    out = integer(c.has_command(w) || c.aliases().count(w) != 0 || c.funcs().count(w) != 0 ||
                  c.cvars().find(w) != nullptr || c.var(w) != nullptr || c.macros().count(w) != 0 ||
                  c.has_game_func(w));
  } else {
    return false;
  }
  return true;
}

// `func <name>[(<params>)] { <body> }` read from the text after `func`.
bool parse_func(std::string_view s, std::string& name, Console::Func& f, std::string& why) {
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
  const size_t from = i;
  while (i < s.size() && s[i] != '(' && s[i] != ' ' && s[i] != '\t' && s[i] != '{' && s[i] != '\n')
    ++i;
  name = lower(s.substr(from, i - from));
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
  if (i < s.size() && s[i] == '(') {
    const size_t close = s.find(')', i);
    if (close == std::string_view::npos) {
      why = "func " + name + ": the ( has no )";
      return false;
    }
    const std::string list = trimmed(s.substr(i + 1, close - i - 1));
    for (size_t at = 0; !list.empty() && at <= list.size();) {
      size_t comma = list.find(',', at);
      if (comma == std::string::npos) comma = list.size();
      const std::string p = lower(trimmed(std::string_view(list).substr(at, comma - at)));
      if (!name_ok(p)) {
        why = "func ";
        why.append(name).append(": '").append(p).append("' is not a name for a value it takes");
        return false;
      }
      if (std::find(f.params.begin(), f.params.end(), p) != f.params.end()) {
        why = "func ";
        why.append(name).append(": it takes '").append(p).append("' twice");
        return false;
      }
      f.params.push_back(p);
      at = comma + 1;
    }
    i = close + 1;
  }
  const size_t open = find_block_open(s, i);
  if (open == std::string_view::npos || !trimmed(s.substr(i, open - i)).empty()) {
    why = "func " + name + " needs its body in { }";
    return false;
  }
  const size_t close = find_block_close(s, open);
  if (close == std::string_view::npos) {
    why = "func " + name + ": the { has no }; every line after it was read into the body";
    return false;
  }
  if (!trimmed(s.substr(close + 1)).empty()) {
    why = "func " + name + ": there is text after its closing }";
    return false;
  }
  f.body = block_body(s, open, close);
  return true;
}

std::string signature(const std::string& name, const Console::Func& f) {
  std::string out = name + "(";
  for (size_t i = 0; i < f.params.size(); ++i) out += (i > 0 ? ", " : "") + f.params[i];
  return out + ")";
}

}  // namespace

bool Console::define_func(std::string_view name, Func f, std::string& why) {
  const std::string key = lower(name);
  if (!name_ok(key)) {
    why = "'" + key + "' is not a function name: use 1 to 63 of a-z 0-9 _, a letter first";
  } else if (has_command(key) || builtin_func(key) || game_funcs_.count(key) != 0) {
    why = "'" + key + "' is a command and cannot be a function";
  } else if (cvars_.find(key) != nullptr) {
    why = "'" + key + "' is a setting and cannot be a function";
  } else if (aliases_.count(key) != 0) {
    why = "'" + key + "' is an alias: unalias it first, or pick another name";
  } else if (macros_.count(key) != 0) {
    why = "'" + key + "' is a game value and cannot be a function";
  } else {
    funcs_[key] = std::move(f);
    return true;
  }
  return false;
}

bool Console::remove_func(std::string_view name) { return funcs_.erase(lower(name)) != 0; }

std::vector<ValueDoc> Console::builtin_func_docs() {
  return {
      {.name = "min", .args = "a, b, ...", .help = "The smallest of the numbers.", .team = false},
      {.name = "max", .args = "a, b, ...", .help = "The largest of the numbers.", .team = false},
      {.name = "clamp",
       .args = "x, low, high",
       .help = "x held between low and high.",
       .team = false},
      {.name = "abs", .args = "x", .help = "x without its sign.", .team = false},
      {.name = "len", .args = "text", .help = "How many letters the text has.", .team = false},
      {.name = "lower", .args = "text", .help = "The text in small letters.", .team = false},
      {.name = "contains",
       .args = "text, part",
       .help = "1 when the text holds the part (in any case), else 0.",
       .team = false},
      {.name = "exists",
       .args = "name",
       .help = "1 when a command, setting, alias, function, variable or game value has the name.",
       .team = false},
  };
}

bool Console::builtin_func(std::string_view name) {
  static const std::vector<ValueDoc> kDocs = builtin_func_docs();
  for (const ValueDoc& d : kDocs)
    if (d.name == name) return true;
  return false;
}

bool Console::call_func(std::string_view name, const std::vector<std::string>& args,
                        std::string& result, std::string& why) {
  const std::string key = lower(name);
  const auto it = funcs_.find(key);
  if (it == funcs_.end()) {
    why = "there is no function '" + key + "'";
    return false;
  }
  if (frames_.size() >= static_cast<size_t>(kMaxDepth)) {
    why = "'" + key + "' calls itself more than " + std::to_string(kMaxDepth) +
          " deep and was stopped";
    return false;
  }
  const Func f = it->second;  // a copy: the body may define it again
  if (args.size() > f.params.size()) {
    why = signature(key, f) + " takes " + std::to_string(f.params.size()) +
          (f.params.size() == 1 ? " value" : " values") + ", not " + std::to_string(args.size());
    return false;
  }
  const uint64_t reads = team_reads_;
  Frame frame;
  for (size_t i = 0; i < f.params.size(); ++i)
    frame.vars[f.params[i]] = i < args.size() ? args[i] : "";
  frames_.push_back(std::move(frame));
  bool ok = true;
  if (f.cond) {
    ExprValue v;
    std::string w;
    ok = eval(expand_text(f.body), v, w);
    if (ok)
      frames_.back().result = expr_text(v);
    else
      why = key + ": " + w;
  } else {
    // The body in a buffer of its own, run to its end now; the caller's waits behind it.
    std::deque<Entry> held = std::exchange(buffer_, {});
    const bool was_waiting = std::exchange(waiting_, false);
    const double wake = wake_s_;
    const Source source = current_ != nullptr ? current_->source : Source::local;
    queue_front(f.body, source, f.where, current_depth_ + 1, key, false);
    int n = 0;
    while (!buffer_.empty() && !frames_.back().returned) {
      if (++n > kMaxPerRun) {
        why = key + " ran " + std::to_string(kMaxPerRun) + " commands and was stopped";
        ok = false;
        break;
      }
      Entry e = std::move(buffer_.front());
      buffer_.pop_front();
      run_entry(e);
      if (waiting_) {
        why = key + " has a wait or a sleep in it, and a function runs all at once";
        ok = false;
        break;
      }
    }
    buffer_ = std::move(held);
    waiting_ = was_waiting;
    wake_s_ = wake;
  }
  result = std::move(frames_.back().result);
  frames_.pop_back();
  // A team value read anywhere in the call holds the line that called it.
  if (team_reads_ != reads) expanded_team_ = true;
  return ok;
}

bool Console::eval(std::string_view text, ExprValue& out, std::string& why) {
  std::string inner;  // a condition's fault, met while reading a bare word
  ExprEnv env;
  env.word = [this, &inner](std::string_view name, ExprValue& v) {
    if (const std::string* s = var(name)) {
      v = expr_from_text(*s);
      return true;
    }
    const std::string key = lower(name);
    if (const auto m = macros_.find(key); m != macros_.end()) {  // a game value
      v = expr_from_text(m->second());
      if (team_macros_.count(key) != 0) {
        expanded_team_ = true;
        ++team_reads_;
      }
      return true;
    }
    const auto f = funcs_.find(key);
    if (f == funcs_.end() || !f->second.cond) return false;
    std::string r, w;
    if (!call_func(name, {}, r, w)) {
      if (inner.empty()) inner = w;
      return false;
    }
    v = expr_from_text(r);
    return true;
  };
  env.percent = [this](std::string_view name, std::string& s) {
    if (const std::string* v = var(name)) {
      s = *v;
      return true;
    }
    auto value = cvars_.value_of(name);
    if (!value) return false;
    s = std::move(*value);
    return true;
  };
  env.call = [this](std::string_view name, const std::vector<ExprValue>& a, ExprValue& v,
                    std::string& w) {
    const std::string key = lower(name);
    bool ok = true;
    if (funcs_.count(key) == 0 && builtin(*this, key, a, v, w, ok)) return ok;
    if (const auto g = game_funcs_.find(key); g != game_funcs_.end() && funcs_.count(key) == 0) {
      if (g->second.team) {
        expanded_team_ = true;
        ++team_reads_;
      }
      return g->second.fn(a, v, w);
    }
    std::vector<std::string> words;
    words.reserve(a.size());
    for (const ExprValue& x : a) words.push_back(expr_text(x));
    std::string r;
    if (!call_func(key, words, r, w)) return false;
    v = expr_from_text(r);
    return true;
  };
  const bool ok = eval_expr(text, env, out, why);
  if (!inner.empty()) {
    why = inner;
    return false;
  }
  return ok;
}

const std::string* Console::var(std::string_view name) const {
  const std::string key = lower(name);
  if (!frames_.empty()) {
    const auto it = frames_.back().vars.find(key);
    if (it != frames_.back().vars.end()) return &it->second;
  }
  const auto it = vars_.find(key);
  return it == vars_.end() ? nullptr : &it->second;
}

const std::map<std::string, std::string>* Console::call_vars() const {
  return frames_.empty() ? nullptr : &frames_.back().vars;
}

bool Console::set_var(std::string_view name, std::string_view value, std::string& why) {
  const std::string key = lower(name);
  if (!name_ok(key)) {
    why = "'" + key + "' is not a variable name: use 1 to 63 of a-z 0-9 _, a letter first";
  } else if (has_command(key) || aliases_.count(key) != 0) {
    why = "'" + key + "' is a command and cannot be a variable";
  } else if (cvars_.find(key) != nullptr || cvars_.synonym(key) != nullptr) {
    why = "'" + key + "' is a setting: set it with set, or pick another name";
  } else if (macros_.count(key) != 0) {
    why = "'" + key + "' is a game value and cannot be a variable";
  } else if (funcs_.count(key) != 0 || builtin_func(key) || game_funcs_.count(key) != 0) {
    why = "'" + key + "' is a function and cannot be a variable";
  } else {
    // In a function: its own when it has it, else the session's when that has it, else a new one
    // of its own.
    if (!frames_.empty() && (frames_.back().vars.count(key) != 0 || vars_.count(key) == 0))
      frames_.back().vars[key] = std::string(value);
    else
      vars_[key] = std::string(value);
    return true;
  }
  return false;
}

bool Console::remove_var(std::string_view name) {
  const std::string key = lower(name);
  if (!frames_.empty() && frames_.back().vars.erase(key) != 0) return true;
  return vars_.erase(key) != 0;
}

bool Console::set_return(std::string value) {
  if (frames_.empty()) return false;
  frames_.back().result = std::move(value);
  frames_.back().returned = true;
  return true;
}

void register_func_commands(Console& con) {
  // The player's own hands: of the team kind, since a script acting on them is what a strict
  // ruleset's limit holds.
  const auto one_word = [](const char* name, const std::vector<ExprValue>& a, std::string& w,
                           std::string& why) {
    if (a.size() != 1) {
      why = std::string(name) + " takes 1 value";
      return false;
    }
    w = lower(expr_text(a[0]));
    return true;
  };
  Console* self = &con;
  con.add_game_func(
      "held",
      [self, one_word](const std::vector<ExprValue>& a, ExprValue& out, std::string& why) {
        std::string w;
        if (!one_word("held", a, w, why)) return false;
        if (!w.empty() && w[0] == '+') w.erase(0, 1);
        const Button* b = self->button(w);
        out = integer(b != nullptr && b->down());
        return true;
      },
      MacroKind::team, "button",
      "1 while the button is held down (held('attack'), with a + or without), else 0.");
  con.add_game_func(
      "is_firing",
      [self](const std::vector<ExprValue>& a, ExprValue& out, std::string& why) {
        if (!a.empty()) {
          why = "is_firing takes no values";
          return false;
        }
        const Button* b = self->button("attack");
        out = integer(b != nullptr && b->down());
        return true;
      },
      MacroKind::team, "", "1 while the attack button is held, else 0.");
  con.add_game_func(
      "key_down",
      [self, one_word](const std::vector<ExprValue>& a, ExprValue& out, std::string& why) {
        std::string w;
        if (!one_word("key_down", a, w, why)) return false;
        out = integer(self->key_down(w));
        return true;
      },
      MacroKind::team, "key", "1 while the key is held down (key_down('mouse1')), else 0.");
  con.add_command(
      "func",
      "func <name>(<a>, <b>) { <commands> }: Makes a command that answers a value with return.",
      [](Console& c, const Args& a) {
        if (a.size() == 1) {
          for (const auto& [n, f] : c.funcs())
            c.print((f.cond ? "cond " : "func ") + signature(n, f) + " : " + f.body);
          return;
        }
        std::string name, why;
        Console::Func f;
        if (a.size() == 2 && find_block_open(a.raw) == std::string::npos) {
          const auto it = c.funcs().find(lower(a[1]));
          if (it == c.funcs().end())
            c.error("there is no function '" + lower(a[1]) + "'", "type funcs to list them");
          else
            c.print(signature(it->first, it->second) + " : " + it->second.body);
          return;
        }
        if (!parse_func(a.rest(0), name, f, why)) {
          c.error(why, "write it as func name(a, b) { commands }, the } on a line of its own");
          return;
        }
        f.where = a.where;
        if (!c.define_func(name, std::move(f), why)) c.error(why, "pick another name");
      },
      kNoExpand);
  con.set_command_related("func", "return unfunc funcs");
  con.add_command(
      "cond", "cond <name> <expression>: Names a test, true or false, for if and bindif to use.",
      [](Console& c, const Args& a) {
        if (a.size() < 3) {
          c.error("cond needs a name and an expression", "usage: cond <name> <expression>");
          return;
        }
        Console::Func f;
        f.cond = true;
        f.body = a.rest(1);
        f.where = a.where;
        std::string why;
        if (!c.define_func(a[1], std::move(f), why)) c.error(why, "pick another name");
      },
      kNoExpand);
  con.set_command_related("cond", "bindif if");
  con.add_command("unfunc", "unfunc <name>: Takes a function or a condition away.",
                  [](Console& c, const Args& a) {
                    if (!c.remove_func(a[1]))
                      c.error("there is no function '" + lower(a[1]) + "'",
                              "type funcs to list them");
                  });
  con.set_command_related("unfunc", "func");
  con.add_command(
      "funcs", "funcs: Lists every function and condition.", [](Console& c, const Args&) {
        for (const auto& [n, f] : c.funcs())
          c.print((f.cond ? "cond " : "func ") + signature(n, f) + (f.cond ? " : " + f.body : ""));
        c.print(std::to_string(c.funcs().size()) + " functions");
      });
  con.set_command_related("funcs", "func unfunc");
  con.add_command("return", "return [<expression>]: Ends a function, answering the value.",
                  [](Console& c, const Args& a) {
                    std::string value;
                    if (a.size() > 1) {
                      ExprValue v;
                      std::string why;
                      if (!c.eval(a.rest(0), v, why)) {
                        c.error("return: " + why, "check the expression after return");
                        c.set_return({});
                        return;
                      }
                      value = expr_text(v);
                    }
                    if (!c.set_return(std::move(value)))
                      c.error("return is only for a function's body",
                              "write it inside func name() { }");
                  });
  con.set_command_related("return", "func");
  con.add_command(
      "var",
      "var <name> <value> | var <name> = <expression>: Keeps a value for a script, as written or "
      "from an expression.",
      [](Console& c, const Args& a) {
        if (a.size() == 1) {
          c.run_now("vars", a.source);
          return;
        }
        if (a.size() == 2) {
          const std::string* v = c.var(a[1]);
          if (v == nullptr)
            c.error("there is no variable '" + lower(a[1]) + "'", "type vars to list them");
          else
            c.print(lower(a[1]) + " is \"" + *v + "\"");
          return;
        }
        std::string value;
        if (a[2] == "=") {
          ExprValue v;
          std::string why;
          if (!c.eval(a.rest(2), v, why)) {
            c.error("var " + lower(a[1]) + ": " + why, lower(a[1]) + " is kept; check it");
            return;
          }
          value = expr_text(v);
        } else {
          value = a.rest(1).front() == '"' && a.size() == 3 ? a[2] : a.rest(1);
        }
        std::string why;
        if (!c.set_var(a[1], value, why)) c.error(why, "pick another name");
      });
  con.set_command_related("var", "unvar vars eval");
  con.add_command("unvar", "unvar <name>: Forgets a variable.", [](Console& c, const Args& a) {
    if (!c.remove_var(a[1]))
      c.error("there is no variable '" + lower(a[1]) + "'", "type vars to list them");
  });
  con.set_command_related("unvar", "var vars");
  con.add_command(
      "vars", "vars: Lists every variable, the running function's first.",
      [](Console& c, const Args&) {
        size_t n = 0;
        if (const auto* mine = c.call_vars())
          for (const auto& [k, v] : *mine) {
            c.print(std::string(k).append(" = \"").append(v).append("\" (this function's)"));
            ++n;
          }
        for (const auto& [k, v] : c.session_vars()) {
          c.print(std::string(k).append(" = \"").append(v).append("\""));
          ++n;
        }
        c.print(std::to_string(n) + " variables");
      });
  con.set_command_related("vars", "var");
}

}  // namespace ge::console
