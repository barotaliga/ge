// The one pass over a shader's lines behind `declared` and `cut`: directives read, `#if`
// expressions evaluated against what was asked for, kept lines copied.
//
// ge:summary The directive pass: #if expressions evaluated, blocks kept or dropped, sets read
// ge:keywords shader wgsl feature preprocessor expression if-stack elif else endif cut declared
// ge:skill gpu
// ge:test tests/shader_features_test.cpp
#include "shader/features.hpp"

#include <algorithm>
#include <cstdlib>

namespace ge::shader {

namespace {

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r'; }
bool is_name_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_name_char(char c) { return is_name_start(c) || is_digit(c); }

std::string_view trim(std::string_view s) {
  while (!s.empty() && is_space(s.front())) s.remove_prefix(1);
  while (!s.empty() && is_space(s.back())) s.remove_suffix(1);
  return s;
}

bool is_name(std::string_view s) {
  if (s.empty() || !is_name_start(s[0])) return false;
  return std::all_of(s.begin(), s.end(), is_name_char);
}

// A number as a directive may write it: digits, a sign, a point, an exponent.
bool is_number(std::string_view s) {
  if (s.empty()) return false;
  const std::string copy(s);
  char* end = nullptr;
  std::strtod(copy.c_str(), &end);
  return end == copy.c_str() + copy.size() && (is_digit(s[0]) || s[0] == '-' || s[0] == '.');
}

double number_of(std::string_view s) { return std::strtod(std::string(s).c_str(), nullptr); }

// The next word of `rest` (split on blanks), removed from it; "" at the end.
std::string_view take_word(std::string_view& rest) {
  rest = trim(rest);
  size_t n = 0;
  while (n < rest.size() && !is_space(rest[n])) ++n;
  const std::string_view word = rest.substr(0, n);
  rest.remove_prefix(n);
  return word;
}

struct Known {
  std::string name;
  bool is_value = false;
  std::string text;  // a value's text in force; "1" or "0" for a feature
};

struct Asked {
  std::string_view name;
  std::string_view value;  // "" for a feature
  bool has_value = false;
  bool used = false;
};

struct Block {
  bool outer = true;    // whether the enclosing lines are kept
  bool taken = false;   // a branch of this #if has already been kept
  bool active = false;  // this branch is kept
  bool seen_else = false;
  uint32_t line = 0;
};

struct Pass {
  std::vector<Asked> asked;
  std::vector<Known> known;
  std::vector<Block> blocks;
  Declared d;
  std::string out;
  bool write = false;
  uint32_t line = 0;

  void fault(std::string what) { d.faults.push_back({line, std::move(what)}); }
  bool active() const { return blocks.empty() || blocks.back().active; }
  const Known* find(std::string_view name) const {
    for (const Known& k : known)
      if (k.name == name) return &k;
    return nullptr;
  }

  // ---- #if expressions: or > and > unary > comparison > operand ----
  std::string_view expr;
  size_t at = 0;
  void skip() {
    while (at < expr.size() && is_space(expr[at])) ++at;
  }
  bool eat(std::string_view token) {
    skip();
    if (expr.substr(at, token.size()) != token) return false;
    at += token.size();
    return true;
  }
  double operand() {
    skip();
    size_t n = at;
    if (n < expr.size() && is_name_start(expr[n])) {
      while (n < expr.size() && is_name_char(expr[n])) ++n;
      const std::string_view name = expr.substr(at, n - at);
      at = n;
      if (const Known* k = find(name)) return number_of(k->text);
      fault("#if reads '" + std::string(name) +
            "', which no #feature or #value line above declares; declare it or fix the name.");
      return 0.0;
    }
    while (n < expr.size() && (is_digit(expr[n]) || expr[n] == '.')) ++n;
    if (n == at) {
      fault("#if expression '" + std::string(expr) + "' has no name or number at column " +
            std::to_string(at + 1) + "; write names, numbers, ! && || ( ) and comparisons.");
      at = expr.size();
      return 0.0;
    }
    const double v = number_of(expr.substr(at, n - at));
    at = n;
    return v;
  }
  double unary() {
    if (eat("!")) return unary() == 0.0 ? 1.0 : 0.0;
    if (eat("(")) {
      const double v = either();
      if (!eat(")")) fault("#if expression '" + std::string(expr) + "' is missing a ')'.");
      return v;
    }
    const double a = operand();
    if (eat("==")) return a == operand() ? 1.0 : 0.0;
    if (eat("!=")) return a != operand() ? 1.0 : 0.0;
    if (eat("<=")) return a <= operand() ? 1.0 : 0.0;
    if (eat(">=")) return a >= operand() ? 1.0 : 0.0;
    if (eat("<")) return a < operand() ? 1.0 : 0.0;
    if (eat(">")) return a > operand() ? 1.0 : 0.0;
    return a;
  }
  double both() {
    double v = unary();
    while (eat("&&")) {
      const double r = unary();
      v = (v != 0.0 && r != 0.0) ? 1.0 : 0.0;
    }
    return v;
  }
  double either() {
    double v = both();
    while (eat("||")) {
      const double r = both();
      v = (v != 0.0 || r != 0.0) ? 1.0 : 0.0;
    }
    return v;
  }
  bool holds(std::string_view text) {
    expr = trim(text);
    at = 0;
    if (expr.empty()) {
      fault("#if with no expression; write the feature it depends on.");
      return false;
    }
    const double v = either();
    skip();
    if (at < expr.size())
      fault("#if expression '" + std::string(expr) + "' has '" + std::string(expr.substr(at)) +
            "' left over; write names, numbers, ! && || ( ) and comparisons.");
    return v != 0.0;
  }

