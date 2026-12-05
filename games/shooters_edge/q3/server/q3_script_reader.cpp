// Quake III Arena's script files read as tokens (q3_script_reader.hpp): a scanner over a stack of
// open files, tokens waiting to be read again in front of it, the directives as a table of member
// functions, and the `$` sums parsed by priority climbing.
//
// ge:summary Quake III Arena's script files read as tokens: scanner, directives, defines, sums
// ge:keywords q3 script-reader preprocessor directives define-expansion evalint evalfloat
// ge:keywords priority-climbing botfiles
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "shooters_edge/q3/server/q3_script_reader.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <utility>

namespace shooters_edge::server {
namespace {

using Kind = Q3ScriptKind;
using Token = Q3ScriptToken;

// Every mark, the longest first so the first that fits is the longest.
constexpr std::array<std::string_view, 53> kMarks{
    ">>=", "<<=", "...", "##", "&&", "||", ">=", "<=", "==", "!=", "*=", "/=", "%=", "+=",
    "-=",  "++",  "--",  "&=", "|=", "^=", ">>", "<<", "->", "::", ".*", "*",  "/",  "%",
    "+",   "-",   "=",   "&",  "|",  "^",  "~",  "!",  ">",  "<",  ".",  ",",  ";",  ":",
    "?",   "(",   ")",   "{",  "}",  "[",  "]",  "\\", "#",  "$",  "@"};

bool is_mark(const Token& t, std::string_view s) { return t.kind == Kind::mark && t.text == s; }
bool letter_or_under(char c) { return (c | 0x20) >= 'a' && (c | 0x20) <= 'z' ? true : c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
int hex_digit(char c) {
  if (digit(c)) return c - '0';
  const char low = static_cast<char>(c | 0x20);
  return low >= 'a' && low <= 'f' ? low - 'a' + 10 : -1;
}
char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c | 0x20) : c; }
bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (lower(a[i]) != lower(b[i])) return false;
  return true;
}
std::string written(const Token& t) { return t.kind == Kind::text ? '"' + t.text + '"' : t.text; }

// A sum's operators and how tightly each binds (0: not an operator between two values).
int binding(const Token& t) {
  struct Row {
    std::string_view op;
    int bind;
  };
  static constexpr std::array<Row, 19> kRows{{{"*", 15},
                                              {"/", 15},
                                              {"%", 15},
                                              {"+", 14},
                                              {"-", 14},
                                              {"<<", 13},
                                              {">>", 13},
                                              {"<", 12},
                                              {"<=", 12},
                                              {">", 12},
                                              {">=", 12},
                                              {"==", 11},
                                              {"!=", 11},
                                              {"&", 10},
                                              {"^", 9},
                                              {"|", 8},
                                              {"&&", 7},
                                              {"||", 6},
                                              {"?", 5}}};
  if (t.kind != Kind::mark) return 0;
  for (const Row& r : kRows)
    if (r.op == t.text) return r.bind;
  return 0;
}

// A sum worked out over its tokens, in whole numbers or in fractions.
class Sum {
 public:
  Sum(const std::vector<Token>& tokens, bool whole, std::string& why)
      : tokens_(tokens), whole_(whole), why_(why) {}

  struct Value {
    int64_t i = 0;
    double f = 0;
    bool truth(bool whole) const { return whole ? i != 0 : f != 0; }
  };

  bool all(Value& v) {
    if (!climb(1, v)) return false;
    if (at_ < tokens_.size()) return refuse("can't work out " + written(tokens_[at_]) + " here");
    return true;
  }

 private:
  bool refuse(std::string why) {
    if (why_.empty()) why_ = std::move(why);
    return false;
  }
  const Token* peek() const { return at_ < tokens_.size() ? &tokens_[at_] : nullptr; }

