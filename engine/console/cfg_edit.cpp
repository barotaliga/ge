// One setting's commands in a cfg's text (cfg_edit.hpp says which, and what a change does).
//
// ge:summary A cfg's commands by their place in the text, and one setting's replaced or taken out
// ge:keywords cfg-edit cfg_with cfg_sets command-span one-line replace-line
// ge:skill console
// ge:test tests/console_cfg_edit_test.cpp
#include "console/cfg_edit.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "console/lex.hpp"

namespace ge::console {

namespace {

// One command's place in the text, blanks round it left out, and the line it stands on.
struct Span {
  size_t from = 0, to = 0;
  size_t line = 0, line_end = 0;  // the line's first byte, and one past its last (its '\n' too)
  bool alone = true;              // the only command of its line
};

bool blank(char ch) { return ch == ' ' || ch == '\t' || ch == '\r'; }

std::vector<Span> commands_of(std::string_view text) {
  std::vector<Span> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const size_t next = std::min(end + 1, text.size());
    const size_t first = out.size();
    size_t from = at;
    const auto close = [&](size_t to) {
      while (from < to && blank(text[from])) ++from;
      while (to > from && blank(text[to - 1])) --to;
      if (to > from) out.push_back({from, to, at, next, true});
    };
    bool quoted = false;
    size_t i = at;
    for (; i < end; ++i) {
      if (text[i] == '"') quoted = !quoted;
      if (quoted) continue;
      if (text[i] == '/' && i + 1 < end && text[i + 1] == '/') break;
      if (text[i] != ';') continue;
      close(i);
      from = i + 1;
    }
    close(i);
    if (out.size() > first + 1)
      for (size_t k = first; k < out.size(); ++k) out[k].alone = false;
    at = next;
  }
  return out;
}

// What a name in a cfg sets: this setting's common value, this game's own, or several settings.
enum class Sets : uint8_t { none, common, game, several };

struct Wanted {
  const Cvar* cvar = nullptr;  // null: a name no code registered
  std::string name;            // lower case, its scope's prefix off
  bool game = false;           // named by this game's spelling
};

// `name` without the loaded scope's prefix; `scoped` whether it had one.
std::string bare(const Console& c, std::string_view name, bool& scoped) {
  std::string scope, base;
  scoped = c.cvars().split_scoped(name, scope, base) && scope == c.cvars().scope();
  return lower(scoped ? std::string_view(base) : name);
}

Wanted wanted(const Console& c, std::string_view name) {
  Wanted w;
  w.name = bare(c, name, w.game);
  if (const Synonym* syn = c.cvars().synonym(w.name); syn != nullptr) {
    w.cvar = syn->target;
    w.game = w.game || syn->whole();
  } else if (const Cvar* v = c.cvars().find(w.name); v != nullptr && (v->flags & kCreated) == 0) {
    w.cvar = v;
  }
  return w;
}

Sets sets(const Console& c, const Wanted& w, std::string_view command, std::string& verb) {
  const std::vector<std::string> words = tokenize(command);
  if (words.size() < 2) return Sets::none;
  verb = lower(words[0]);
  const bool said = verb == "set" || verb == "seta" || verb == "setinfo";
  if (!said) verb.clear();
  bool scoped = false;
  const std::string name = bare(c, words[said ? 1 : 0], scoped);
  if (w.cvar == nullptr) return name != w.name ? Sets::none : scoped ? Sets::game : Sets::common;
  if (const Synonym* syn = c.cvars().synonym(name); syn != nullptr) {
    for (const SynonymPart& p : syn->parts)
      if (p.target == w.cvar) return Sets::several;
    if (syn->target != w.cvar || !syn->parts.empty()) return Sets::none;
    return scoped || syn->whole() ? Sets::game : Sets::common;
  }
  if (c.cvars().find(name) != w.cvar) return Sets::none;
  return scoped ? Sets::game : Sets::common;
}

// `text` with `command` in place of the last of `found`, the others taken out; below the byte
// `below` (the end of a line that says it with others), or at the end, when there is no place.
std::string put(std::string_view text, std::vector<Span> found, size_t below,
                const std::optional<std::string>& command) {
  std::string out(text);
  const bool in_place = command && !found.empty() && found.back().from >= below;
  if (in_place) {
    out.replace(found.back().from, found.back().to - found.back().from, *command);
    found.pop_back();
  } else if (command) {
    const size_t at = below != 0 ? below : out.size();
    const bool open = at > 0 && out[at - 1] != '\n';  // the last line has no line break
    out.insert(at, (open ? "\n" : "") + *command + "\n");
  }
  // From the last back, so the places before stay right.
  for (size_t k = found.size(); k-- > 0;) {
    const Span& s = found[k];
    if (s.alone) {
      out.erase(s.line, s.line_end - s.line);
      continue;
    }
    size_t to = s.to;  // with the ';' and blanks after it, or the ones before the last command
    while (to < out.size() && blank(out[to])) ++to;
    size_t from = s.from;
    if (to < out.size() && out[to] == ';') {
      ++to;
      while (to < out.size() && blank(out[to])) ++to;
    } else {
      to = s.to;
      while (from > s.line && (blank(out[from - 1]) || out[from - 1] == ';')) --from;
    }
    out.erase(from, to - from);
  }
  return out;
}

// The one command of `text` `says` recognises, written as `command`. `all`: the command that
// clears every one of its kind, which the new line must stand below.
template <class Says>
std::string with_command(std::string_view text, std::string_view all, Says says,
                         const std::optional<std::string>& command) {
  std::vector<Span> found;
  size_t below = 0;
  for (const Span& s : commands_of(text)) {
    const std::vector<std::string> words = tokenize(text.substr(s.from, s.to - s.from));
    if (words.empty()) continue;
    if (lower(words[0]) == all) below = s.line_end;
    if (says(words)) found.push_back(s);
  }
  return put(text, std::move(found), below, command);
}

// Whether `words` binds or unbinds `key` in `mode`.
bool binds_key(const std::vector<std::string>& words, BindMode mode, const std::string& key) {
  const std::string verb = lower(words[0]);
  if (verb != "bind" && verb != "unbind") return false;
  size_t at = 1;
  BindMode in = BindMode::game;
  if (words.size() > 2 && words[1].size() > 1 && words[1][0] == '-' &&
      parse_mode(lower(std::string_view(words[1]).substr(1)), in))
    at = 2;
  std::string named;
  return words.size() > at && (verb == "unbind" || words.size() > at + 1) && in == mode &&
         normalize_key(words[at], named) && named == key;
}

}  // namespace

