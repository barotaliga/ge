// The reader behind reach.hpp: the text as tokens, split into module-scope declarations by their
// keyword and their braces or semicolon, each one's mentions resolved to declarations, and the
// walk from an entry over them.
//
// ge:summary Splits WGSL into module-scope declarations and walks what an entry point reaches
// ge:keywords shader wgsl tokens declarations attributes group binding uses walk closure pruned
// ge:skill gpu
// ge:test tests/shader_reach_test.cpp
#include "shader/reach.hpp"

#include <algorithm>
#include <cstdlib>
#include <unordered_map>

namespace ge::shader {

namespace {

struct Token {
  enum Kind : uint8_t { name, number, mark } kind;
  size_t begin, end;
};

bool is_name_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }

std::vector<Token> tokens_of(std::string_view t) {
  std::vector<Token> out;
  size_t i = 0;
  while (i < t.size()) {
    const char c = t[i];
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      ++i;
    } else if (c == '/' && i + 1 < t.size() && t[i + 1] == '/') {
      while (i < t.size() && t[i] != '\n') ++i;
    } else if (c == '/' && i + 1 < t.size() && t[i + 1] == '*') {
      int depth = 1;  // block comments nest
      i += 2;
      while (i < t.size() && depth > 0) {
        if (t[i] == '/' && i + 1 < t.size() && t[i + 1] == '*') {
          ++depth;
          i += 2;
        } else if (t[i] == '*' && i + 1 < t.size() && t[i + 1] == '/') {
          --depth;
          i += 2;
        } else {
          ++i;
        }
      }
    } else if (is_name_start(c)) {
      const size_t b = i;
      while (i < t.size() && (is_name_start(t[i]) || is_digit(t[i]))) ++i;
      out.push_back({Token::name, b, i});
    } else if (is_digit(c) || (c == '.' && i + 1 < t.size() && is_digit(t[i + 1]))) {
      // A number with its suffix and exponent (1.5e-3f, 0x1Fu) is one token, so no letter of it
      // reads as a name.
      const size_t b = i;
      const bool hex = t.substr(b, 2) == "0x" || t.substr(b, 2) == "0X";
      auto exponent_sign = [&](size_t k) {
        if (t[k] != '+' && t[k] != '-') return false;
        const char prev = t[k - 1];
        return hex ? (prev == 'p' || prev == 'P') : (prev == 'e' || prev == 'E');
      };
      while (i < t.size() &&
             (is_name_start(t[i]) || is_digit(t[i]) || t[i] == '.' || exponent_sign(i)))
        ++i;
      out.push_back({Token::number, b, i});
    } else {
      out.push_back({Token::mark, i, i + 1});
      ++i;
    }
  }
  return out;
}

struct Reader {
  std::string_view text;
  std::vector<Token> toks;
  Module m;
  std::vector<std::vector<size_t>> mentions;  // a declaration's name tokens, before resolving

  std::string_view word(size_t i) const {
    return i < toks.size() ? text.substr(toks[i].begin, toks[i].end - toks[i].begin)
                           : std::string_view();
  }
  bool is(size_t i, char c) const {
    return i < toks.size() && toks[i].kind == Token::mark && text[toks[i].begin] == c;
  }
  // The index after the bracket that closes the one at `i`.
  size_t close(size_t i, char open, char shut) const {
    int depth = 0;
    for (; i < toks.size(); ++i) {
      if (is(i, open)) ++depth;
      if (is(i, shut) && --depth == 0) return i + 1;
    }
    return toks.size();
  }
  // The index after the next ';' outside every bracket, from `i`.
  size_t statement_end(size_t i) const {
    int depth = 0;
    for (; i < toks.size(); ++i) {
      if (is(i, '(') || is(i, '[') || is(i, '{')) ++depth;
      if (is(i, ')') || is(i, ']') || is(i, '}')) --depth;
      if (depth == 0 && is(i, ';')) return i + 1;
    }
    return toks.size();
  }