  bool climb(int least, Value& left) {
    if (!single(left)) return false;
    for (const Token* op = peek(); op != nullptr; op = peek()) {
      const int bind = binding(*op);
      if (bind == 0 || bind < least) break;
      const std::string name = op->text;
      ++at_;
      if (name == "?") {
        Value yes, no;
        if (!climb(1, yes)) return false;
        const Token* colon = peek();
        if (colon == nullptr || !is_mark(*colon, ":")) return refuse("? without its :");
        ++at_;
        if (!climb(5, no)) return false;
        left = left.truth(whole_) ? yes : no;
        continue;
      }
      Value right;
      if (!climb(bind + 1, right) || !apply(name, left, right)) return false;
    }
    return true;
  }

  bool single(Value& v) {
    const Token* t = peek();
    if (t == nullptr) return refuse("a sum ends where a value is wanted");
    ++at_;
    if (t->kind == Kind::number) {
      v = {t->whole, t->value};
      return true;
    }
    if (t->kind == Kind::name && t->text == "defined") return defined(v);
    if (is_mark(*t, "(")) {
      const Token* close = nullptr;
      if (climb(1, v)) close = peek();
      if (close == nullptr || !is_mark(*close, ")")) return refuse("a ( without its )");
      ++at_;
      return true;
    }
    if (is_mark(*t, "-") || is_mark(*t, "!") || is_mark(*t, "~")) {
      const char op = t->text[0];
      if (op == '~' && !whole_) return refuse("~ can't be used on fractions");
      if (!single(v)) return false;
      if (op == '-') v = {static_cast<int64_t>(0 - static_cast<uint64_t>(v.i)), -v.f};
      if (op == '!') v = {v.i == 0 ? 1 : 0, v.f == 0 ? 1.0 : 0.0};
      if (op == '~') v.i = ~v.i;
      return true;
    }
    return refuse("can't work out " + written(*t));
  }

  // `defined NAME` or `defined(NAME)`: the name was looked up when the sum was gathered, its
  // answer is the number after it.
  bool defined(Value& v) {
    const bool round = at_ < tokens_.size() && is_mark(tokens_[at_], "(");
    if (round) ++at_;
    const Token* answer = peek();
    if (answer == nullptr || answer->kind != Kind::number) return refuse("defined without a name");
    v = {answer->whole, answer->value};
    ++at_;
    if (round) {
      const Token* close = peek();
      if (close == nullptr || !is_mark(*close, ")")) return refuse("defined without its )");
      ++at_;
    }
    return true;
  }

  bool apply(const std::string& op, Value& a, const Value& b) {
    const auto u = [](int64_t x) { return static_cast<uint64_t>(x); };
    const auto s = [](uint64_t x) { return static_cast<int64_t>(x); };
    if (!whole_ && (op == "%" || op == "<<" || op == ">>" || op == "&" || op == "^" || op == "|"))
      return refuse(op + " can't be used on fractions");
    if ((op == "/" || op == "%") && (whole_ ? b.i == 0 : b.f == 0)) return refuse("divide by zero");
    const auto both = [&](bool i, bool f) { a = {i ? 1 : 0, f ? 1.0 : 0.0}; };
    if (op == "*") a = {s(u(a.i) * u(b.i)), a.f * b.f};
    if (op == "/") a = {b.i == -1 ? s(0 - u(a.i)) : (whole_ ? a.i / b.i : 0), a.f / b.f};
    if (op == "%") a.i = b.i == -1 ? 0 : a.i % b.i;
    if (op == "+") a = {s(u(a.i) + u(b.i)), a.f + b.f};
    if (op == "-") a = {s(u(a.i) - u(b.i)), a.f - b.f};
    if (op == "<<") a.i = s(u(a.i) << (u(b.i) & 63));
    if (op == ">>") a.i = a.i >> (u(b.i) & 63);
    if (op == "&") a.i &= b.i;
    if (op == "^") a.i ^= b.i;
    if (op == "|") a.i |= b.i;
    if (op == "<") both(a.i < b.i, a.f < b.f);
    if (op == "<=") both(a.i <= b.i, a.f <= b.f);
    if (op == ">") both(a.i > b.i, a.f > b.f);
    if (op == ">=") both(a.i >= b.i, a.f >= b.f);
    if (op == "==") both(a.i == b.i, a.f == b.f);
    if (op == "!=") both(a.i != b.i, a.f != b.f);
    if (op == "&&") both(a.i != 0 && b.i != 0, a.f != 0 && b.f != 0);
    if (op == "||") both(a.i != 0 || b.i != 0, a.f != 0 || b.f != 0);
    return true;
  }

