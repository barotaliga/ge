// The lexer's scanner (lexer.hpp).
//
// ge:summary The QC lexer's scanner: comments, literals, escapes, punctuation, $ and # lines
// ge:keywords qc lexer scanner frame-macro strtof preprocessor include conditional escape
// ge:skill quakec
// ge:test tests/quakec_qc_compile_test.cpp
#include "quakec/qc_lexer.hpp"

#include <cstdlib>
#include <map>
#include <utility>

namespace ge::quakec {

namespace {

bool is_name_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_name_char(char c) { return is_name_start(c) || is_digit(c); }

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v'; }

// The worth of one written digit in a number of `radix` (10 or 16, either case of letter), or -1
// when the character is no digit of that radix.
int digit_worth(char c, int radix) {
  constexpr std::string_view kDigits = "0123456789abcdef";
  const char lower = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
  const size_t at = kDigits.find(lower);
  return at != std::string_view::npos && static_cast<int>(at) < radix ? static_cast<int>(at) : -1;
}

// An escape that names one byte by its letter (the toggles, the digits and the numeric forms are
// read in `string_literal`); -1 when the letter names none.
int escape_byte(char e) {
  switch (e) {
    case 'n':
      return 10;
    case 't':
      return 9;
    case 'r':
      return 13;
    case 'a':
      return 7;
    case 'v':
      return 11;
    case 'f':
      return 12;
    case '"':
      return '"';
    case '\'':
      return '\'';
    case '\\':
      return '\\';
    case '[':
      return 16;  // the console's brackets
    case ']':
      return 17;
    case '.':
      return 28;  // the middle dot
    case '<':
      return 29;  // the bar's ends and middle
    case '-':
      return 30;
    case '>':
      return 31;
    case '(':
      return 128;  // the slider's ends and middle
    case '=':
      return 129;
    case ')':
      return 130;
    default:
      return -1;
  }
}

constexpr int kMaxIncludeDepth = 32;

// One open conditional: whether its lines are kept, and where it opened.
struct Cond {
  bool taking = true;  // this branch's lines are kept (its parents' too)
  bool parent = true;  // the lines around the conditional are kept
  bool had_else = false;
  int line = 0;
};

struct Scanner {
  std::string_view s;
  size_t i = 0;
  int line = 1;
  bool line_start = true;  // only whitespace since the last newline
  std::map<std::string, float, std::less<>> frames;
  float next_frame = 0;
  Lexed* out = nullptr;
  int file = 0;  // this file's index in out->files
  Preprocessor* pre = nullptr;
  int depth = 0;  // includes open above this file
  std::vector<Cond> conds;

  char at(size_t k = 0) const { return i + k < s.size() ? s[i + k] : '\0'; }

  void error(std::string m) { out->errors.push_back({line, std::move(m), file}); }

  bool taking() const { return conds.empty() || conds.back().taking; }

  void skip_space() {
    for (;;) {
      const char c = at();
      if (c == '\n') {
        ++line;
        ++i;
        line_start = true;
      } else if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
        ++i;
      } else if (c == '/' && at(1) == '/') {
        while (i < s.size() && at() != '\n') ++i;
      } else if (c == '/' && at(1) == '*') {
        const int opened = line;
        i += 2;
        while (i < s.size() && !(at() == '*' && at(1) == '/')) {
          if (at() == '\n') ++line;
          ++i;
        }
        if (i >= s.size()) {
          error("the comment opened on line " + std::to_string(opened) +
                " is never closed: add */");
          return;
        }
        i += 2;
      } else {
        return;
      }
    }
  }

  std::string word() {
    const size_t b = i;
    while (is_name_char(at())) ++i;
    return std::string(s.substr(b, i - b));
  }

  // A float literal at i: digits, an optional point and digits, an optional exponent.
  bool number(float& v) {
    const size_t b = i;
    if (at() == '-') ++i;
    while (is_digit(at())) ++i;
    if (at() == '.') {
      ++i;
      while (is_digit(at())) ++i;
    }
    if ((at() == 'e' || at() == 'E') &&
        (is_digit(at(1)) || ((at(1) == '-' || at(1) == '+') && is_digit(at(2))))) {
      i += 2;
      while (is_digit(at())) ++i;
    }
    const std::string text(s.substr(b, i - b));
    if (text.empty() || text == "-" || text == "." || text == "-.") return false;
    v = std::strtof(text.c_str(), nullptr);
    return true;
  }

