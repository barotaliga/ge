// Cfg files, defined: the startup order, cfg_save's text, help's description and the dump.
//
// ge:summary The cfg definitions: start and its orders, save_text, describe, dump_text
// ge:keywords cfg start save_text describe dump_text
// ge:skill console
// ge:test tests/console_cfg_test.cpp
#include "console/cfg.hpp"

#include <algorithm>
#include <filesystem>
#include <functional>

#include "console/cfg_tidy.hpp"
#include "console/lex.hpp"
#include "console/words.hpp"
#include "core/safe_path.hpp"

namespace ge::console {

namespace {

std::string saved(std::string_view value) {
  std::string out;
  for (char ch : value) {
    out += ch;
    if (ch == '$') out += '$';
  }
  return "\"" + out + "\"";
}

void exec_if_there(Console& c, std::string_view name) {
  std::string text;
  if (!c.read_file(name, text)) {
    c.note_missing(name);
    return;
  }
  c.exec_file(name);
  for (int f = 0; f < kMaxFrames && c.pending(); ++f) c.run();
}

}  // namespace

std::string range_text(const Cvar& v) {
  if (v.kind == CvarKind::text) return "text";
  if (v.kind == CvarKind::boolean) return "0 or 1";
  const bool lo = v.min > -1e308, hi = v.max < 1e308;
  std::string kind = v.kind == CvarKind::integer ? "a whole number" : "a number";
  if (lo && hi) return kind + " " + number_text(v.min) + " to " + number_text(v.max);
  if (lo) return kind + " from " + number_text(v.min);
  if (hi) return kind + " up to " + number_text(v.max);
  return kind;
}

std::vector<StartStep> client_order(const Console& c) {
  using K = StartStep::Kind;
  // The binds and aliases default.cfg left are the defaults, so a save holds only the player's.
  std::vector<StartStep> order{{K::file, std::string(kDefaultFile), {}},
                               {K::keep_defaults, {}, {}},
                               {K::file, std::string(kConfigFile), {}}};  // or a session's own
  for (const std::string& layer : c.config_layers()) order.push_back({K::file, layer, {}});
  if (c.config_file().empty()) order.push_back({K::file, std::string(kAutoexecFile), {}});
  order.push_back({K::command_line, {}, {}});
  return order;
}

std::vector<StartStep> server_order() {
  using K = StartStep::Kind;
  return {{K::file, std::string(kServerFile), {}}, {K::command_line, {}, {}}};
}

void split_command_line(const std::vector<std::string>& args, std::vector<std::string>& sets,
                        std::vector<std::string>& rest) {
  std::vector<std::string> line;
  const auto flush = [&] {
    if (line.empty()) return;
    std::string head = line[0];
    if (!head.empty() && head[0] == '+') head.erase(0, 1);
    std::vector<std::string>& to = lower(head) == "set" ? sets : rest;
    if (!line[0].empty() && line[0][0] != '+') line[0].insert(0, "+");
    to.insert(to.end(), line.begin(), line.end());
    line.clear();
  };
  for (const std::string& w : args) {
    if (!w.empty() && w[0] == '+') flush();
    line.push_back(w);
  }
  flush();
}

namespace {

// The command line's words a step hands the console: its `+set` pairs, its other commands, or all
// of it; null for a step of another kind.
const std::vector<std::string>* line_words(StartStep::Kind kind,
                                           const std::vector<std::string>& sets,
                                           const std::vector<std::string>& rest,
                                           const std::vector<std::string>& args) {
  using K = StartStep::Kind;
  return kind == K::command_sets   ? &sets
         : kind == K::command_rest ? &rest
         : kind == K::command_line ? &args
                                   : nullptr;
}

}  // namespace

void start(Console& c, std::span<const StartStep> order, const std::vector<std::string>& args) {
  std::vector<std::string> sets, rest;
  split_command_line(args, sets, rest);
  // The files before the keep_defaults step are the game's own (cvar.hpp § THE GAME'S OWN
  // DEFAULTS).
  if (std::any_of(order.begin(), order.end(),
                  [](const StartStep& s) { return s.kind == StartStep::Kind::keep_defaults; }))
    c.cvars().begin_defaults();
  for (const StartStep& step : order) {
    if (step.kind == StartStep::Kind::file) {
      exec_if_there(c, step.file);
    } else if (const std::vector<std::string>* words = line_words(step.kind, sets, rest, args)) {
      c.append_command_line(*words);
    } else if (step.kind == StartStep::Kind::keep_defaults) {
      c.binds().keep_defaults();  // what the shipped files left: a save holds only the rest
      c.keep_alias_defaults();
      c.cvars().keep_defaults();
    } else if (step.run) {
      step.run();  // the program's own
    }
    c.run();
  }
  // The player's own hook, once, after every config and the command line (`alias f_start
  // "cfg_load mine"` loads a named config at every start); nothing when there is none.
  run_hook(c, kStartHook);
}

bool run_hook(Console& c, std::string_view alias) {
  if (c.aliases().count(lower(alias)) == 0) return false;
  c.execute(alias);
  for (int f = 0; f < kMaxFrames && c.pending(); ++f) c.run();
  return true;
}

bool run_exit_hook(Console& c) { return run_hook(c, kExitHook); }

std::string Console::save_text() const { return save_text(SaveScope{}); }

std::string cfg_file_name(std::string_view name) {
  std::string file(name);
  if (std::filesystem::path(file).extension().empty()) file += ".cfg";
  return file;
}

namespace {

// `dir`/cfg_file_name(`name`), or empty with a line said when either leads out of the folder.
std::string named_path(Console& c, std::string_view dir, std::string_view name, const char* verb) {
  const std::string file = cfg_file_name(name);
  std::string path = dir.empty() ? file : std::string(dir) + "/" + file;
  if (name.empty() || !core::stays_inside(path)) {
    c.error(
        std::string("couldn't ") + verb + " " + path + ": the name leads out of the game's folders",
        "name a file inside them, without a drive, a leading / or ..");
    return {};
  }
  return path;
}

}  // namespace

bool save_named(Console& c, std::string_view dir, std::string_view name, const SaveScope& scope) {
  const std::string path = named_path(c, dir, name, "write");
  if (path.empty()) return false;
  if (!c.write_file(path, saved_pretty(c, c.save_text(scope)))) {
    c.error("couldn't write " + path, "check the directory exists and is writable");
    return false;
  }
  c.print("wrote " + path);
  return true;
}

bool load_named(Console& c, std::string_view dir, std::string_view name, Source source) {
  const std::string path = named_path(c, dir, name, "load");
  std::string text;
  if (path.empty() || !c.read_file(path, text)) return false;
  return c.exec_file(path, source);
}

bool Console::remove_file(std::string_view name) const {
  if (files_held_) return true;
  std::error_code ec;
  if (!config_.empty() && name == kConfigFile) {
    std::filesystem::remove(config_, ec);
    return !ec;
  }
  if (remover_) return remover_(name);
  if (writer_) return writer_(name, "");
  const std::filesystem::path dir = search_.empty() ? std::filesystem::path(".") : search_[0];
  std::filesystem::remove(dir / std::filesystem::path(std::string(name)), ec);
  return !ec;
}

namespace {

// The value `v` has in the layers `keep` accepts (SAVING ONE PART), its flags and its default
// there, whether that default is the player's choice (Cvar::default_chosen), and whether only the
// loaded game's own files gave it the value (`left`); false when no accepted layer defines it.
bool value_in(const Cvar& v, const std::function<bool(std::string_view)>& keep,
              const std::string& scope, std::string* value, uint32_t* flags, std::string* fallback,
              bool* chosen, bool* left) {
  // The loaded game's own default: what its files gave the setting, else what it registered.
  const std::string& loaded = v.shipped ? *v.shipped : v.fallback;
  if (!keep) {
    *value = player_value(v, scope);
    *flags = v.flags;
    *fallback = v.fallback;
    *chosen = v.explicit_set && (v.default_chosen || loaded != v.fallback);
    *left = left_by_files(v, *value);
    return true;
  }
  const Cvar* def = &v;  // the definition looked at, the live one first
  bool current = true;   // its value is the live one (no `own` crossed)
  bool met_same = false;
  for (size_t i = v.earlier.size();; --i) {
    // A definition that met an earlier one as `same` is that one's setting: its home is below.
    const bool same_over = i > 0 && v.earlier[i - 1].how == Overlap::same;
    if (!same_over && keep(def->layer)) {
      *flags = def->flags;
      *fallback = def->fallback;
      *value = current && (!met_same || v.explicit_set) ? player_value(v, scope) : def->value;
      const Cvar& said = current ? v : *def;
      *chosen = said.explicit_set && (said.default_chosen || (current && loaded != def->fallback));
      *left = left_by_files(said, *value);
      return true;
    }
    if (i == 0) return false;
    const CvarEarlier& e = v.earlier[i - 1];
    if (e.how == Overlap::own) current = false;
    if (e.how == Overlap::same) met_same = true;
    def = e.was.get();
  }
}

}  // namespace

std::string Console::save_text(const SaveScope& scope) const {
  std::string out = std::string(kSavedHeader) + "\n";
  if (scope.binds) {
    const auto flag = [](BindMode mode) {
      return mode == BindMode::game ? std::string() : "-" + std::string(mode_name(mode)) + " ";
    };
    if (scope.bind_changes) {
      for (const BindChange& c : binds_.changes())
        if (c.command.empty())
          out.append("unbind ").append(flag(c.mode)).append(quote(c.key)).append("\n");
        else
          out.append("bind ")
              .append(flag(c.mode))
              .append(quote(c.key))
              .append(" \"")
              .append(c.command)
              .append("\"\n");
    } else {
      out += "unbindall\n";
      for (int m = 0; m < kBindModes; ++m) {
        const BindMode mode = static_cast<BindMode>(m);
        for (const auto& [k, cmd] : binds_.table(mode))
          out.append("bind ")
              .append(flag(mode))
              .append(quote(k))
              .append(" \"")
              .append(cmd)
              .append("\"\n");
      }
    }
    for (const auto& [n, a] : aliases_) {
      const auto d = alias_defaults_.find(n);
      const bool game_s = scope.bind_changes && d != alias_defaults_.end() && d->second == a.body;
      if (a.temp || game_s) continue;
      out += a.body.find('\n') == std::string::npos ? "alias " + n + " \"" + a.body + "\"\n"
                                                    : "alias " + n + " {\n" + a.body + "\n}\n";
    }
  }
  std::string info;
  for (const Cvar* v : cvars_.sorted()) {
    std::string value, fallback;
    uint32_t flags = 0;
    bool chosen = false, left = false;
    // A cheat is never written: the file is read before any server allows cheats, so it would
    // only be refused there, a warning at every start.
    if (!value_in(*v, scope.layers, cvars_.scope(), &value, &flags, &fallback, &chosen, &left) ||
        (flags & (kArchive | kCheat)) != kArchive)
      continue;
    if ((v->flags & kProgramWide) != 0 && !scope.program_wide) continue;
    // One a shared config had before each game kept its own stays there until it is given to one.
    if ((v->flags & kPerGame) != 0 && scope.per_game == SavePerGame::own) continue;
    // What the game's own files set is that game's default, not the player's (cvar.hpp § THE
    // GAME'S OWN DEFAULTS): left out, or the next game would take it.
    if (scope.setting_changes && left) continue;
    // A setting at its default is left out, so a later default reaches it; a variable a `seta`
    // made (or archived) has no default of the code's and is always kept, and a default the
    // player chose over a game's own is said with `set`, which is how it is known when read back.
    chosen = chosen && value == fallback;
    if (scope.setting_changes && value == fallback && !chosen && (flags & kCreated) == 0 &&
        !v->archived_by_seta)
      continue;
    // A setting the code archives is written by its name alone, so a name no game has any more
    // (one renamed or taken away) is an unknown line when read and drops out of the next save;
    // `seta` keeps what only a `seta` made or archived (a player's own variable).
    const bool by_name = (flags & kCreated) == 0 && !v->archived_by_seta && !known_name(v->name);
    // At synonym level 1, the name the player set it by: a whole synonym still standing for it,
    // registered in the setting's own layer. A game's spelling from its own layer is never written
    // for it: read from a config it sets that game's own value (SCOPES), and the series' config
    // that other games read keeps our names.
    const Synonym* typed =
        cvars_.synonyms_shown() && !v->spelled.empty() ? cvars_.synonym(v->spelled) : nullptr;
    const bool as_typed =
        typed != nullptr && typed->whole() && typed->target == v && typed->layer == v->layer;
    const std::string& as = as_typed ? v->spelled : v->name;
    if ((flags & kUserInfo) == 0)
      out += (!by_name ? "seta " : chosen ? "set " : "") + as + " " + saved(value) + "\n";
    else
      info += ((flags & kCreated) != 0 ? "setinfo "
               : by_name               ? (chosen ? "set " : "")
                                       : "seta ") +
              v->name + " " + saved(value) + "\n";
  }
  // Each game's own values (cvar.hpp § SCOPES), after the common ones they stand over.
  std::string scoped;
  const auto kept_here = [&](const Cvar& v, const std::string& game) {
    if ((v.flags & kPerGame) == 0 || scope.per_game == SavePerGame::named)
      return !scope.scopes || scope.scopes(game);
    return scope.per_game == SavePerGame::own ? game == cvars_.scope()
                                              : v.scoped_waiting.count(game) != 0;
  };
  for (const Cvar* v : cvars_.sorted())
    for (const auto& [game, value] : v->scoped)
      if ((v->flags & (kArchive | kCheat)) == kArchive && kept_here(*v, game))
        scoped += (v->scoped_chosen.count(game) != 0 ? "set " : "seta ") + game + ":" + v->name +
                  " " + saved(value) + "\n";
  // The subsystems' own lines last (SAVE PARTS), by the part's name.
  std::string parts;
  for (const auto& [name, text] : parts_)
    if (!scope.parts || scope.parts(name)) parts += text();
  return out + info + scoped + parts;
}

std::shared_ptr<void>& Console::named_block(std::string_view name) {
  auto it = named_.find(name);
  if (it == named_.end()) it = named_.emplace(std::string(name), nullptr).first;
  return it->second;
}

void Console::add_save_part(std::string_view name, std::function<std::string()> text) {
  parts_.insert_or_assign(std::string(name), std::move(text));
}

std::string describe(const Console& c, std::string_view name) {
  const std::string n = lower(name);
  if (const Cvar* v = c.cvars().find(n)) {
    std::string s = v->name + " \"" + v->value + "\" (" + default_text(*v) + ", " + range_text(*v) +
                    ", flags " + flags_text(v->flags) + ")";
    if (!v->help.empty()) s += ": " + v->help;
    if (!v->implied_by.empty()) {
      const Cvar* m = c.cvars().find(v->implied_by);
      s += "\n  set by " + v->implied_by + " " + (m ? m->value : "") + " (under it: \"" + v->below +
           "\")";
    }
    std::vector<ValueEntry> values;
    if (parse_values(v->values, values))
      for (const ValueEntry& e : values) s += "\n  " + e.pattern + ": " + e.meaning;
    if (const Meta* m = c.cvars().meta(v->name)) {
      s += "\n  a macro setting: each level sets the others below unless something set them";
      for (const MetaLevel& l : m->levels) {
        std::string sets;
        for (const MetaSet& e : l.sets)
          sets.append(sets.empty() ? "" : "; ").append(e.name + " " + e.value);
        s += "\n  level " + l.value + ": " +
             (sets.empty() ? "nothing (each member as under it)" : sets);
      }
    }
    return s;
  }
  if (const auto it = c.commands().find(n); it != c.commands().end())
    return n + " (command): " + it->second.help;
  if (const auto it = c.aliases().find(n); it != c.aliases().end())
    return n + " (alias): " + it->second.body;
  const std::string near = c.suggest(n);
  return "nothing is called '" + n + "'" + (near.empty() ? "" : "; did you mean '" + near + "'?");
}

std::string related_names(const Console& c, std::string_view name, std::string_view stored,
                          std::string_view help, std::string_view values, size_t most) {
  return related_names(c.cvars(), &c, name, stored, help, values, most);
}

std::string related_names(const Cvars& cvars, const Console* c, std::string_view name,
                          std::string_view stored, std::string_view help, std::string_view values,
                          size_t most) {
  const std::string self = lower(name);
  const auto known = [&cvars, c](const std::string& n) {
    return cvars.find(n) != nullptr || (c != nullptr && c->commands().count(n) != 0);
  };
  std::vector<std::string> out;
  const auto add = [&](std::string n) {
    if (out.size() >= most || n.empty() || n == self) return;
    for (const std::string& o : out)
      if (o == n) return;
    out.push_back(std::move(n));
  };
  const auto words = [](std::string_view text, auto&& each) {
    size_t i = 0;
    while (i < text.size()) {
      const auto ok = [&](char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '+';
      };
      if (!ok(text[i])) {
        i++;
        continue;
      }
      size_t end = i;
      while (end < text.size() && ok(text[end])) end++;
      std::string_view w = text.substr(i, end - i);
      while (!w.empty() && w.back() == '_') w.remove_suffix(1);
      each(w);
      i = end;
    }
  };
  // Names are lower case, so the texts are read lower-cased: a game's camelCase spelling
  // (cg_tracerLength) is one name, never cut apart at its capitals.
  words(lower(stored), [&](std::string_view w) { add(std::string(w)); });
  for (const std::string& text : {lower(help), lower(values)})
    words(text, [&](std::string_view w) {
      if (w.find('_') == std::string_view::npos && (w.empty() || w.front() != '+')) return;
      if (const std::string n(w); known(n)) add(n);
    });
  for (size_t cut = self.rfind('_'); cut != std::string::npos && cut > 0;
       cut = self.rfind('_', cut - 1)) {
    if (const std::string parent = self.substr(0, cut); known(parent)) {
      add(parent);
      break;
    }
  }
  const std::string prefix = self + "_";
  const std::function<bool(const std::string&)> child = [&](const std::string& n) {
    return n.size() > prefix.size() && n.compare(0, prefix.size(), prefix) == 0 &&
           n.find('_', prefix.size()) == std::string::npos;
  };
  // Its family: the stem (the name without its last "_<word>", or without its trailing digits)
  // when that stem is itself more than a category's prefix ("hud_ammo" of hud_ammo_x, "adr" of
  // adr3; never "cl" of cl_bob).
  const auto stem_of = [](std::string_view n) -> std::string {
    size_t digits = n.size();
    while (digits > 0 && n[digits - 1] >= '0' && n[digits - 1] <= '9') digits--;
    if (digits < n.size() && digits > 0) return std::string(n.substr(0, digits));
    const size_t cut = n.rfind('_');
    if (cut == std::string_view::npos || n.substr(0, cut).find('_') == std::string_view::npos)
      return {};
    return std::string(n.substr(0, cut));
  };
  const std::string stem = stem_of(self);
  const auto sibling = [&](const std::string& n) { return !stem.empty() && stem_of(n) == stem; };
  for (const auto& family : {child, std::function<bool(const std::string&)>(sibling)}) {
    for (const Cvar* v : cvars.sorted())
      if (family(v->name)) add(v->name);
    if (c != nullptr)
      for (const auto& [n, cmd] : c->commands())
        if (family(n)) add(n);
  }
  std::string joined;
  for (const std::string& n : out) joined.append(joined.empty() ? "" : " ").append(n);
  return joined;
}

std::vector<std::string> setting_answer(const Console& c, const Cvar& v, int detail) {
  Cvar shown = v;
  shown.related = related_names(c, v.name, v.related, v.help, v.values);
  std::vector<std::string> out = cvar_answer(shown, {}, detail);
  if (std::string note = c.answer_note(v); !note.empty() && !out.empty())
    out.insert(out.begin() + 1, std::move(note));  // the host's own word on it, at any detail
  if (detail < kAnswerFull) return out;
  // A name only a line made, not one of the game's settings (an old config's, or a script's own
  // variable): said so, and where, so a player does not hunt for what it does.
  if (const Origin* at = c.created_at(v.name); at != nullptr && v.help.empty()) {
    std::string where = at->file.empty() ? std::string("a typed line") : at->file;
    if (!at->file.empty() && at->line > 0) where += " line " + std::to_string(at->line);
    out.push_back(v.name + " is not one of this game's settings: " + where + " made it.");
  }
  if (!v.implied_by.empty()) {
    const Cvar* m = c.cvars().find(v.implied_by);
    out.push_back("Set by " + v.implied_by + " " + (m ? m->value : "") + " (without it: \"" +
                  v.below + "\").");
  }
  if (const Meta* m = c.cvars().meta(v.name)) {
    out.push_back("Each level sets the settings below, unless something else set them:");
    for (const MetaLevel& l : m->levels) {
      std::string sets;
      for (const MetaSet& e : l.sets)
        sets.append(sets.empty() ? "" : "; ").append(e.name + " " + e.value);
      out.push_back(std::string(l.value == v.value ? "> " : "  ") + l.value + ": " +
                    (sets.empty() ? "nothing" : sets));
    }
  }
  return out;
}

std::vector<std::string> help_answer(const Console& c, std::string_view name) {
  const std::string n = lower(name);
  if (const Cvar* v = c.cvars().find(n)) return setting_answer(c, *v);
  std::string command = n;
  for (const auto& [syn, target] : c.command_synonyms())
    if (syn == n) command = target;
  if (const auto it = c.commands().find(command); it != c.commands().end())
    return command_answer(
        it->first, it->second.help, it->second.values, {},
        related_names(c, it->first, it->second.related, it->second.help, it->second.values));
  return {describe(c, n)};
}

std::string dump_text(const Console& c) {
  std::string out =
      "// every setting a player may change, at its default. Copy the lines you want into\n"
      "// autoexec.cfg and make them yours; \"help <name>\" in the console says the same.\n";
  for (const Cvar* v : c.cvars().sorted()) {
    if ((v->flags & (kServer | kReadOnly | kCreated | kCheat)) != 0) continue;
    out += "\n// " + (v->help.empty() ? std::string("(no help)") : v->help) + " [" +
           range_text(*v) + "]\n";
    std::vector<ValueEntry> values;
    if (parse_values(v->values, values))
      for (const ValueEntry& e : values) out += "//   " + e.pattern + ": " + e.meaning + "\n";
    out += ((v->flags & kArchive) != 0 ? "seta " : "set ") + v->name + " " + saved(v->value) + "\n";
  }
  return out;
}

}  // namespace ge::console