  const std::vector<Token>& tokens_;
  bool whole_;
  std::string& why_;
  size_t at_ = 0;
};

}  // namespace

Q3ScriptReader::Q3ScriptReader(Q3ScriptOpen open) : open_(std::move(open)) {
  defines_["__LINE__"].own = 1;
  defines_["__FILE__"].own = 2;
}

bool Q3ScriptReader::start(const std::string& path) {
  std::string text;
  if (!open_ || !open_(path, text)) return false;
  start_text(path, std::move(text));
  return true;
}

void Q3ScriptReader::start_text(const std::string& name, std::string text) {
  files_.clear();
  waiting_.clear();
  branches_.clear();
  skipping_ = 0;
  fault_.clear();
  if (const size_t end = text.find('\0'); end != std::string::npos) text.resize(end);
  files_.push_back({name, std::move(text)});
}

bool Q3ScriptReader::define(std::string_view line) {
  // The line read as a file of its own, whatever is being read set aside meanwhile.
  std::vector<File> files = std::exchange(files_, {});
  std::vector<Token> waiting = std::exchange(waiting_, {});
  std::vector<Branch> branches = std::exchange(branches_, {});
  const int32_t skipping = std::exchange(skipping_, 0);
  files_.push_back({"(define)", std::string(line)});
  const bool done = do_define();
  files_ = std::move(files);
  waiting_ = std::move(waiting);
  branches_ = std::move(branches);
  skipping_ = skipping;
  return done;
}

std::string Q3ScriptReader::where() const {
  if (files_.empty()) return "(nothing open)";
  return files_.back().name + ", line " + std::to_string(files_.back().line);
}

bool Q3ScriptReader::fail(const std::string& why) {
  if (fault_.empty()) fault_ = where() + ": " + why;
  return false;
}

// ---- the scanner ----

bool Q3ScriptReader::scan(File& f, Token& t) {
  t = Token{};
  const int32_t line0 = f.line;
  const size_t at0 = f.at;
  const std::string& s = f.text;
  for (;;) {
    while (f.at < s.size() && static_cast<signed char>(s[f.at]) <= ' ') {
      if (s[f.at] == '\n') ++f.line;
      ++f.at;
    }
    if (f.at + 1 >= s.size() || s[f.at] != '/' || (s[f.at + 1] != '/' && s[f.at + 1] != '*')) break;
    const bool to_line_end = s[f.at + 1] == '/';
    const size_t end = to_line_end ? s.find('\n', f.at) : s.find("*/", f.at + 2);
    const size_t stop = end == std::string::npos ? s.size() : end + (to_line_end ? 0 : 2);
    for (size_t i = f.at; i < stop; ++i) f.line += s[i] == '\n' ? 1 : 0;
    f.at = stop;
  }
  if (f.at >= s.size()) return false;
  t.line = f.line;
  t.lines_before = f.line - line0;
  t.spaced = f.at > at0;
  const char c = s[f.at];
  if (c == '"' || c == '\'') return scan_text(f, t, c);
  if (digit(c) || (c == '.' && f.at + 1 < s.size() && digit(s[f.at + 1]))) {
    scan_number(f, t);
    return true;
  }
  if (letter_or_under(c)) {
    t.kind = Kind::name;
    const size_t from = f.at;
    while (f.at < s.size() && (letter_or_under(s[f.at]) || digit(s[f.at]))) ++f.at;
    t.text = s.substr(from, f.at - from);
    return true;
  }
  for (const std::string_view m : kMarks) {
    if (s.compare(f.at, m.size(), m) == 0) {
      t.kind = Kind::mark;
      t.text = m;
      f.at += m.size();
      return true;
    }
  }
  return fail(std::string("can't read the character ") + c);
}

