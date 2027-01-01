// A cfg's commands by their lines, and one changed (cfg_lines.hpp says how).
//
// ge:summary A cfg's text read as lines that set something, and one replaced, added or taken out
// ge:keywords cfg-lines cfg_lines cfg_with_line command-span line-number
// ge:skill console
// ge:test tests/console_cfg_lines_test.cpp
#include "console/cfg_lines.hpp"

#include <algorithm>
#include <utility>

#include "console/cvar.hpp"
#include "console/lex.hpp"
#include "console/scope.hpp"

namespace ge::console {

namespace {

bool blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

bool sets_one(std::string_view verb) {
  return verb == "set" || verb == "seta" || verb == "setu" || verb == "sets" || verb == "setinfo" ||
         verb == "serverinfo";
}

// "q2:fov" as the game's name, which is given back, and what it is before ("fov").
std::string game_before(std::string& name) {
  const size_t colon = name.find(':');
  if (colon == std::string::npos || colon == 0 || colon + 1 >= name.size()) return {};
  std::string game = name.substr(0, colon);
  name.erase(0, colon + 1);
  return game;
}

// A bind's or an alias's name out of `words` from the verb on, and how many words it took; 0 when
// it is none.
size_t named_with_verb(const std::vector<std::string>& words, CfgName& out) {
  std::string verb = lower(words[0]);
  if (words.size() < 2) return 0;
  const std::string game = game_before(verb);
  if (verb == "alias") {
    out = {.kind = CfgKind::alias, .name = lower(words[1]), .game = game};
    return 2;
  }
  if (verb != "bind" && verb != "unbind") return 0;
  out = {.kind = CfgKind::bind, .name = {}, .game = game};
  size_t at = 1;
  if (words.size() > 2 && words[1].size() > 1 && words[1][0] == '-' &&
      parse_mode(lower(std::string_view(words[1]).substr(1)), out.mode))
    at = 2;
  return normalize_key(words[at], out.name) ? at + 1 : 0;
}

// Whether `value` reads the same without quotes.
bool plain_word(std::string_view value) {
  return !value.empty() && std::all_of(value.begin(), value.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '.' || c == '+' || c == '-';
  });
}

// The command `s` taken out of `out`: its line with it when it is the only one there, else the
// `;` and blanks that parted it from the next one, or from the one before.
void take_out(std::string& out, size_t s_from, size_t s_to) {
  const size_t before = s_from == 0 ? std::string::npos : out.rfind('\n', s_from - 1);
  const size_t line = before == std::string::npos ? 0 : before + 1;
  const size_t end = std::min(out.find('\n', s_to), out.size());
  size_t from = s_from, to = s_to;
  while (to < end && blank(out[to])) ++to;
  while (from > line && blank(out[from - 1])) --from;
  const bool first = from == line, next = to < end && out[to] == ';';
  const bool last = to == end || out.compare(to, 2, "//") == 0;
  if (first && !last && !next) {  // a scope's `}` stands after it
    out.erase(s_from, to - s_from);
    return;
  }
  if (first && !next) {
    out.erase(line, std::min(end + 1, out.size()) - line);
    return;
  }
  if (next) {
    ++to;
    while (to < end && blank(out[to])) ++to;
    from = s_from;
  } else {
    to = s_to;
    while (from > line && (blank(out[from - 1]) || out[from - 1] == ';')) --from;
  }
  out.erase(from, to - from);
}

// The whole command as a new line has it.
std::string said(const CfgName& name, const std::string& value, std::string_view verb) {
  // A key or an alias of one game has a scope of its own; a setting says the game before its name.
  CfgName plain = name;
  const bool scoped = name.kind != CfgKind::setting && !name.game.empty();
  if (scoped) plain.game.clear();
  std::string out = name.kind == CfgKind::setting && !verb.empty() ? std::string(verb) + " " : "";
  if (scoped) out.append("scope ").append(name.game).append(" { ");
  if (name.kind == CfgKind::bind && value.empty())
    out.append("un").append(cfg_name_text(plain));
  else
    out.append(cfg_name_text(plain)).append(" \"").append(value).append("\"");
  return scoped ? out.append(" }") : out;
}

}  // namespace

const char* cfg_kind_name(CfgKind kind) {
  switch (kind) {
    case CfgKind::setting:
      return "setting";
    case CfgKind::bind:
      return "bind";
    case CfgKind::alias:
      return "alias";
    case CfgKind::command:
      break;
  }
  return "command";
}

bool cfg_name(std::string_view text, CfgName& out) {
  const std::vector<std::string> words = tokenize(text);
  if (words.empty()) return false;
  if (words.size() > 1) return named_with_verb(words, out) == words.size();
  if (words[0].find_first_of("\";{}$") != std::string::npos) return false;
  out = {.kind = CfgKind::setting, .name = lower(words[0])};
  out.game = game_before(out.name);
  return true;
}

std::string cfg_name_text(const CfgName& name) {
  const std::string game = name.game.empty() ? "" : name.game + ":";
  if (name.kind == CfgKind::alias) return game + "alias " + name.name;
  if (name.kind != CfgKind::bind) return game + name.name;
  return game + "bind " +
         (name.mode == BindMode::game ? "" : "-" + std::string(mode_name(name.mode)) + " ") +
         name.name;
}

