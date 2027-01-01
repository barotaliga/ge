// A config file's scopes, defined.
//
// ge:summary Scopes in a config defined: the scan, the text with them settled
// ge:keywords scope scope_parts text_for with_scopes_settled
// ge:skill console
// ge:test tests/console_scope_test.cpp
#include "console/scope.hpp"

#include <algorithm>
#include <utility>

#include "console/lex.hpp"

namespace ge::console {

namespace {

bool blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }
bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

std::string lowered(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// A game's name, a mod's folder: a letter, then letters, digits, _ . and -.
bool scope_name(const std::string& s) {
  return !s.empty() && letter(s[0]) && std::ranges::all_of(s, [](char c) {
    return letter(c) || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
  });
}

// The names of `scope <name>...`; false when `command` is something else.
bool opens_scope(std::string_view command, std::vector<std::string>& names) {
  std::vector<std::string> w = tokenize(command);
  if (w.size() < 2 || lowered(w[0]) != "scope") return false;
  names.clear();
  for (size_t i = 1; i < w.size(); i++) {
    if (!scope_name(w[i])) return false;
    names.push_back(lowered(std::move(w[i])));
  }
  return true;
}

// One level of braces: whose its lines are, and the open scope among them.
struct Level {
  std::vector<std::string> block, open;
  bool opened = false;
  const std::vector<std::string>& now() const { return opened ? open : block; }
};

struct Scan {
  std::string_view text;
  std::vector<ScopePart> out;
  std::vector<Level> levels{1};
  size_t from = 0;  // where the command being read began
  int line = 1, start = 1;
  bool fresh_open = false;  // the last part opened a scope, and a `{` may still follow
  Level before;             // the level as it was before that

  bool trim(size_t& a, size_t& b) const {
    while (a < b && (blank(text[a]) || text[a] == '\n')) a++;
    while (b > a && (blank(text[b - 1]) || text[b - 1] == '\n')) b--;
    return b > a;
  }
  bool any_open() const {
    return std::ranges::any_of(levels, [](const Level& l) { return l.opened; });
  }
  void mark(size_t a, size_t b, int at, std::vector<std::string> names, bool open) {
    out.push_back({a, b, at, std::move(names), true, open});
  }
  // The command that ends at `to`.
  void end(size_t to) {
    size_t a = from, b = to;
    if (!trim(a, b)) return;
    const std::string_view command = text.substr(a, b - a);
    fresh_open = false;
    std::vector<std::string> names;
    Level& l = levels.back();
    if (opens_scope(command, names)) {
      before = l;
      l.open = names;
      l.opened = true;
      fresh_open = true;
      mark(a, b, start, std::move(names), true);
    } else if (lowered(std::string(command)) == "scope" && l.opened) {
      l.opened = false;
      mark(a, b, start, {}, false);
    } else {
      out.push_back({a, b, start, l.now(), false, any_open()});
    }
  }
  // A `{` written as a word at `i`: whether it opens a scope.
  bool brace(size_t i) {
    size_t a = from, b = i;
    std::vector<std::string> names;
    if (trim(a, b)) {
      if (!opens_scope(text.substr(a, b - a), names)) return false;
    } else if (fresh_open) {  // it was said on the line above
      names = levels.back().open;
      levels.back() = before;
      out.back().open = false;
      a = i;
    } else {
      return false;
    }
    fresh_open = false;
    mark(a, i + 1, a == i ? line : start, names, false);
    levels.push_back({std::move(names), {}, false});
    return true;
  }
};

}  // namespace

bool may_have_scopes(std::string_view text) {
  constexpr std::string_view kWord = "scope";
  return !std::ranges::search(text, kWord, [](char a, char b) {
            return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
          }).empty();
}

std::vector<ScopePart> scope_parts(std::string_view text) {
  Scan s;
  s.text = text;
  bool quoted = false, empty = true;  // nothing of the command read yet
  int depth = 0;                      // the blocks open in this command
  for (size_t i = 0; i < text.size(); i++) {
    const char c = text[i];
    if (c == '\n') {
      quoted = false;
      if (depth == 0) {
        s.end(i);
        s.from = i + 1;
        empty = true;
      }
      s.line++;
      continue;
    }
    if (empty && !blank(c)) {
      s.start = s.line;
      empty = false;
    }
    if (c == '"') quoted = !quoted;
    if (quoted) continue;
    if (c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
      const size_t stop = std::min(text.find('\n', i), text.size());
      if (depth == 0) {  // the comment is no part of the command
        s.end(i);
        s.from = stop;
      }
      i = stop - 1;
      continue;
    }
    bool begins = false;  // a new command begins after this byte
    if ((c == '{' || c == '}') && brace_word(text, i)) {
      if (c == '{') {
        begins = depth == 0 && s.brace(i);
        if (!begins) depth++;
      } else if (depth > 0) {
        depth--;
      } else if (s.levels.size() > 1) {
        s.end(i);
        s.levels.pop_back();
        s.mark(i, i + 1, s.line, {}, false);
        s.fresh_open = false;
        begins = true;
      }
    } else if (c == ';' && depth == 0) {
      s.end(i);
      begins = true;
    }
    if (begins) {
      s.from = i + 1;
      empty = true;
    }
  }
  s.end(text.size());
  return std::move(s.out);
}

size_t end_for_all(std::string_view text) {
  if (!may_have_scopes(text)) return text.size();
  size_t at = text.size();
  bool open = false;
  for (const ScopePart& p : scope_parts(text)) {
    if (p.open && !open) {
      const size_t before = p.from == 0 ? std::string_view::npos : text.rfind('\n', p.from - 1);
      at = before == std::string_view::npos ? 0 : before + 1;
    }
    open = p.open;
  }
  return open ? at : text.size();
}

std::string with_scopes_settled(std::string_view text,
                                const std::function<std::string(const ScopePart&)>& change) {
  std::string out;
  out.reserve(text.size() + 64);
  size_t at = 0;
  for (const ScopePart& p : scope_parts(text)) {
    out += text.substr(at, p.from - at);
    at = p.to;
    const std::string_view was = text.substr(p.from, p.to - p.from);
    const std::string now = p.mark ? std::string() : change(p);
    out += now;
    // What is taken out leaves its line ends, so later lines keep their numbers; a brace on a
    // line with commands leaves a `;`, so they stay apart.
    if (p.mark) out += ';';
    if (now.empty()) out.append(static_cast<size_t>(std::ranges::count(was, '\n')), '\n');
  }
  out += text.substr(at);
  return out;
}

std::string text_for(std::string_view text, const std::function<bool(const std::string&)>& mine) {
  if (!may_have_scopes(text)) return std::string(text);
  return with_scopes_settled(text, [&](const ScopePart& p) {
    return p.names.empty() || std::ranges::any_of(p.names, mine)
               ? std::string(text.substr(p.from, p.to - p.from))
               : std::string();
  });
}

}  // namespace ge::console