bool Q3ScriptReader::scan_text(File& f, Token& t, char quote) {
  t.kind = quote == '"' ? Kind::text : Kind::letter;
  const std::string& s = f.text;
  for (++f.at;;) {
    if (f.at >= s.size()) return fail("a text without its closing quote");
    const char c = s[f.at++];
    if (c == quote) return true;
    if (c == '\n') return fail("a text runs past the end of its line");
    if (c != '\\') {
      t.text += c;
      continue;
    }
    const char e = f.at < s.size() ? s[f.at++] : '\0';
    static constexpr std::string_view kFrom = "\\nrtvbfa'\"?", kTo = "\\\n\r\t\v\b\f\a'\"?";
    if (const size_t k = kFrom.find(e); k != std::string_view::npos && e != '\0') {
      t.text += kTo[k];
      continue;
    }
    // A code: hexadecimal after x, else decimal, at most 255.
    const bool hex = e == 'x';
    if (!hex && !digit(e)) return fail(std::string("an unknown escape \\") + e);
    int code = hex ? 0 : e - '0';
    for (int d = 0; f.at < s.size() &&
                    (d = hex ? hex_digit(s[f.at]) : (digit(s[f.at]) ? s[f.at] - '0' : -1)) >= 0;
         ++f.at)
      code = code < 256 ? code * (hex ? 16 : 10) + d : code;
    if (code > 255) {
      warnings_.push_back(where() + ": an escape's code past 255 is read as 255");
      code = 255;
    }
    t.text += static_cast<char>(code);
  }
}

void Q3ScriptReader::scan_number(File& f, Token& t) {
  t.kind = Kind::number;
  const std::string& s = f.text;
  const size_t from = f.at;
  const auto at = [&](size_t i) { return i < s.size() ? s[i] : '\0'; };
  int base = 10;
  if (at(f.at) == '0' && (at(f.at + 1) | 0x20) == 'x') base = 16;
  if (at(f.at) == '0' && (at(f.at + 1) | 0x20) == 'b') base = 2;
  uint64_t whole = 0;
  if (base != 10) {
    f.at += 2;
    for (int d = 0; (d = hex_digit(at(f.at))) >= 0 && d < base; ++f.at)
      whole = whole * static_cast<uint64_t>(base) + static_cast<uint64_t>(d);
    t.whole = static_cast<int64_t>(whole);
    t.value = static_cast<double>(whole);
  } else {
    // Digits and points; a leading 0 with no 8 or 9 is octal, a point makes a fraction (read up
    // to a second point).
    bool octal = at(f.at) == '0', points = false;
    double value = 0, scale = 0;
    uint64_t eights = 0;
    for (char c = at(f.at); digit(c) || c == '.'; c = at(++f.at)) {
      if (c == '.') {
        if (points) scale = -1;
        if (!points) scale = 10;
        points = true;
        continue;
      }
      if (c >= '8') octal = false;
      const auto d = static_cast<uint64_t>(c - '0');
      whole = whole * 10 + d;
      eights = eights * 8 + d;
      if (scale < 0) continue;
      if (scale == 0) value = value * 10 + static_cast<double>(d);
      if (scale > 0) {
        value += static_cast<double>(d) / scale;
        scale *= 10;
      }
    }
    t.fraction = points;
    if (points) {
      t.value = value;
      t.whole = static_cast<int64_t>(value);
    } else {
      const uint64_t w = octal ? eights : whole;
      t.whole = static_cast<int64_t>(w);
      t.value = static_cast<double>(w);
    }
  }
  t.text = s.substr(from, f.at - from);
  for (int i = 0; i < 2; ++i) {
    const char c = static_cast<char>(at(f.at) | 0x20);
    if (c == 'l' || (c == 'u' && !t.fraction)) ++f.at;
  }
}

// ---- reading ----

bool Q3ScriptReader::raw(Token& t) {
  if (!waiting_.empty()) {
    t = std::move(waiting_.back());
    waiting_.pop_back();
    return true;
  }
  while (!files_.empty()) {
    if (scan(files_.back(), t)) return true;
    if (!fault_.empty()) return false;
    const size_t file = files_.size() - 1;
    while (!branches_.empty() && branches_.back().file == file) {
      warnings_.push_back(where() + ": a branch without its #endif");
      skipping_ -= branches_.back().skips ? 1 : 0;
      branches_.pop_back();
    }
    if (files_.size() == 1) return false;
    files_.pop_back();
  }
  return false;
}