  // A `$` line: `$frame a b c` names frames, `$framevalue N` restarts the count, the rest of the
  // model-description lines are read and ignored.
  void directive() {
    ++i;
    const std::string what = word();
    auto rest_words = [&] {
      std::vector<std::string> words;
      for (;;) {
        while (at() == ' ' || at() == '\t' || at() == '\r') ++i;
        if (at() == '\n' || at() == '\0' || (at() == '/' && at(1) == '/')) break;
        const size_t b = i;
        while (at() != ' ' && at() != '\t' && at() != '\r' && at() != '\n' && at() != '\0') ++i;
        words.emplace_back(s.substr(b, i - b));
      }
      while (at() != '\n' && at() != '\0') ++i;
      return words;
    };
    const std::vector<std::string> words = rest_words();
    if (what == "frame") {
      for (const std::string& w : words) frames[w] = next_frame++;
    } else if (what == "framevalue") {
      if (words.empty()) {
        error("$framevalue needs a number: $framevalue 10");
      } else {
        next_frame = std::strtof(words[0].c_str(), nullptr);
      }
    } else if (what != "cd" && what != "origin" && what != "base" && what != "skin" &&
               what != "flags" && what != "scale" && what != "modelname" && what != "spritename" &&
               what != "type" && what != "load" && what != "flush") {
      error("unknown model-description line $" + what +
            ": the known ones are $frame, $framevalue, $cd, $origin, $base, $skin, $flags, "
            "$scale and $modelname");
    }
  }

  // After a mistake in a string: the rest of it up to its closing quote (or the line's end).
  void drop_string() {
    while (at() != '"' && at() != '\n' && at() != '\0') i += at() == '\\' && at(1) != '\n' ? 2 : 1;
    if (at() == '"') ++i;
  }

  void string_literal(Token& t) {
    for (;;) {
      ++i;                // the opening quote
      bool high = false;  // `\s` or `\b` toggled: plain characters get 128 added
      for (;;) {
        const char c = at();
        if (c == '\0' || c == '\n') {
          error("a string is not closed on its line: add the closing \"");
          return;
        }
        ++i;
        if (c == '"') break;
        if (c != '\\') {
          const auto u = static_cast<unsigned char>(c);
          t.text += static_cast<char>(high && u < 128 ? u + 128 : u);
          continue;
        }
        const char e = at();
        ++i;
        if (e == 's' || e == 'b') {
          high = !high;
        } else if (e >= '0' && e <= '9') {
          t.text += static_cast<char>(18 + (e - '0'));
        } else if (e == '{') {
          int base = 10;
          if (at() == 'x') {
            base = 16;
            ++i;
          }
          int n = 0;
          int digits = 0;
          for (; at() != '}' && at() != '\0' && at() != '\n'; ++i, ++digits) {
            const int d = digit_worth(at(), base);
            if (d < 0) {
              error(std::string("a character code \\{...} holds ") +
                    (base == 16 ? "hexadecimal digits after x: \\{x87}" : "a number: \\{135}"));
              drop_string();
              return;
            }
            n = n * base + d;
          }
          if (at() != '}' || digits == 0 || n > 255) {
            error("a character code is \\{N} with N from 0 to 255: \\{135} or \\{x87}");
            drop_string();
            return;
          }
          ++i;
          t.text += static_cast<char>(n);
        } else if (e == 'x' && digit_worth(at(), 16) >= 0) {
          int n = digit_worth(at(), 16);
          ++i;
          if (digit_worth(at(), 16) >= 0) {
            n = n * 16 + digit_worth(at(), 16);
            ++i;
          }
          t.text += static_cast<char>(n);
        } else if (const int b = escape_byte(e); b >= 0) {
          t.text += static_cast<char>(b);
        } else {
          error(std::string("unknown escape \\") +
                (e == '\0' || e == '\n' ? std::string() : std::string(1, e)) +
                " in a string: the escapes are \\n \\t \\r \\a \\v \\f \\\" \\' \\\\ \\s \\b, "
                "\\0 to \\9, \\[ \\] \\. \\< \\- \\> \\( \\= \\), \\{N} and \\xHH");
          drop_string();
          return;
        }
      }
      // Adjacent literals are one string.
      const size_t save_i = i;
      const int save_line = line;
      skip_space();
      if (at() != '"') {
        i = save_i;
        line = save_line;
        return;
      }
    }
  }