bool cfg_sets(const Console& c, std::string_view text, std::string_view name) {
  const Wanted w = wanted(c, name);
  std::string verb;
  for (const Span& s : commands_of(text))
    if (sets(c, w, text.substr(s.from, s.to - s.from), verb) != Sets::none) return true;
  return false;
}

std::string cfg_with(const Console& c, std::string_view text, std::string_view name,
                     const std::optional<std::string>& value) {
  const Wanted w = wanted(c, name);
  std::vector<Span> found;
  std::string verb = w.cvar == nullptr ? "seta" : "";
  size_t below = 0;  // the end of the last line that sets it with others
  for (const Span& s : commands_of(text)) {
    std::string said;
    const Sets what = sets(c, w, text.substr(s.from, s.to - s.from), said);
    if (what == Sets::several) below = s.line_end;
    if (what == Sets::none || what == Sets::several || (w.game && what != Sets::game)) continue;
    found.push_back(s);
    if (w.cvar == nullptr && !said.empty()) verb = said;
  }
  std::string command;
  if (value) {
    // The name as asked for when it is this game's own, else the setting's.
    command = (verb.empty() ? "" : verb + " ") +
              (w.game || w.cvar == nullptr ? lower(name) : w.cvar->name) + " \"";
    for (const char ch : *value) command.append(ch == '$' ? 2 : 1, ch);
    command += "\"";
  }
  return put(text, std::move(found), below, value ? std::optional(command) : std::nullopt);
}

bool cfg_binds(std::string_view text, BindMode mode, const std::string& key) {
  for (const Span& s : commands_of(text))
    if (const auto words = tokenize(text.substr(s.from, s.to - s.from));
        !words.empty() && binds_key(words, mode, key))
      return true;
  return false;
}

std::string cfg_with_bind(std::string_view text, BindMode mode, const std::string& key,
                          const std::optional<std::string>& command) {
  std::optional<std::string> line;
  if (command) {
    const std::string where =
        (mode == BindMode::game ? std::string() : "-" + std::string(mode_name(mode)) + " ") + key;
    line = command->empty() ? "unbind " + where : "bind " + where + " \"" + *command + "\"";
  }
  return with_command(
      text, "unbindall", [&](const std::vector<std::string>& w) { return binds_key(w, mode, key); },
      line);
}

bool cfg_makes_alias(std::string_view text, std::string_view name) {
  const std::string n = lower(name);
  for (const Span& s : commands_of(text))
    if (const auto w = tokenize(text.substr(s.from, s.to - s.from));
        w.size() > 1 && lower(w[0]) == "alias" && lower(w[1]) == n)
      return true;
  return false;
}

std::string cfg_with_alias(std::string_view text, std::string_view name,
                           const std::optional<std::string>& body) {
  const std::string n = lower(name);
  std::optional<std::string> line;
  if (body) line = "alias " + n + " \"" + *body + "\"";
  return with_command(
      text, "unaliasall",
      [&](const std::vector<std::string>& w) {
        return w.size() > 1 && lower(w[0]) == "alias" && lower(w[1]) == n;
      },
      line);
}

}  // namespace ge::console