bool Q3ScriptReader::on_line(Token& t) {
  // A token on the line, or on the next one just after a \ that carries the line on.
  for (bool carried = false; raw(t);) {
    if (t.lines_before > (carried ? 1 : 0)) {
      waiting_.push_back(t);
      return false;
    }
    carried = is_mark(t, "\\");
    if (!carried) return true;
  }
  return false;
}

bool Q3ScriptReader::processed(Token& t) {
  for (;;) {
    if (!raw(t)) return false;
    if (is_mark(t, "#")) {
      if (!hash()) return false;
      continue;
    }
    if (is_mark(t, "$")) {
      if (!dollar()) return false;
      continue;
    }
    if (skipping_ > 0) continue;
    if (t.kind == Kind::name) {
      if (const auto d = defines_.find(t.text); d != defines_.end()) {
        if (!expand(t, d->second)) return false;
        continue;
      }
    }
    if (t.kind == Kind::text) {
      // Texts that follow one another are one text, defines between them worked out.
      for (Token more;;) {
        if (!processed(more)) {
          if (!fault_.empty()) return false;
          break;
        }
        if (more.kind != Kind::text) {
          waiting_.push_back(std::move(more));
          break;
        }
        t.text += more.text;
      }
    }
    return true;
  }
}

bool Q3ScriptReader::next(Token& out) {
  if (!fault_.empty()) return false;
  return processed(out);
}

void Q3ScriptReader::put_back(const Token& t) { waiting_.push_back(t); }

bool Q3ScriptReader::expect(std::string_view spelling) {
  Token t;
  if (!next(t)) return fail("expected " + std::string(spelling) + ", found the end");
  if (t.kind == Kind::text || t.kind == Kind::letter || t.text != spelling)
    return fail("expected " + std::string(spelling) + ", found " + written(t));
  return true;
}

bool Q3ScriptReader::take(std::string_view spelling) {
  Token t;
  if (!next(t)) return false;
  if (t.kind != Kind::text && t.kind != Kind::letter && t.text == spelling) return true;
  put_back(t);
  return false;
}

bool Q3ScriptReader::signed_number(Token& out) {
  if (!next(out)) return fail("expected a number, found the end");
  const bool minus = is_mark(out, "-");
  if (minus && !next(out)) return fail("expected a number after -, found the end");
  if (out.kind != Kind::number) return fail("expected a number, found " + written(out));
  if (minus) {
    out.value = -out.value;
    out.whole = static_cast<int64_t>(0 - static_cast<uint64_t>(out.whole));
  }
  return true;
}

// ---- defines ----

bool Q3ScriptReader::arguments(const Define& d, std::vector<std::vector<Token>>& args) {
  Token t;
  if (!raw(t) || !is_mark(t, "(")) return fail("a define with parameters used without them");
  args.assign(1, {});
  for (int depth = 0;;) {
    if (!raw(t)) return fail("a define's parameters run to the end");
    if (is_mark(t, ")") && depth-- == 0) break;
    if (is_mark(t, "(")) ++depth;
    if (is_mark(t, ",") && depth == 0) {
      args.emplace_back();
      continue;
    }
    args.back().push_back(t);
  }
  if (args.size() > d.params.size()) return fail("a define given more parameters than it takes");
  if (args.size() < d.params.size()) {
    warnings_.push_back(where() + ": a define given fewer parameters than it takes");
    args.resize(d.params.size());
  }
  return true;
}