bool cfg_same(const CfgLine& line, const CfgName& name, const SameGame& same) {
  const CfgName& n = line.name;
  return line.shared.empty() && n.kind == name.kind && n.name == name.name && n.mode == name.mode &&
         (n.game == name.game ||
          (same && !n.game.empty() && !name.game.empty() && same(n.game, name.game)));
}

bool cfg_said_for(const CfgLine& line, const CfgName& name, const SameGame& same) {
  const CfgName& n = line.name;
  return !name.game.empty() && n.kind == name.kind && n.name == name.name && n.mode == name.mode &&
         std::any_of(line.shared.begin(), line.shared.end(), [&](const std::string& g) {
           return g == name.game || (same && same(g, name.game));
         });
}

std::vector<CfgLine> cfg_lines(std::string_view text) {
  std::vector<CfgLine> out;
  for (ScopePart& p : scope_parts(text)) {
    if (p.mark) continue;
    const std::string_view command = text.substr(p.from, p.to - p.from);
    const std::vector<std::string> words = tokenize(command);
    if (words.empty()) continue;
    CfgLine l;
    l.line = p.line;
    l.from = p.from;
    l.to = p.to;
    // `q2:bind` is a name of ours, no command: a file says it in a scope.
    size_t value_at = words[0].find(':') == std::string::npos ? named_with_verb(words, l.name) : 0;
    const std::string verb = lower(words[0]);
    if (value_at != 0) {
      l.verb = verb;
    } else if (words.size() < 2) {
      l.name = {.kind = CfgKind::command, .name = verb};
      value_at = 1;
    } else if (sets_one(verb)) {
      if (words.size() < 3) continue;
      l.verb = verb;
      l.name = {.kind = CfgKind::setting, .name = lower(words[1])};
      l.name.game = game_before(l.name.name);
      value_at = 2;
    } else {
      l.name = {.kind = CfgKind::setting, .name = verb};
      l.name.game = game_before(l.name.name);
      value_at = 1;
    }
    // In a scope it is that game's, unless it names one itself.
    if (l.name.game.empty() && p.names.size() == 1) l.name.game = p.names[0];
    if (l.name.game.empty() && p.names.size() > 1) l.shared = std::move(p.names);
    for (size_t k = value_at; k < words.size(); ++k)
      l.value.append(k == value_at ? "" : " ").append(words[k]);
    out.push_back(std::move(l));
  }
  return out;
}

std::string cfg_with_line(std::string_view text, const CfgName& name,
                          const std::optional<std::string>& value, std::string_view verb,
                          const SameGame& same) {
  std::vector<CfgLine> found;
  size_t below = 0;   // the end of the last line that clears every one of its kind
  size_t shared = 0;  // of the last one said for this game and others
  const std::string_view clears = name.kind == CfgKind::bind    ? "unbindall"
                                  : name.kind == CfgKind::alias ? "unaliasall"
                                                                : "";
  for (CfgLine& l : cfg_lines(text)) {
    if (l.name.kind == CfgKind::command && !clears.empty() && l.name.name == clears &&
        l.name.game.empty() && l.shared.empty())
      below = std::min(std::min(text.find('\n', l.to), text.size()) + 1, text.size());
    if (cfg_said_for(l, name, same)) shared = l.to;
    if (cfg_same(l, name, same)) found.push_back(std::move(l));
  }
  std::string out(text);
  const bool in_place = value && !found.empty() && found.back().from >= std::max(below, shared);
  if (in_place) {
    const CfgLine l = found.back();
    found.pop_back();
    const std::string_view command = text.substr(l.from, l.to - l.from);
    const size_t skip = l.name.kind == CfgKind::bind && l.name.mode != BindMode::game ? 3
                        : l.verb.empty()                                              ? 1
                                                                                      : 2;
    const std::string was = rest_after(command, skip);
    if (was.empty() || (name.kind == CfgKind::bind && value->empty())) {
      CfgName plain = name;
      plain.game.clear();  // a key or an alias, which stands in its scope
      out.replace(l.from, l.to - l.from, said(plain, *value, l.verb));
    } else {
      const bool bare = plain_word(was) && plain_word(*value);
      out.replace(l.to - was.size(), was.size(), bare ? *value : "\"" + *value + "\"");
    }
  } else if (value) {
    const std::string eol = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    const size_t at = below != 0 && name.game.empty() ? below : end_for_all(text);
    const bool open = at > 0 && out[at - 1] != '\n';  // the last line has no line end
    const std::string line = said(name, *value, verb);
    out.insert(at, open ? eol + line : line + eol);
    for (CfgLine& l : found)  // one in a scope with no braces stands below it
      if (l.from >= at) l.from += out.size() - text.size(), l.to += out.size() - text.size();
  }
  // From the last back, so each place before is still right.
  for (size_t k = found.size(); k-- > 0;) take_out(out, found[k].from, found[k].to);
  return out;
}

}  // namespace ge::console