  // ---- the directives ----
  void declare(std::string_view name, bool is_value, std::string_view fallback) {
    if (!is_name(name)) {
      fault("'" + std::string(name) + "' is not a name (letters, digits and '_').");
      return;
    }
    if (find(name)) {
      fault("'" + std::string(name) + "' is declared twice; keep one #feature or #value line.");
      return;
    }
    Known k{std::string(name), is_value, std::string(is_value ? fallback : "0")};
    for (Asked& a : asked) {
      if (a.name != name) continue;
      a.used = true;
      if (is_value && !a.has_value) {
        fault("'" + k.name + "' is a #value: ask for it as " + k.name + "=<number>.");
      } else if (!is_value && a.has_value) {
        fault("'" + k.name + "' is a #feature, on or off: ask for it by its name alone.");
      } else {
        k.text = is_value ? std::string(a.value) : "1";
      }
    }
    known.push_back(std::move(k));
  }

  void directive(std::string_view body) {
    std::string_view rest = body;
    const std::string_view word = take_word(rest);
    rest = trim(rest);
    if (word == "if") {
      Block b;
      b.outer = active();
      b.line = line;
      const bool yes = holds(rest);
      b.active = b.outer && yes;
      b.taken = yes;
      blocks.push_back(b);
    } else if (word == "elif" || word == "else") {
      if (blocks.empty() || blocks.back().seen_else) {
        fault("#" + std::string(word) + " with no open #if before it; remove it or add the #if.");
        return;
      }
      Block& b = blocks.back();
      const bool yes = word == "else" ? true : holds(rest);
      if (word == "else") b.seen_else = true;
      b.active = b.outer && !b.taken && yes;
      b.taken = b.taken || yes;
    } else if (word == "endif") {
      if (blocks.empty())
        fault("#endif with no open #if; remove it.");
      else
        blocks.pop_back();
    } else if (word == "feature") {
      if (rest.empty()) fault("#feature names nothing; write the features after it.");
      for (std::string_view name = take_word(rest); !name.empty(); name = take_word(rest)) {
        declare(name, false, "");
        d.features.emplace_back(name);
      }
    } else if (word == "value") {
      const size_t eq = rest.find('=');
      const std::string_view name = trim(rest.substr(0, eq));
      const std::string_view fallback = eq == rest.npos ? "" : trim(rest.substr(eq + 1));
      if (!is_number(fallback)) {
        fault("#value needs a name and its default number: #value taps = 4.");
        return;
      }
      declare(name, true, fallback);
      d.values.push_back({std::string(name), std::string(fallback)});
      if (write && active())
        if (const Known* k = find(name)) out += "const " + k->name + " = " + k->text + ";\n";
    } else if (word == "set") {
      const size_t eq = rest.find('=');
      const std::string_view name = trim(rest.substr(0, eq));
      if (eq == rest.npos || !is_name(name)) {
        fault(
            "#set needs a name, '=' and its features: #set lit = fog taps=8 (nothing after "
            "'=' is the set with every feature off).");
        return;
      }
      ShaderSet set{std::string(name), {}};
      std::string_view list = rest.substr(eq + 1);
      for (std::string_view f = take_word(list); !f.empty(); f = take_word(list))
        set.features.emplace_back(f);
      for (const ShaderSet& other : d.sets)
        if (other.name == set.name) fault("#set '" + set.name + "' is declared twice.");
      d.sets.push_back(std::move(set));
    } else if (word == "budget") {
      const std::string_view who = take_word(rest);
      const std::string_view bytes = trim(rest);
      if (who.empty() || bytes.empty() || !std::all_of(bytes.begin(), bytes.end(), is_digit)) {
        fault(
            "#budget needs who and a byte count: #budget fs_main 12000 (who is <entry>, "
            "<set>:<entry>, <set>:* or *).");
        return;
      }
      Budget b;
      const size_t colon = who.find(':');
      std::string_view entry = colon == who.npos ? who : who.substr(colon + 1);
      if (colon != who.npos) b.set = std::string(who.substr(0, colon));
      if (entry != "*") b.entry = std::string(entry);
      b.bytes = static_cast<size_t>(std::strtoull(std::string(bytes).c_str(), nullptr, 10));
      b.line = line;
      d.budgets.push_back(std::move(b));
    } else if (word == "include") {
      fault(
          "#include reached the cut unresolved; the embed step resolves it "
          "(cmake/WgslEmbed.cmake), so pass the embedded or resolved text.");
    } else {
      fault("unknown directive '#" + std::string(word) +
            "'; the directives are #feature #value #if #elif #else #endif #set #budget.");
    }
  }