bool Q3ScriptReader::expand(const Token& at, const Define& d) {
  if (d.own != 0) {
    Token t = at;
    t.kind = d.own == 1 ? Kind::number : Kind::name;
    t.text = d.own == 1 ? std::to_string(at.line) : files_.back().name;
    t.whole = d.own == 1 ? at.line : 0;
    t.value = static_cast<double>(t.whole);
    waiting_.push_back(std::move(t));
    return true;
  }
  std::vector<std::vector<Token>> args;
  if (!d.params.empty() && !arguments(d, args)) return false;
  const auto param = [&d](const Token& t) {
    for (size_t i = 0; t.kind == Kind::name && i < d.params.size(); ++i)
      if (d.params[i] == t.text) return static_cast<int>(i);
    return -1;
  };
  std::vector<Token> out;
  for (size_t i = 0; i < d.body.size(); ++i) {
    const Token& b = d.body[i];
    if (const int p = param(b); p >= 0) {
      out.insert(out.end(), args[static_cast<size_t>(p)].begin(),
                 args[static_cast<size_t>(p)].end());
      continue;
    }
    if (!is_mark(b, "#")) {
      out.push_back(b);
      continue;
    }
    const int p = i + 1 < d.body.size() ? param(d.body[i + 1]) : -1;
    if (p < 0) {
      warnings_.push_back(where() + ": a # in a define not before one of its parameters");
      continue;
    }
    Token quoted = b;
    quoted.kind = Kind::text;
    quoted.text.clear();
    for (const Token& a : args[static_cast<size_t>(p)]) quoted.text += written(a);
    out.push_back(std::move(quoted));
    ++i;
  }
  for (size_t i = 0; i + 2 < out.size();) {
    if (!is_mark(out[i + 1], "##")) {
      ++i;
      continue;
    }
    Token& a = out[i];
    const Token& b = out[i + 2];
    const bool names = a.kind == Kind::name && (b.kind == Kind::name || b.kind == Kind::number);
    if (!names && !(a.kind == Kind::text && b.kind == Kind::text))
      return fail("can't join " + written(a) + " with " + written(b));
    a.text += b.text;
    out.erase(out.begin() + static_cast<std::ptrdiff_t>(i) + 1,
              out.begin() + static_cast<std::ptrdiff_t>(i) + 3);
  }
  waiting_.insert(waiting_.end(), out.rbegin(), out.rend());
  return true;
}

// ---- directives ----

bool Q3ScriptReader::hash() {
  struct Row {
    std::string_view name;
    Directive run;
  };
  static constexpr std::array<Row, 11> kDirectives{{{"define", &Q3ScriptReader::do_define},
                                                    {"undef", &Q3ScriptReader::do_undef},
                                                    {"include", &Q3ScriptReader::do_include},
                                                    {"if", &Q3ScriptReader::do_if},
                                                    {"ifdef", &Q3ScriptReader::do_ifdef},
                                                    {"ifndef", &Q3ScriptReader::do_ifndef},
                                                    {"elif", &Q3ScriptReader::do_elif},
                                                    {"else", &Q3ScriptReader::do_else},
                                                    {"endif", &Q3ScriptReader::do_endif},
                                                    {"error", &Q3ScriptReader::do_error},
                                                    {"pragma", &Q3ScriptReader::do_pragma}}};
  Token name;
  if (!raw(name)) return fail("a # with nothing after it");
  if (name.lines_before > 0) return fail("a # at the end of its line");
  for (const Row& r : kDirectives)
    if (name.kind == Kind::name && r.name == name.text) return (this->*r.run)();
  return fail("an unknown directive #" + written(name));
}

bool Q3ScriptReader::dollar() {
  Token name;
  if (!raw(name)) return fail("a $ with nothing after it");
  if (name.lines_before > 0) return fail("a $ at the end of its line");
  const bool whole = name.text == "evalint";
  if (name.kind != Kind::name || (!whole && name.text != "evalfloat"))
    return fail("an unknown directive $" + written(name));
  std::vector<Token> sum;
  int64_t i = 0;
  double f = 0;
  if (!collect_sum(false, sum) || !sum_value(sum, whole, i, f)) return false;
  hand_number(whole, i, f);
  return true;
}