  void vector_literal(Token& t) {
    ++i;
    for (int k = 0; k < 3; ++k) {
      while (at() == ' ' || at() == '\t') ++i;
      if (!number(t.vec[size_t(k)])) {
        error("a vector literal is three numbers in single quotes: '0 0 1'");
        return;
      }
    }
    while (at() == ' ' || at() == '\t') ++i;
    if (at() != '\'') {
      error("a vector literal is three numbers in single quotes: '0 0 1'");
      return;
    }
    ++i;
  }

  // The rest of a directive's line: its words, up to a `//` comment or the line's end.
  std::vector<std::string> line_words() {
    std::vector<std::string> words;
    for (;;) {
      while (is_space(at())) ++i;
      if (at() == '\n' || at() == '\0' || (at() == '/' && (at(1) == '/' || at(1) == '*'))) break;
      const size_t b = i;
      if (at() == '"') {  // a quoted name is one word, spaces and all
        ++i;
        while (at() != '"' && at() != '\n' && at() != '\0') ++i;
        if (at() == '"') ++i;
      } else {
        while (!is_space(at()) && at() != '\n' && at() != '\0') ++i;
      }
      words.emplace_back(s.substr(b, i - b));
    }
    while (at() != '\n' && at() != '\0') ++i;
    return words;
  }

  // An `#include`d file lexed in place: its tokens go into the same list, its errors too.
  void include(const std::string& quoted) {
    if (quoted.size() < 3 || !((quoted.front() == '"' && quoted.back() == '"') ||
                               (quoted.front() == '<' && quoted.back() == '>'))) {
      error("#include names a file in quotes: #include \"defs.qc\"");
      return;
    }
    const std::string name =
        include_path(out->files[size_t(file)], quoted.substr(1, quoted.size() - 2));
    if (depth + 1 > kMaxIncludeDepth) {
      error("#include \"" + name + "\" is " + std::to_string(kMaxIncludeDepth) +
            " files deep: a file includes itself; guard it with #ifndef");
      return;
    }
    std::string text;
    if (pre == nullptr || !pre->read || !pre->read(name, text)) {
      error("#include cannot read \"" + name + "\" (resolved from the including file's folder)");
      return;
    }
    Scanner sub;
    sub.s = text;
    sub.out = out;
    sub.pre = pre;
    sub.depth = depth + 1;
    sub.file = static_cast<int>(out->files.size());
    out->files.push_back(name);
    sub.run(false);
  }

  // A `#` line (the `#` and its word at i).
  void hash_line() {
    const int at_line = line;
    ++i;
    while (is_space(at())) ++i;
    const std::string what = word();
    const std::vector<std::string> words = line_words();
    const std::string arg = words.empty() ? std::string() : words[0];
    auto need_name = [&] {
      if (!arg.empty()) return true;
      error("#" + what + " needs a name: #" + what + " NAME");
      return false;
    };
    if (what == "ifdef" || what == "ifndef") {
      if (!need_name()) return;
      const bool def = pre != nullptr && pre->defined.contains(arg);
      const bool parent = taking();
      conds.push_back({parent && (what == "ifdef" ? def : !def), parent, false, at_line});
    } else if (what == "else") {
      if (conds.empty() || conds.back().had_else) {
        error(conds.empty() ? "#else without #ifdef or #ifndef" : "a second #else in one #ifdef");
        return;
      }
      Cond& c = conds.back();
      c.had_else = true;
      c.taking = c.parent && !c.taking;
    } else if (what == "endif") {
      if (conds.empty()) {
        error("#endif without #ifdef or #ifndef");
        return;
      }
      conds.pop_back();
    } else if (what == "if" || what == "elif") {
      error("#" + what +
            " with an expression is not read: test a name with #ifdef NAME or "
            "#ifndef NAME, and #else");
      if (what == "if") conds.push_back({false, taking(), false, at_line});  // its #endif balances
    } else if (!taking()) {
      return;  // the rest act only where the lines are kept
    } else if (what == "define") {
      if (need_name() && pre != nullptr) pre->defined.insert(arg);
    } else if (what == "undef") {
      if (need_name() && pre != nullptr) pre->defined.erase(arg);
    } else if (what == "include") {
      include(arg);
    } else if (what == "pragma") {
      // read and ignored
    } else if (what == "error") {
      std::string text;
      for (const std::string& w : words) text += (text.empty() ? "" : " ") + w;
      error("#error " + text);
    } else {
      error("unknown directive #" + what +
            ": the known ones are #include, #define, #undef, #ifdef, #ifndef, #else, #endif, "
            "#pragma and #error");
    }
  }

