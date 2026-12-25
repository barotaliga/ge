// `type <name>`: what a name is, a preset's grid and a level's changes, a meta's levels, an alias
// opened, the presets and metas that set a setting.
//
// ge:summary type's answers: preset grid, would-change lists, alias calls opened, set-by lines
// ge:keywords type type_answer add_type_command preset-grid would-change set-by alias-expand
// ge:skill console
// ge:test tests/console_type_test.cpp
#include "console/type.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <set>

#include "console/cfg.hpp"
#include "console/console.hpp"
#include "console/preset.hpp"
#include "console/words.hpp"

namespace ge::console {

namespace {

// The words joined, one allocation.
std::string cat(std::initializer_list<std::string_view> parts) {
  std::string out;
  for (std::string_view p : parts) out += p;
  return out;
}

std::string in_quotes(std::string_view s) { return "\"" + std::string(s) + "\""; }

std::string value_of(const Console& c, std::string_view name) {
  const Cvar* v = c.cvars().find(name);
  return v == nullptr ? std::string("(none)") : v->value;
}

// "a, b and c"
std::string listed(const std::vector<std::string>& words) {
  std::string out;
  for (size_t i = 0; i < words.size(); ++i)
    out += (i == 0 ? "" : i + 1 == words.size() ? " and " : ", ") + words[i];
  return out;
}

std::string plural(size_t n, std::string_view one, std::string_view many) {
  return std::to_string(n) + " " + std::string(n == 1 ? one : many);
}

void pad(std::string& s, size_t width) {
  if (s.size() < width) s.append(width - s.size(), ' ');
}

// THE PRESET: its grid, or what one level would change.
void preset_lines(const Console& c, const PresetTable& t, std::string_view value,
                  std::vector<std::string>& out) {
  const std::string name(t.name);
  if (!value.empty()) {
    double x = 0;
    if (!parse_number(value, x) || x != std::floor(x) || x < 0 || x >= t.levels) {
      out.push_back(name + " has levels 0 to " + std::to_string(t.levels - 1) + ".");
      return;
    }
    const int level = static_cast<int>(x);
    std::vector<std::string> moves;
    for (const PresetRow& r : t.rows) {
      const std::string_view want = preset_value(r, level);
      if (preset_matches(c.cvars(), r.cvar, want)) continue;
      moves.push_back("  " + std::string(r.cvar) + ": " + value_of(c, r.cvar) + " -> " +
                      std::string(want));
    }
    if (moves.empty()) {
      out.push_back(name + " " + std::string(value) + " would change nothing: all " +
                    plural(t.rows.size(), "setting", "settings") + " are already there.");
      return;
    }
    out.push_back(name + " " + std::string(value) + " would change " +
                  std::to_string(moves.size()) + " of its " +
                  plural(t.rows.size(), "setting", "settings") + ", from now to then:");
    out.insert(out.end(), moves.begin(), moves.end());
    const size_t same = t.rows.size() - moves.size();
    if (same > 0)
      out.push_back("The other " + std::to_string(same) + " are already at level " +
                    std::to_string(level) + ".");
    return;
  }
  out.push_back(name + " is a preset: one command that sets " +
                plural(t.rows.size(), "setting", "settings") +
                ", a column for each level from 0 to " + std::to_string(t.levels - 1) + ".");
  const int level = preset_level(c.cvars(), t);
  if (level >= 0) {
    out.push_back("The settings make level " + std::to_string(level) + " now.");
  } else {
    std::vector<std::string_view> away;
    const int near = nearest_level(c.cvars(), t, &away);
    out.push_back("The settings make no level now: nearest is " + std::to_string(near) +
                  ", but for " + listed({away.begin(), away.end()}) + ".");
  }
  // The grid: a column per level, each as wide as its widest word, then the value now.
  size_t first = std::string_view("setting").size();
  for (const PresetRow& r : t.rows) first = std::max(first, r.cvar.size());
  std::vector<size_t> width(static_cast<size_t>(t.levels));
  for (int l = 0; l < t.levels; ++l) {
    width[l] = std::to_string(l).size();
    for (const PresetRow& r : t.rows) width[l] = std::max(width[l], preset_value(r, l).size());
  }
  std::string head = "  setting";
  pad(head, first + 2);
  for (int l = 0; l < t.levels; ++l) {
    std::string col = std::to_string(l);
    pad(col, width[l]);
    head += "  " + col;
  }
  out.push_back(head + "  now");
  for (const PresetRow& r : t.rows) {
    std::string line = "  " + std::string(r.cvar);
    pad(line, first + 2);
    for (int l = 0; l < t.levels; ++l) {
      std::string col(preset_value(r, l));
      pad(col, width[l]);
      line += "  " + col;
    }
    out.push_back(line + "  " + value_of(c, r.cvar));
  }
  out.push_back("type " + name + " <level> says what a level would change.");
}

// THE META SETTING: each level's members, or what one would change.
void meta_lines(const Console& c, const Meta& m, std::string_view value,
                std::vector<std::string>& out) {
  const Cvars& v = c.cvars();
  if (!value.empty()) {
    const auto has = std::find_if(m.levels.begin(), m.levels.end(),
                                  [&](const MetaLevel& l) { return l.value == value; });
    if (has == m.levels.end()) {
      std::vector<std::string> names;
      names.reserve(m.levels.size());
      for (const MetaLevel& l : m.levels) names.push_back(l.value);
      out.push_back(m.name + " has the levels " + listed(names) + ".");
      return;
    }
    std::vector<std::string> moves;
    const std::vector<MetaSet> sets = v.meta_members(m, value);
    for (const MetaSet& s : sets)
      if (!preset_matches(v, s.name, s.value))
        moves.push_back("  " + s.name + ": " + value_of(c, s.name) + " -> " + s.value);
    if (moves.empty())
      out.push_back(m.name + " " + std::string(value) + " would change nothing: " +
                    (sets.empty() ? "it sets no setting." : "its settings are already there."));
    else
      out.push_back(m.name + " " + std::string(value) + " would change " +
                    plural(moves.size(), "setting", "settings") + ", from now to then:");
    out.insert(out.end(), moves.begin(), moves.end());
    out.push_back("A setting changed by hand keeps its own value.");
    return;
  }
  const Cvar* self = v.find(m.name);
  out.push_back(m.name +
                " is a macro setting: each level sets the settings beside it, unless they "
                "were set by hand. Now: " +
                (self ? self->value : std::string("(none)")) + ".");
  for (const MetaLevel& l : m.levels) {
    std::string sets;
    for (const MetaSet& s : v.meta_members(m, l.value))
      sets.append(sets.empty() ? "" : ", ").append(s.name + " " + s.value);
    out.push_back("  " + l.value + ": " + (sets.empty() ? "nothing" : sets));
  }
  out.push_back("type " + m.name + " <level> says what a level would change.");
}

// The words before each ';' outside quotes: the commands a body runs, by their first word.
std::vector<std::string> called(std::string_view body) {
  std::vector<std::string> out;
  bool quote = false, start = true;
  std::string word;
  auto flush = [&] {
    if (!word.empty()) out.push_back(lower(word));
    word.clear();
  };
  for (char ch : body) {
    if (ch == '"') quote = !quote;
    if (!quote && (ch == ';' || ch == '\n')) {
      flush();
      start = true;
      continue;
    }
    if (!start) continue;
    if (ch == ' ' || ch == '\t') {
      if (!word.empty()) {
        flush();
        start = false;
      }
      continue;
    }
    if (ch != '"') word += ch;
  }
  flush();
  return out;
}

// An alias and, under it, every alias, preset or macro setting it calls, opened in turn.
void alias_lines(const Console& c, const std::string& name, const std::string& body, int depth,
                 std::set<std::string>& seen, std::vector<std::string>& out) {
  const std::string indent(static_cast<size_t>(depth) * 2, ' ');
  out.push_back(indent + name + " is an alias: " + body);
  seen.insert(name);
  for (const std::string& w : called(body)) {
    const std::string in(static_cast<size_t>(depth + 1) * 2, ' ');
    if (const auto it = c.aliases().find(w); it != c.aliases().end()) {
      if (seen.contains(w))
        out.push_back(cat({in, w, " is an alias it already opened (a loop)."}));
      else if (depth + 1 >= kTypeDepth)
        out.push_back(cat({in, w, " is an alias: type ", w, " opens it."}));
      else
        alias_lines(c, w, it->second.body, depth + 1, seen, out);
    } else if (const PresetTable* t = c.preset(w)) {
      out.push_back(cat({in, w, " is a preset of ", plural(t->rows.size(), "setting", "settings"),
                         ": type ", w, " shows them."}));
    } else if (c.cvars().meta(w) != nullptr) {
      out.push_back(cat({in, w, " is a macro setting: type ", w, " shows its levels."}));
    }
  }
}

// The presets and macro settings that write `name`.
std::vector<std::string> setters(const Console& c, std::string_view name) {
  std::vector<std::string> out;
  for (const auto& [n, t] : c.presets())
    for (const PresetRow& r : t->rows)
      if (r.cvar == name) {
        out.push_back(n + " (a preset)");
        break;
      }
  for (const Meta& m : c.cvars().metas()) {
    bool sets = false;
    for (const MetaLevel& l : m.levels)
      for (const MetaSet& s : c.cvars().meta_members(m, l.value)) sets = sets || s.name == name;
    if (sets) out.push_back(m.name + " (a macro setting)");
  }
  return out;
}

}  // namespace

std::vector<std::string> type_answer(const Console& c, std::string_view name,
                                     std::string_view value) {
  const std::string n = lower(name);
  std::vector<std::string> out;
  if (const PresetTable* t = c.preset(n)) {
    preset_lines(c, *t, value, out);
    return out;
  }
  if (const Meta* m = c.cvars().meta(n)) {
    meta_lines(c, *m, value, out);
    return out;
  }
  if (const Synonym* s = c.cvars().synonym(n); s != nullptr && s->target != nullptr) {
    std::string how = s->part >= 0  ? " (word " + std::to_string(s->part + 1) + " of it)"
                      : s->mapped() ? " (in values of its own)"
                                    : "";
    out.push_back(n + " is another name for " + s->target->name + how + ".");
    const std::vector<std::string> more = type_answer(c, s->target->name, value);
    out.insert(out.end(), more.begin(), more.end());
    return out;
  }
  if (const Cvar* v = c.cvars().find(n)) {
    out.push_back(v->name + " is a setting: " + in_quotes(v->value) + " (" + default_text(*v) +
                  ").");
    out.push_back(cat({"It takes ", range_text(*v), "."}));
    // Its values and what each does, the one it holds now marked (help's lines).
    std::vector<ValueEntry> values;
    if (parse_values(v->values, values))
      for (const ValueEntry& e : values)
        out.push_back(cat({pattern_fits(e.pattern, v->value) ? "> " : "  ", e.pattern, ": ",
                           e.meaning, default_mark(*v, e)}));
    const std::vector<std::string> by = setters(c, v->name);
    if (!by.empty()) out.push_back("Set by " + listed(by) + ".");
    return out;
  }
  if (const auto it = c.aliases().find(n); it != c.aliases().end()) {
    std::set<std::string> seen;
    alias_lines(c, n, it->second.body, 0, seen, out);
    return out;
  }
  if (const auto it = c.funcs().find(n); it != c.funcs().end()) {
    std::string params;
    for (const std::string& p : it->second.params) params += (params.empty() ? "" : ", ") + p;
    out.push_back(n + " is " + (it->second.cond ? "a condition" : "a function") + " (" + params +
                  "): " + it->second.body);
    return out;
  }
  for (const auto& [syn, target] : c.command_synonyms())
    if (syn == n) {
      out.push_back(cat({n, " is another name for the command ", target, "."}));
      const std::vector<std::string> more = type_answer(c, target, value);
      out.insert(out.end(), more.begin(), more.end());
      return out;
    }
  if (const auto it = c.commands().find(n); it != c.commands().end()) {
    out.push_back(n + " is a command: " + it->second.help);
    return out;
  }
  const std::string near = c.suggest(n);
  out.push_back("Nothing is called " + n + "." +
                (near.empty() ? "" : " Did you mean " + near + "?"));
  return out;
}

void add_type_command(Console& con) {
  con.add_command("type",
                  "type <name> [<level>]: Says what a name is: a setting, a command, an alias "
                  "and what it runs, or a preset such as r_quality and every setting it sets. "
                  "With a level, what that level would change.",
                  [](Console& c, const Args& a) {
                    if (a.size() < 2) {
                      c.print("Usage: type <name> [<level>]");
                      return;
                    }
                    for (const std::string& line : type_answer(c, a[1], a.size() > 2 ? a[2] : ""))
                      c.print(line);
                  });
  con.set_command_related("type", "help aliaslist macro");
}

}  // namespace ge::console