bool Q3ScriptReader::collect_sum(bool to_line_end, std::vector<Token>& sum) {
  Token t;
  if (!to_line_end && !raw(t)) return fail("a $ sum without its (");
  const auto more = [&] { return to_line_end ? on_line(t) : raw(t); };
  if (!more()) return fail("a sum with nothing in it");
  bool after_defined = false;
  int depth = 1;
  do {
    if (t.kind == Kind::name && after_defined) {
      // The name's answer stands in its place.
      after_defined = false;
      const bool known = defines_.count(t.text) != 0;
      t.kind = Kind::number;
      t.whole = known ? 1 : 0;
      t.value = known ? 1 : 0;
      sum.push_back(t);
    } else if (t.kind == Kind::name && t.text == "defined") {
      after_defined = true;
      sum.push_back(t);
    } else if (t.kind == Kind::name) {
      const auto d = defines_.find(t.text);
      if (d == defines_.end()) return fail("can't work out " + t.text + ", it is not defined");
      if (!expand(t, d->second)) return false;
    } else if (t.kind == Kind::number || t.kind == Kind::mark) {
      if (!to_line_end && is_mark(t, "(")) ++depth;
      if (!to_line_end && is_mark(t, ")") && --depth <= 0) break;
      sum.push_back(t);
    } else {
      return fail("can't work out " + written(t));
    }
  } while (more());
  return fault_.empty();
}

bool Q3ScriptReader::sum_value(const std::vector<Token>& sum, bool whole, int64_t& i, double& f) {
  std::string why;
  Sum::Value v;
  if (!Sum(sum, whole, why).all(v)) return fail(why);
  i = v.i;
  f = v.f;
  return true;
}

void Q3ScriptReader::hand_number(bool whole, int64_t i, double f) {
  const bool minus = whole ? i < 0 : f < 0;
  Token n;
  n.kind = Kind::number;
  n.line = files_.empty() ? 0 : files_.back().line;
  if (whole) {
    n.whole = minus ? static_cast<int64_t>(0 - static_cast<uint64_t>(i)) : i;
    n.value = static_cast<double>(n.whole);
    n.text = std::to_string(n.whole);
  } else {
    n.value = minus ? -f : f;
    n.whole = static_cast<int64_t>(n.value);
    n.fraction = true;
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), "%1.2f", n.value);
    n.text = text.data();
  }
  waiting_.push_back(std::move(n));
  if (minus) {
    Token m;
    m.kind = Kind::mark;
    m.text = "-";
    m.line = waiting_.back().line;
    waiting_.push_back(std::move(m));
  }
}

void Q3ScriptReader::open_branch(bool holds, bool last) {
  branches_.push_back({files_.size() - 1, !holds, holds, last});
  skipping_ += holds ? 0 : 1;
}

bool Q3ScriptReader::close_branch(bool& was_last) {
  if (branches_.empty() || branches_.back().file != files_.size() - 1) return false;
  was_last = branches_.back().last;
  skipping_ -= branches_.back().skips ? 1 : 0;
  branches_.pop_back();
  return true;
}

bool Q3ScriptReader::do_define() {
  if (skipping_ > 0) return true;
  Token name;
  if (!on_line(name)) return fail("#define without a name");
  if (name.kind != Kind::name) return fail("#define wants a name, found " + written(name));
  if (const auto old = defines_.find(name.text); old != defines_.end()) {
    if (old->second.own != 0) return fail("can't define " + name.text + " again");
    warnings_.push_back(where() + ": " + name.text + " defined again");
    defines_.erase(old);
  }
  Define d;
  Token t;
  bool more = on_line(t);
  if (more && !t.spaced && is_mark(t, "(")) {
    for (Token p, sep;;) {
      if (!on_line(p) || p.kind != Kind::name) return fail("a define's parameter is not a name");
      for (const std::string& q : d.params)
        if (q == p.text) return fail("a define's parameter named twice: " + p.text);
      d.params.push_back(p.text);
      if (!on_line(sep)) return fail("a define's parameters without their )");
      if (is_mark(sep, ")")) break;
      if (!is_mark(sep, ",")) return fail("a define's parameters not split by commas");
    }
    more = on_line(t);
  }
  for (; more; more = on_line(t)) {
    if (t.kind == Kind::name && t.text == name.text) {
      warnings_.push_back(where() + ": " + name.text + " left out of its own define");
      continue;
    }
    t.lines_before = 0;
    t.spaced = false;
    d.body.push_back(std::move(t));
  }
  if (!fault_.empty()) return false;
  if (!d.body.empty() && (is_mark(d.body.front(), "##") || is_mark(d.body.back(), "##")))
    return fail("a define that starts or ends with ##");
  defines_[name.text] = std::move(d);
  return true;
}