  // Whether i stands on a directive: `#` then (after blanks) a letter.
  bool at_hash_word() const {
    if (at() != '#') return false;
    size_t k = 1;
    while (is_space(at(k))) ++k;
    return is_name_start(at(k));
  }

  void run(bool top = true) {
    static constexpr std::string_view kThree[] = {"..."};
    static constexpr std::string_view kTwo[] = {"==", "!=", "<=", ">=", "&&",
                                                "||", "+=", "-=", "*=", "/="};
    for (;;) {
      skip_space();
      const bool first_on_line = line_start;
      line_start = false;
      Token t;
      t.line = line;
      t.file = file;
      const char c = at();
      if (c == '\0') {
        if (!conds.empty()) {
          line = conds.back().line;
          error("the #ifdef or #ifndef on line " + std::to_string(line) +
                " is never closed: add #endif");
        }
        if (top) out->tokens.push_back(t);
        return;
      }
      if (first_on_line && at_hash_word()) {
        hash_line();
        continue;
      }
      if (!taking()) {  // a dropped line: skipped as text, a block comment in it to its end
        while (at() != '\n' && at() != '\0') {
          if (at() == '/' && (at(1) == '*' || at(1) == '/')) break;  // skip_space reads it
          ++i;
        }
        continue;
      }
      if (c == '$' && first_on_line) {
        directive();
        line_start = false;
        continue;
      }
      if (c == '$') {
        ++i;
        const std::string name = word();
        const auto it = frames.find(name);
        if (it == frames.end()) {
          std::string what = "unknown frame $" + name;
          what += ": declare it with $frame ";
          what += name;
          error(what);
        }
        t.kind = Tok::number;
        t.number = it == frames.end() ? 0 : it->second;
      } else if (is_name_start(c)) {
        t.kind = Tok::name;
        t.text = word();
      } else if (is_digit(c) || (c == '.' && is_digit(at(1)))) {
        t.kind = Tok::number;
        number(t.number);
      } else if (c == '"') {
        t.kind = Tok::string;
        string_literal(t);
      } else if (c == '\'') {
        t.kind = Tok::vector;
        vector_literal(t);
      } else {
        t.kind = Tok::punct;
        for (std::string_view p : kThree) {
          if (s.substr(i, p.size()) == p) t.text = p;
        }
        if (t.text.empty()) {
          for (std::string_view p : kTwo) {
            if (s.substr(i, p.size()) == p) t.text = p;
          }
        }
        if (t.text.empty()) {
          static constexpr std::string_view kOne = "{}()[];,.=+-*/<>!&|#:";
          if (kOne.find(c) == std::string_view::npos) {
            error(std::string("unexpected character '") + c + "'");
            ++i;
            continue;
          }
          t.text = std::string(1, c);
        }
        i += t.text.size();
      }
      out->tokens.push_back(std::move(t));
    }
  }
};

}  // namespace

std::string include_path(std::string_view from, std::string_view name) {
  std::vector<std::string> parts;
  auto add = [&](std::string_view path) {
    size_t b = 0;
    while (b <= path.size()) {
      size_t e = path.find('/', b);
      if (e == std::string_view::npos) e = path.size();
      const std::string_view part = path.substr(b, e - b);
      if (part == "..") {
        if (!parts.empty() && parts.back() != "..") {
          parts.pop_back();
        } else {
          parts.emplace_back(part);
        }
      } else if (!part.empty() && part != ".") {
        parts.emplace_back(part);
      }
      b = e + 1;
    }
  };
  if (const size_t slash = from.rfind('/'); slash != std::string_view::npos) {
    add(from.substr(0, slash));
  }
  add(name);
  std::string out;
  for (const std::string& p : parts) out += (out.empty() ? "" : "/") + p;
  return out;
}

Lexed lex_file(std::string_view text, std::string_view name, Preprocessor* pre) {
  Lexed out;
  out.files.emplace_back(name);
  Scanner sc;
  sc.s = text;
  sc.out = &out;
  sc.pre = pre;
  sc.run();
  return out;
}

}  // namespace ge::quakec