  void run(std::string_view text) {
    size_t pos = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == text.npos) end = text.size();
      const std::string_view whole = text.substr(pos, end - pos);
      pos = end + 1;
      ++line;
      const std::string_view body = trim(whole);
      if (!body.empty() && body.front() == '#') {
        directive(body.substr(1));
      } else if (write && active()) {
        out.append(whole);
        out.push_back('\n');
      }
    }
    for (const Block& b : blocks) {
      line = b.line;
      fault("#if is never closed; add its #endif.");
    }
    line = 0;
    for (const Asked& a : asked)
      if (!a.used)
        fault("the shader declares no feature or value '" + std::string(a.name) +
              "'; ask for one of its #feature or #value names.");
  }
};

void check_sets(Pass& p) {
  for (const ShaderSet& set : p.d.sets) {
    for (const std::string& f : set.features) {
      const std::string_view name = std::string_view(f).substr(0, f.find('='));
      if (!p.find(name))
        p.d.faults.push_back({0, "#set '" + set.name + "' names '" + std::string(name) +
                                     "', which no #feature or #value line declares."});
    }
  }
  for (const Budget& b : p.d.budgets) {
    if (b.set.empty()) continue;
    const bool found = std::any_of(p.d.sets.begin(), p.d.sets.end(),
                                   [&](const ShaderSet& s) { return s.name == b.set; });
    if (!found)
      p.d.faults.push_back(
          {b.line, "#budget names the set '" + b.set + "', which no #set line declares."});
  }
}

}  // namespace

bool has_directives(std::string_view text) {
  size_t pos = 0;
  while ((pos = text.find('#', pos)) != text.npos) {
    size_t back = pos;
    while (back > 0 && is_space(text[back - 1])) --back;
    if (back == 0 || text[back - 1] == '\n') return true;
    ++pos;
  }
  return false;
}

Declared declared(std::string_view text) {
  Pass p;
  p.run(text);
  check_sets(p);
  return std::move(p.d);
}

std::vector<ShaderSet> sets_of(const Declared& d) {
  if (!d.sets.empty()) return d.sets;
  return {ShaderSet{}};
}

size_t budget_of(const Declared& d, std::string_view set, std::string_view entry) {
  int best = -1;
  size_t bytes = kDefaultBudgetBytes;
  for (const Budget& b : d.budgets) {
    if (!b.set.empty() && b.set != set) continue;
    if (!b.entry.empty() && b.entry != entry) continue;
    const int exact = (b.set.empty() ? 0 : 1) + (b.entry.empty() ? 0 : 2);
    if (exact > best) {
      best = exact;
      bytes = b.bytes;
    }
  }
  return bytes;
}

Cut cut(std::string_view text, std::span<const std::string_view> features) {
  Pass p;
  p.write = true;
  p.out.reserve(text.size());
  for (const std::string_view f : features) {
    const size_t eq = f.find('=');
    Asked a;
    a.name = trim(f.substr(0, eq));
    a.has_value = eq != f.npos;
    if (a.has_value) a.value = trim(f.substr(eq + 1));
    if (a.has_value && !is_number(a.value)) {
      p.d.faults.push_back({0, "'" + std::string(f) + "' asks for a value that is not a number."});
      continue;
    }
    p.asked.push_back(a);
  }
  p.run(text);
  return {std::move(p.out), std::move(p.d.faults)};
}

Cut cut(std::string_view text, const std::vector<std::string>& features) {
  const std::vector<std::string_view> views(features.begin(), features.end());
  return cut(text, std::span<const std::string_view>(views));
}

std::string set_key(std::span<const std::string_view> features) {
  std::vector<std::string_view> sorted(features.begin(), features.end());
  std::sort(sorted.begin(), sorted.end());
  std::string key;
  for (const std::string_view f : sorted) {
    if (!key.empty()) key += '+';
    key += f;
  }
  return key;
}

}  // namespace ge::shader