bool Q3ScriptReader::do_undef() {
  if (skipping_ > 0) return true;
  Token name;
  if (!on_line(name) || name.kind != Kind::name) return fail("#undef wants a name");
  const auto d = defines_.find(name.text);
  if (d != defines_.end() && d->second.own != 0)
    warnings_.push_back(where() + ": " + name.text + " can't be undefined");
  else if (d != defines_.end())
    defines_.erase(d);
  return true;
}

bool Q3ScriptReader::do_include() {
  if (skipping_ > 0) return true;
  Token t;
  if (!raw(t) || t.lines_before > 0) return fail("#include without a file");
  std::string path;
  if (t.kind == Kind::text) {
    path = t.text;
  } else if (is_mark(t, "<")) {
    while (on_line(t) && !is_mark(t, ">")) path += written(t);
    if (!is_mark(t, ">")) warnings_.push_back(where() + ": #include without its >");
  } else {
    return fail("#include wants a file, found " + written(t));
  }
  std::string clean;
  for (const char c : path) {
    const char sep = c == '\\' ? '/' : c;
    if (sep != '/' || clean.empty() || clean.back() != '/') clean += sep;
  }
  if (clean.empty()) return fail("#include without a file");
  for (const File& f : files_) {
    if (same_name(f.name, clean)) {
      warnings_.push_back(where() + ": " + clean + " includes itself, left out");
      return true;
    }
  }
  std::string text;
  if (!open_ || !open_(clean, text)) return fail("the file " + clean + " is not there");
  if (const size_t end = text.find('\0'); end != std::string::npos) text.resize(end);
  files_.push_back({clean, std::move(text)});
  return true;
}

bool Q3ScriptReader::do_if() {
  std::vector<Token> sum;
  int64_t i = 0;
  double f = 0;
  if (!collect_sum(true, sum) || !sum_value(sum, true, i, f)) return false;
  open_branch(i != 0, false);
  return true;
}

bool Q3ScriptReader::do_ifdef() {
  Token name;
  if (!on_line(name) || name.kind != Kind::name) return fail("#ifdef wants a name");
  open_branch(defines_.count(name.text) != 0, false);
  return true;
}

bool Q3ScriptReader::do_ifndef() {
  Token name;
  if (!on_line(name) || name.kind != Kind::name) return fail("#ifndef wants a name");
  open_branch(defines_.count(name.text) == 0, false);
  return true;
}

bool Q3ScriptReader::do_elif() {
  if (branches_.empty() || branches_.back().file != files_.size() - 1 || branches_.back().last)
    return fail("an #elif out of place");
  const bool taken = branches_.back().taken;
  bool last = false;
  close_branch(last);
  std::vector<Token> sum;
  int64_t i = 0;
  double f = 0;
  if (!collect_sum(true, sum) || !sum_value(sum, true, i, f)) return false;
  open_branch(!taken && i != 0, false);
  branches_.back().taken = taken || i != 0;
  return true;
}

bool Q3ScriptReader::do_else() {
  if (branches_.empty() || branches_.back().file != files_.size() - 1 || branches_.back().last)
    return fail("an #else out of place");
  const bool taken = branches_.back().taken;
  bool last = false;
  close_branch(last);
  open_branch(!taken, true);
  return true;
}

bool Q3ScriptReader::do_endif() {
  bool last = false;
  return close_branch(last) || fail("an #endif out of place");
}

bool Q3ScriptReader::do_error() {
  Token t;
  raw(t);
  return fail("#error " + written(t));
}

bool Q3ScriptReader::do_pragma() {
  warnings_.push_back(where() + ": #pragma is not read");
  Token t;
  while (on_line(t)) {
  }
  return fault_.empty();
}

}  // namespace shooters_edge::server