  void run() {
    size_t i = 0;
    while (i < toks.size()) {
      if (is(i, ';')) {
        ++i;
        continue;
      }
      Declaration d;
      const size_t first = i;
      d.begin = toks[i].begin;
      size_t name_token = toks.size();
      while (is(i, '@')) {
        const std::string_view attr = word(i + 1);
        i += 2;
        if (attr == "vertex") d.stage = Stage::vertex;
        if (attr == "fragment") d.stage = Stage::fragment;
        if (attr == "compute") d.stage = Stage::compute;
        if (is(i, '(')) {
          const size_t after = close(i, '(', ')');
          const int n = std::atoi(std::string(word(i + 1)).c_str());
          if (attr == "group") d.group = n;
          if (attr == "binding") d.binding = n;
          i = after;
        }
      }
      const std::string_view key = word(i);
      size_t end = toks.size();
      if (key == "fn" || key == "struct") {
        d.kind = key == "fn" ? DeclKind::function : DeclKind::structure;
        name_token = i + 1;
        size_t brace = i;
        while (brace < toks.size() && !is(brace, '{')) ++brace;
        end = close(brace, '{', '}');
        if (d.kind == DeclKind::structure && is(end, ';')) ++end;
      } else if (key == "const" || key == "override" || key == "alias" || key == "var") {
        d.kind = key == "const"      ? DeclKind::constant
                 : key == "override" ? DeclKind::overridden
                 : key == "alias"    ? DeclKind::alias
                                     : DeclKind::variable;
        name_token = i + 1;
        if (key == "var" && is(name_token, '<')) {
          while (name_token < toks.size() && !is(name_token, '>')) ++name_token;
          ++name_token;
        }
        end = statement_end(i);
      } else if (key == "enable" || key == "requires" || key == "diagnostic" ||
                 key == "const_assert") {
        d.kind = DeclKind::directive;
        end = statement_end(i);
      } else {
        // Not a declaration this reader knows: the rest of the text is one piece that is always
        // kept, so nothing is cut wrongly, and the fault says reach is unsure.
        m.faults.push_back("the text at byte " + std::to_string(d.begin) + " ('" +
                           std::string(word(i)) +
                           "') starts no module-scope declaration (fn, struct, const, override, "
                           "var, alias, enable, requires, diagnostic, const_assert)");
        d.kind = DeclKind::directive;
      }
      if (name_token < toks.size() && toks[name_token].kind == Token::name)
        d.name = std::string(word(name_token));
      d.end = toks[end - 1].end;
      std::vector<size_t> mine;
      // A name being declared is not a use: a struct's member, a function's parameter, a local.
      // (A local or a parameter still shadows nothing here: its later uses count, see reach.hpp.)
      size_t body = end;  // a function's first '{'
      if (d.kind == DeclKind::function)
        for (body = first; body < end && !is(body, '{'); ++body) {
        }
      for (size_t k = first; k < end; ++k) {
        if (toks[k].kind != Token::name || k == name_token) continue;
        if (k > first && (is(k - 1, '.') || is(k - 1, '@'))) continue;
        if (is(k + 1, ':')) {
          const std::string_view before = k > first ? word(k - 1) : std::string_view();
          if (d.kind == DeclKind::structure || k < body || before == "let" || before == "var" ||
              before == "const")
            continue;
        }
        mine.push_back(k);
      }
      mentions.push_back(std::move(mine));
      m.declarations.push_back(std::move(d));
      i = end;
    }
    std::unordered_map<std::string_view, uint32_t> by_name;
    for (uint32_t k = 0; k < m.declarations.size(); ++k)
      if (!m.declarations[k].name.empty()) by_name.emplace(m.declarations[k].name, k);
    for (uint32_t k = 0; k < m.declarations.size(); ++k) {
      std::vector<uint32_t>& uses = m.declarations[k].uses;
      for (const size_t t : mentions[k]) {
        const auto it = by_name.find(word(t));
        if (it != by_name.end() && it->second != k) uses.push_back(it->second);
      }
      std::sort(uses.begin(), uses.end());
      uses.erase(std::unique(uses.begin(), uses.end()), uses.end());
    }
  }
};

// Marks everything reachable from `root`.
void walk(const Module& m, uint32_t root, std::vector<char>& seen) {
  std::vector<uint32_t> stack{root};
  while (!stack.empty()) {
    const uint32_t k = stack.back();
    stack.pop_back();
    if (seen[k]) continue;
    seen[k] = 1;
    for (const uint32_t u : m.declarations[k].uses)
      if (!seen[u]) stack.push_back(u);
  }
}

int entry_index(const Module& m, std::string_view entry) {
  for (size_t k = 0; k < m.declarations.size(); ++k) {
    const Declaration& d = m.declarations[k];
    if (d.kind == DeclKind::function && d.name == entry) return static_cast<int>(k);
  }
  return -1;
}

}  // namespace

Module parse_module(std::string_view text) {
  Reader r;
  r.text = text;
  r.toks = tokens_of(text);
  r.run();
  return std::move(r.m);
}

Reach reach(std::string_view text, const Module& m, std::string_view entry) {
  (void)text;
  Reach out;
  const int root = entry_index(m, entry);
  if (root < 0) return out;
  out.found = true;
  out.stage = m.declarations[static_cast<size_t>(root)].stage;
  std::vector<char> seen(m.declarations.size(), 0);
  walk(m, static_cast<uint32_t>(root), seen);
  out.functions.emplace_back(entry);
  for (size_t k = 0; k < m.declarations.size(); ++k) {
    if (!seen[k]) continue;
    const Declaration& d = m.declarations[k];
    out.names.push_back(d.name);
    out.bytes += d.end - d.begin + 1;
    if (d.kind == DeclKind::function && static_cast<int>(k) != root)
      out.functions.push_back(d.name);
    if (d.kind == DeclKind::overridden) out.overrides.push_back(d.name);
    if (d.kind == DeclKind::variable && d.group >= 0 && d.binding >= 0)
      out.bindings.push_back({d.name, d.group, d.binding});
  }
  return out;
}

Reach reach(std::string_view text, std::string_view entry) {
  return reach(text, parse_module(text), entry);
}

std::vector<EntryPoint> entry_points(const Module& m) {
  std::vector<EntryPoint> out;
  for (const Declaration& d : m.declarations)
    if (d.kind == DeclKind::function && d.stage != Stage::none) out.push_back({d.name, d.stage});
  return out;
}

std::string pruned(std::string_view text, std::span<const std::string_view> entries) {
  const Module m = parse_module(text);
  std::vector<char> seen(m.declarations.size(), 0);
  for (uint32_t k = 0; k < m.declarations.size(); ++k) {
    const DeclKind kind = m.declarations[k].kind;
    if (kind == DeclKind::directive || kind == DeclKind::overridden) walk(m, k, seen);
  }
  for (const std::string_view entry : entries) {
    const int root = entry_index(m, entry);
    if (root >= 0) walk(m, static_cast<uint32_t>(root), seen);
  }
  std::string out;
  for (size_t k = 0; k < m.declarations.size(); ++k) {
    if (!seen[k]) continue;
    const Declaration& d = m.declarations[k];
    out.append(text.substr(d.begin, d.end - d.begin));
    out.push_back('\n');
  }
  return out;
}

std::string_view stage_name(Stage s) {
  switch (s) {
    case Stage::vertex:
      return "vertex";
    case Stage::fragment:
      return "fragment";
    case Stage::compute:
      return "compute";
    case Stage::none:
      break;
  }
  return "";
}

}  // namespace ge::shader
