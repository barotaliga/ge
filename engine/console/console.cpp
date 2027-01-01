// The console's machinery: the buffer and its run, dispatch, aliases, files, keys, output,
// and problems. The built-in commands are registered from their own files.
//
// ge:summary The console's definitions: the buffer, dispatch, files, keys, problems
// ge:keywords console run dispatch exec_file append_command_line key
// ge:skill console
// ge:test tests/console_console_test.cpp
#include "console/console.hpp"
#include "console/preset.hpp"
#include "console/report.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <utility>

#include "console/cfg.hpp"
#include "console/lex.hpp"
#include "console/scope.hpp"
#include "console/words.hpp"
#include "core/output.hpp"
#include "core/replace_file.hpp"
#include "core/safe_path.hpp"

namespace ge::console {

const std::string& Args::operator[](size_t i) const {
  static const std::string kNone;
  return i < words.size() ? words[i] : kNone;
}

std::string Args::rest(size_t i) const { return rest_after(raw, i + 1); }

Console::Console(bool is_server) : cvars_(is_server) {
  register_builtin_commands(*this);
  register_script(*this);
  register_pattern_commands(*this);
  register_more_commands(*this);
  register_bind_commands(*this);
  register_undo_commands(*this);
  register_func_commands(*this);
  register_trace_command(*this);
  register_report_command(*this);
  cvars_.set_trace(
      [this](const Cvars::SetNote& n) { trace_.set(n, cvars_.scope(), current_, current_via_); });
}

Console::~Console() = default;

void Console::add_command(std::string_view name, std::string_view help, CommandFn fn,
                          uint32_t flags) {
  commands_[lower(name)] = Command{std::string(help), std::move(fn), flags, cvars_.layer(), {}, {}};
}

bool Console::has_command(std::string_view name) const {
  return commands_.count(lower(name)) != 0 || command_synonyms_.count(lower(name)) != 0;
}

bool Console::set_command_values(std::string_view name, std::string_view values) {
  const auto it = commands_.find(lower(name));
  if (it == commands_.end()) return false;
  it->second.values = std::string(values);
  return true;
}

bool Console::set_command_related(std::string_view name, std::string_view related) {
  const auto it = commands_.find(lower(name));
  if (it == commands_.end()) return false;
  it->second.related = std::string(related);
  return true;
}

bool Console::set_related(std::string_view name, std::string_view related) {
  bool found = set_command_related(name, related);
  if (Cvar* v = cvars_.find(name)) {
    v->related = std::string(related);
    found = true;
  }
  return found;
}

bool Console::remove_command(std::string_view name) { return commands_.erase(lower(name)) != 0; }

void Console::add_macro(std::string_view name, std::function<std::string()> fn, MacroKind kind,
                        std::string_view help) {
  std::string key = lower(name);
  if (kind == MacroKind::team)
    team_macros_.insert(key);
  else
    team_macros_.erase(key);
  if (help.empty())
    macro_help_.erase(key);
  else
    macro_help_[key] = std::string(help);
  macros_[std::move(key)] = std::move(fn);
}

void Console::add_game_func(std::string_view name, GameFn fn, MacroKind kind, std::string_view args,
                            std::string_view help) {
  game_funcs_[lower(name)] = {std::move(fn), kind == MacroKind::team, std::string(args),
                              std::string(help)};
}

std::vector<ValueDoc> Console::value_docs() const {
  std::vector<ValueDoc> out;
  out.reserve(macros_.size());
  for (const auto& [n, fn] : macros_) {
    const auto h = macro_help_.find(n);
    out.push_back({.name = n,
                   .args = {},
                   .help = h == macro_help_.end() ? std::string() : h->second,
                   .team = team_macros_.count(n) != 0});
  }
  return out;
}

std::vector<ValueDoc> Console::game_func_docs() const {
  std::vector<ValueDoc> out;
  out.reserve(game_funcs_.size());
  for (const auto& [n, f] : game_funcs_)
    out.push_back({.name = n, .args = f.args, .help = f.help, .team = f.team});
  return out;
}

bool Console::has_game_func(std::string_view name) const {
  return game_funcs_.count(lower(name)) != 0;
}

std::vector<std::pair<std::string, bool>> Console::game_funcs() const {
  std::vector<std::pair<std::string, bool>> out;
  out.reserve(game_funcs_.size());
  for (const auto& [n, f] : game_funcs_) out.emplace_back(n, f.team);
  return out;
}

bool Console::is_team_macro(std::string_view name) const {
  return team_macros_.count(lower(name)) != 0;
}

void Console::limit_team_macros(TeamMacroLimit limit) {
  for (std::string& a : limit.allowed) a = lower(a);
  macro_limit_ = std::move(limit);
}

const TeamMacroLimit* Console::team_macro_limit() const {
  if (!macro_limit_) return nullptr;
  return !macro_limit_->when || macro_limit_->when() ? &*macro_limit_ : nullptr;
}

void Console::quiet_triggers(TriggerQuiet quiet) { trigger_quiet_ = std::move(quiet); }

bool Console::triggers_quiet() const {
  return trigger_quiet_ && (!trigger_quiet_->when || trigger_quiet_->when());
}

void Console::limit_waits(std::string owner, int n, std::string why) {
  wait_owner_ = std::move(owner);
  wait_limit_ = n;
  wait_why_ = std::move(why);
  waits_in_row_ = 0;
}

std::vector<std::string> Console::macro_names() const {
  std::vector<std::string> out;
  out.reserve(macros_.size());
  for (const auto& [name, fn] : macros_) out.push_back(name);
  return out;
}

int64_t steady_now_ns() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

int64_t Button::take_held_ns(int64_t now_ns) {
  int64_t total = held_ns;
  held_ns = 0;
  if (down()) {
    if (now_ns > down_at_ns) total += now_ns - down_at_ns;
    down_at_ns = now_ns;
  }
  return total;
}

const Button* Console::button(std::string_view name) const {
  const auto it = buttons_.find(lower(name));
  return it == buttons_.end() ? nullptr : it->second.get();
}

bool Console::key_down(std::string_view name) const {
  std::string k;
  return normalize_key(name, k) && keys_down_.count(k) != 0;
}

Button& Console::add_button(std::string_view name, std::string_view help) {
  const std::string n = lower(name);
  auto& slot = buttons_[n];
  if (!slot) slot = std::make_unique<Button>();
  Button* b = slot.get();
  // The edge's time: the word after the key a bind passes (`Console::key`), else now.
  const auto edge = [](const Console&, const Args& a) {
    const int64_t t = a.size() > 2 ? std::strtoll(a[2].c_str(), nullptr, 10) : 0;
    return t > 0 ? t : steady_now_ns();
  };
  add_command("+" + n, help, [b, edge](Console& c, const Args& a) {
    if (b->held == 0) b->down_at_ns = edge(c, a);
    ++b->held;
    b->pressed = true;
  });
  // A server may let go of a button for the player (a classic program does at a respawn or an
  // intermission), never press one.
  add_command(
      "-" + n, help,
      [b, edge](Console& c, const Args& a) {
        if (b->held <= 0) return;
        --b->held;
        if (b->held == 0) {
          const int64_t t = edge(c, a);
          if (t > b->down_at_ns) b->held_ns += t - b->down_at_ns;
        }
      },
      kStuffable);
  return *b;
}

void Console::note_preset(const PresetTable& table) { presets_[std::string(table.name)] = &table; }

const PresetTable* Console::preset(std::string_view name) const {
  const auto it = presets_.find(name);
  return it == presets_.end() ? nullptr : it->second;
}

void Console::set_alias(std::string_view name, std::string_view body, bool temp) {
  aliases_[lower(name)] = Alias{std::string(body), temp};
}

bool Console::remove_alias(std::string_view name) { return aliases_.erase(lower(name)) > 0; }

void Console::keep_alias_defaults() {
  alias_defaults_.clear();
  for (const auto& [name, a] : aliases_)
    if (!a.temp) alias_defaults_.emplace(name, a.body);
}

int Console::drop_default_aliases() {
  const size_t before = aliases_.size();
  std::erase_if(aliases_, [this](const auto& kv) {
    const auto d = alias_defaults_.find(kv.first);
    return d != alias_defaults_.end() && d->second == kv.second.body;
  });
  alias_defaults_.clear();
  return static_cast<int>(before - aliases_.size());
}

const Origin* Console::created_at(std::string_view name) const {
  const auto it = created_.find(lower(name));
  return it == created_.end() ? nullptr : &it->second;
}

void Console::note_created(std::string_view name, const Origin& where) {
  created_.emplace(lower(name), where);
}

// ---- the buffer ----

std::string Console::without_gone_settings(std::string_view text, const Origin& where) {
  const bool older = text.starts_with(kOldSavedHeader);
  if (!older && !text.starts_with(kSavedHeader)) return std::string(text);
  // A name that is nothing here: no setting, no game's spelling of one, no command or alias.
  const auto gone_name = [this](const std::string& name) {
    return valid_name(name) && cvars_.find(name) == nullptr && cvars_.synonym(name) == nullptr &&
           !known_name(lower(name));
  };
  std::string out, gone;
  int dropped = 0, number = 0;
  for (size_t at = 0; at < text.size();) {
    ++number;
    size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view line = text.substr(at, end - at);
    at = end + 1;
    std::vector<std::string> w = tokenize(line);
    const bool seta = w.size() >= 2 && lower(w[0]) == "seta";
    // A save writes `set` for a default the player chose (Cvar::default_chosen) and for a game's
    // own value he chose (cvar.hpp LEFTOVERS).
    const bool chosen = w.size() == 3 && w[0] == "set";
    if (chosen)
      if (Cvar* c = cvars_.find(w[1]); c != nullptr) c->default_chosen = true;
    const std::string name = seta || chosen ? w[1] : w.empty() ? std::string() : w[0];
    std::string scope, base;
    const bool scoped = cvars_.split_scoped(name, scope, base);
    // Left out: a game's own value of a setting no game has (`seta q1:r_old 1`), in either file;
    // a setting written by its name alone that no game has (the newer file); and in the older
    // file, which wrote every setting with `seta`, any `seta` of a name no game has. The newer
    // file's other `seta` lines are the player's own variables, made again as they are read.
    const bool left_out = scoped ? (seta || w.size() >= 2) && gone_name(base)
                          : seta ? older && gone_name(name)
                                 : !older && w.size() >= 2 && gone_name(name);
    if (left_out) {
      // Held, not lost: a setting the game registers after this file ran takes its saved value
      // then (Cvars::hold_saved); one it never registers is gone, and the next save drops it.
      const size_t value_at = seta || chosen ? 2 : 1;
      if (!scoped && w.size() > value_at) {
        cvars_.hold_saved(name, w[value_at], chosen);
        trace_.held(name, w[value_at], {where.file, where.line + number - 1});
      }
      gone.append(gone.empty() ? "" : ", ").append(lower(name));
      ++dropped;
      out += "\n";  // the line kept as an empty one, so later lines keep their numbers
      continue;
    }
    out.append(line).append("\n");
  }
  // Said once, in the scrollback alone: nothing for the player to do. A setting registered later
  // takes its held value; the next save drops the rest.
  if (dropped > 0)
    print_quiet(where.file + ": " + std::to_string(dropped) +
                (dropped == 1 ? " setting the game has not registered was"
                              : " settings the game has not registered were") +
                " held until it does (or dropped at the next save): " + gone + ".");
  return out;
}

std::string Console::scopes_settled(std::string_view text, const Origin& where) {
  if (!may_have_scopes(text)) return std::string(text);
  for (const ScopePart& p : scope_parts(text)) {
    if (!p.mark) continue;
    for (const std::string& name : p.names) {
      if (!cvars_.scope_named(name).empty()) continue;
      Args at;
      at.where = {where.file, where.line + p.line - 1, where.remote};
      const Args* outer = std::exchange(current_, &at);
      error("scope " + name + ": no game here has that name, so its lines are passed over",
            "check the name", Problem::Severity::warning);
      current_ = outer;
    }
  }
  return with_scopes_settled(text, [&](const ScopePart& p) {
    std::string command(text.substr(p.from, p.to - p.from));
    if (p.names.empty()) return command;
    const std::vector<std::string> w = tokenize(command);
    const std::string verb = w.empty() ? std::string() : lower(w[0]);
    const bool set = verb == "set" || verb == "seta" || verb == "setinfo" || verb == "unset";
    const size_t at = set ? 1 : 0;
    const bool setting = w.size() > at + (verb == "unset" ? 0 : 1) && (set || !known_name(verb)) &&
                         (cvars_.find(w[at]) != nullptr || cvars_.synonym(w[at]) != nullptr);
    if (!setting || cvars_.scope().empty())  // no game's values are kept apart here
      return std::ranges::any_of(p.names, [&](const std::string& n) { return cvars_.in_scope(n); })
                 ? command
                 : std::string();
    std::string out;
    for (const std::string& n : p.names) {
      const std::string scope = cvars_.scope_named(n);
      if (scope.empty()) continue;
      if (!out.empty()) out += "; ";
      if (set) out += verb + " ";
      out += scope + ":" + rest_after(command, at);
    }
    return out;
  });
}

void Console::append(std::string_view text, Source source, const Origin& where) {
  // UNDO: a line typed (or a host's `execute`) is a step; a file's, the command line's and the
  // server's are not.
  const bool here = where.file.empty() || where.file == "console";
  const bool step = source == Source::local && here;
  const bool typed = here || where.file == kCommandLine;
  if (step) ++last_step_;
  const std::string kept = where.file.empty() ? std::string(text)
                           : typed            ? without_gone_settings(text, where)
                                   : without_gone_settings(scopes_settled(text, where), where);
  for (Line& l : split_commands(kept)) {
    Origin o = where;
    if (!o.file.empty()) o.line = where.line + l.line - 1;
    // A file's line is a config's; one typed or on the command line is the player's hand.
    const bool config = !typed && !where.file.empty();
    Entry e{std::move(l.text), source, std::move(o), 0, {}, false, 0, {}, config};
    if (step) {
      e.step = last_step_;
      e.line = std::string(text);
    }
    buffer_.push_back(std::move(e));
  }
}

void Console::queue_front(std::string_view text, Source source, const Origin& where, int depth,
                          const std::string& via, bool keep_lines) {
  std::vector<Line> lines = split_commands(text);
  // A file's own lines are a config's. What an alias, a function or an `if` runs is what the line
  // that ran it is, wherever the body was written.
  const bool config = keep_lines || (cvars_.reading_config() && !where.file.empty());
  for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
    Origin o = where;
    if (keep_lines) o.line = it->line;
    buffer_.push_front({std::move(it->text), source, std::move(o), depth, via, held_by_team(),
                        current_step_, current_line_, config});
  }
}

void Console::insert(std::string_view text, Source source, const Origin& where) {
  queue_front(text, source, where, current_depth_, current_via_, false);
}

void Console::sleep(double seconds) {
  waiting_ = true;
  if (clock_) wake_s_ = clock_() + (seconds > 0 ? seconds : 0);
}

int Console::run() {
  int n = 0;
  if (sleeping()) return 0;  // a recipe's `sleep`: nothing runs until the host's time passes it
  if (held_runs_ > 0 && !buffer_.empty()) {  // `wait n`: this frame is one of the n
    --held_runs_;
    return 0;
  }
  held_runs_ = 0;
  waiting_ = false;
  for (Entry& e : buffer_) e.depth = 0;  // a loop across frames waits, so it is not runaway
  while (!buffer_.empty() && !waiting_) {
    if (n >= kMaxPerRun) {
      error("the command buffer ran " + std::to_string(kMaxPerRun) +
                " commands in one frame and stopped",
            "an alias loops with no wait in it: break the loop, or add a wait");
      buffer_.clear();
      break;
    }
    Entry e = std::move(buffer_.front());
    buffer_.pop_front();
    if (e.step != open_id_) open_step(e);
    run_entry(e);
    ++n;
  }
  if (open_id_ != 0 && (buffer_.empty() || buffer_.front().step != open_id_)) close_step();
  // A ruleset's wait limit: a script may not spread itself over frames past it.
  waits_in_row_ = waiting_ && !buffer_.empty() ? waits_in_row_ + 1 : 0;
  if (wait_limit_ > 0 && waits_in_row_ > wait_limit_) {
    buffer_.clear();
    waits_in_row_ = 0;
    print(wait_why_);
  }
  return n;
}

void Console::run_entry(Entry& e) {
  const bool config = cvars_.reading_config();
  const bool said = cvars_.noting_said();
  cvars_.set_reading_config(e.config);
  cvars_.set_noting_said(e.config || !e.where.file.empty());
  dispatch(e);
  cvars_.set_reading_config(config);
  cvars_.set_noting_said(said);
}

void Console::past_sleep(const std::function<void()>& work) {
  std::deque<Entry> held = std::exchange(buffer_, {});
  const double wake = std::exchange(wake_s_, -1e300);
  work();
  for (Entry& e : held) buffer_.push_back(std::move(e));  // after what the work left, if any
  wake_s_ = std::max(wake, wake_s_);
}

int Console::execute(std::string_view text, Source source, const Origin& where) {
  if (sleeping()) {  // a recipe's `sleep` holds the buffer: the host's line runs now, past it
    int n = 0;
    past_sleep([&] { n = execute(text, source, where); });
    return n;
  }
  append(text, source, where);
  int n = 0;
  int frames = 0;
  while (pending() && frames++ < kMaxFrames) n += run();
  return n;
}

void Console::run_now(std::string_view command, Source source) {
  // Field by field: GCC 15 reads the braced form's `{}` origin as a string used uninitialized
  // (-Wmaybe-uninitialized), which -Werror stops.
  Entry e;
  e.text = std::string(command);
  e.source = source;
  e.depth = current_depth_;
  e.via = current_via_;
  e.team = held_by_team();
  e.step = current_step_;
  e.line = current_line_;
  dispatch(e);
}

std::string Console::expand_text(std::string_view text) const {
  return expand(text, [this](std::string_view name, std::string& out) {
    const std::string key = lower(name);
    const auto m = macros_.find(key);
    if (const std::string* v = var(key); v != nullptr) {  // a script's variable
      out = *v;
      return true;
    }
    if (m != macros_.end()) {
      out = m->second();
      if (team_macros_.count(key) != 0) {
        expanded_team_ = true;
        ++team_reads_;
      }
    } else if (auto value = cvars_.value_of(key)) {  // a setting, by any name it has
      out = std::move(*value);
    } else {
      return false;
    }
    const Cvar* width = width_prefix_.empty() ? nullptr : cvars_.find(width_prefix_ + key);
    if (width != nullptr) {  // a column the player set: `tp_length_health 3`
      const int n = std::clamp(std::atoi(width->value.c_str()), 0, 40);
      const Cvar* align = cvars_.find(align_prefix_ + key);
      const char a =
          align == nullptr || align->value.empty()
              ? 'l'
              : static_cast<char>(std::tolower(static_cast<unsigned char>(align->value[0])));
      if (n > 0) out = fit_width(out, n, a);
    }
    return true;
  });
}

void Console::gate_command(std::string_view name, CommandGate gate) {
  gates_[lower(name)] = std::move(gate);
}

int Console::ungate(std::string_view owner) {
  int n = 0;
  if (macro_limit_ && macro_limit_->owner == owner) {
    macro_limit_.reset();
    ++n;
  }
  if (trigger_quiet_ && trigger_quiet_->owner == owner) {
    trigger_quiet_.reset();
    ++n;
  }
  if (wait_limit_ != 0 && wait_owner_ == owner) {
    limit_waits({}, 0, {});
    ++n;
  }
  for (auto it = gates_.begin(); it != gates_.end();)
    if (it->second.owner == owner) {
      it = gates_.erase(it);
      ++n;
    } else {
      ++it;
    }
  return n;
}

const CommandGate* Console::gate_of(std::string_view name) const {
  const auto g = gates_.find(lower(name));
  if (g == gates_.end()) return nullptr;
  return !g->second.when || g->second.when() ? &g->second : nullptr;
}

void Console::dispatch(Entry& e) {
  if (e.depth > kMaxDepth) {
    Args where;
    where.where = e.where;
    current_ = &where;
    error("'" + e.via + "' calls itself more than " + std::to_string(kMaxDepth) +
              " times deep and was stopped",
          "break the loop in '" + e.via + "', or put a wait in it to run once a frame");
    current_ = nullptr;
    // Drop what the runaway queued at this depth or deeper.
    while (!buffer_.empty() && buffer_.front().depth > kMaxDepth) buffer_.pop_front();
    return;
  }
  std::vector<std::string> first = tokenize(e.text);
  if (first.empty()) return;
  std::string name = lower(first[0]);
  // A `+` or `-` marks only a button's press and release. On a plain command (or alias) it is
  // dropped: `+coopgame 2` runs `coopgame 2`, and the `-coopgame` a key bound to it sends on its
  // release runs nothing.
  if (name.size() > 1 && (name[0] == '+' || name[0] == '-') && !known_name(name) &&
      known_name(name.substr(1))) {
    if (name[0] == '-') return;
    e.text.erase(e.text.find('+'), 1);
    first[0].erase(0, 1);
    name.erase(0, 1);
  }
  // A game's own spelling of one of our commands (`add_command_synonym`): ours runs; a game's own
  // meaning of one of our names (`add_command_own`) runs in place of ours.
  if (const auto syn = command_synonyms_.find(name);
      syn != command_synonyms_.end() && (syn->second.own || commands_.count(name) == 0) &&
      (syn->second.own || cvars_.synonyms_on()))
    name = syn->second.target;
  const auto cmd = commands_.find(name);
  const bool expand_it = cmd == commands_.end() || (cmd->second.flags & kNoExpand) == 0;

  Args args;
  const bool outer_expanded = expanded_team_;
  expanded_team_ = false;
  args.raw = expand_it ? expand_text(e.text) : e.text;
  const bool used_team = expanded_team_ || e.team;
  args.words = expand_it ? tokenize(args.raw) : std::move(first);
  if (args.words.empty()) {
    expanded_team_ = outer_expanded;
    return;
  }
  args.source = e.source;
  args.where = e.where;

  const Args* outer = current_;
  const int outer_depth = current_depth_;
  const std::string outer_via = current_via_;
  const bool outer_team = current_team_;
  const uint32_t outer_step = current_step_;
  std::string outer_line = std::move(current_line_);
  current_ = &args;
  current_depth_ = e.depth;
  current_via_ = e.via;
  current_step_ = e.step;
  current_line_ = e.line;

  const TeamMacroLimit* limit =
      used_team && e.source != Source::server ? team_macro_limit() : nullptr;
  if (limit != nullptr) current_team_ = true;  // what it runs (`if`'s branch) is held too
  if (limit != nullptr &&
      std::find(limit->allowed.begin(), limit->allowed.end(), name) == limit->allowed.end()) {
    print(name + limit->why);  // a ruleset's refusal reads as the game's words
  } else if (cmd != commands_.end()) {
    if (e.source == Source::server && (cmd->second.flags & kStuffable) == 0) {
      // Refused quietly: servers stuff such lines all the time (`-attack` on a map change), and the
      // player can do nothing about it. The `console` channel at debug keeps it for a reader.
      quiet_error("the server may not run '" + name + "' here",
                  "nothing to do: a server's stuffed text runs only the commands a game allows");
    } else if (const CommandGate* g = e.source != Source::server ? gate_of(name) : nullptr; g) {
      print(g->why);  // a ruleset's refusal reads as the game's words
    } else {
      trace_.ran(name, args);
      cmd->second.fn(*this, args);
    }
  } else if (const auto al = aliases_.find(name); al != aliases_.end()) {
    if (e.source == Source::server) {
      quiet_error("the server may not run the alias '" + name + "'",
                  "nothing to do: a server's stuffed text runs no player alias");
    } else {
      // The body runs before what followed the call, one level deeper.
      const std::string body = substitute_args(al->second.body, args.words);
      queue_front(body, e.source, e.where, e.depth + 1, name, false);
    }
  } else if (funcs_.count(name) != 0) {
    if (e.source == Source::server) {
      quiet_error("the server may not run the function '" + name + "'",
                  "nothing to do: a server's stuffed text runs no player function");
    } else {
      std::string result, why;
      const std::vector<std::string> given(args.words.begin() + 1, args.words.end());
      if (!call_func(name, given, result, why)) error(why, "check the function " + name);
    }
  } else if (Cvar* c = cvars_.find(name)) {
    if (args.size() == 1) {
      // As much as con_describe asks (the drop-down console's; all where there is none).
      const Cvar* detail = cvars_.find("con_describe");
      for (const std::string& line :
           setting_answer(*this, *c, detail != nullptr ? detail->integer() : kAnswerFull))
        print(line);
    } else {
      const SetResult r = cvars_.set(name, args[1], e.source);
      if (r == SetResult::latched)
        print(c->name + " will be \"" + c->latched + "\" after a restart (it is latched)");
      const std::string why = set_result_text(r, *c);
      if (!why.empty()) error(why, "");
    }
  } else if (const Synonym* mapped = cvars_.synonym(name); mapped != nullptr && mapped->mapped()) {
    // A game's spelling with values of its own: what it sets in ours said beside it, typed or
    // asked, so the player sees the setting it reaches ("r_drawhud 1 (scr_draw2d: 2)").
    if (args.size() == 1) {
      print("\"" + mapped->name + "\" is \"" + cvars_.synonym_value(*mapped) + "\" (" +
            mapped->target->name + ": " + mapped->target->value + "); it takes " +
            Cvars::mapped_words(*mapped));
    } else {
      const SetResult r = cvars_.set(name, args[1], e.source);
      const std::string why = set_result_text(r, mapped->name);
      if (!why.empty())
        error(why, "its values: " + Cvars::mapped_words(*mapped));
      else if (e.where.file.empty())
        print(mapped->name + " " + args[1] + " (" + mapped->target->name + ": " +
              cvars_.mapped_value(*mapped, args[1]) + ")");
    }
  } else if (const Synonym* syn = cvars_.synonym(name)) {  // a part of another setting
    if (args.size() == 1) {
      print("\"" + syn->name + "\" is \"" + cvars_.synonym_value(*syn) + "\" (part of " +
            syn->target->name + " \"" + syn->target->value + "\")");
    } else {
      const std::string why = set_result_text(cvars_.set(name, args[1], e.source), syn->name);
      if (!why.empty()) error(why, "");
    }
  } else if (std::string scope, base; cvars_.split_scoped(name, scope, base)) {
    // `<game>:<name> [value]`: that game's own value of a setting (cvar.hpp § SCOPES).
    const Cvar* v = cvars_.find(base);
    if (v == nullptr) {
      error(set_result_text(SetResult::unknown, base), "");
    } else if (args.size() == 1) {
      const auto it = v->scoped.find(scope);
      print(it == v->scoped.end()
                ? scope + " has no value of its own for " + v->name + " (it uses \"" +
                      (v->scoped.empty() ? v->value : v->common) + "\")"
                : scope + ":" + v->name + " is \"" + it->second + "\"");
    } else {
      std::string value = args[1];
      for (size_t i = 2; i < args.size(); ++i) value += " " + args[i];
      const std::string why = set_result_text(cvars_.set_scoped(scope, base, value, e.source), *v);
      if (!why.empty()) error(why, "");
    }
  } else if (unknown_ && unknown_(args)) {
    // the host's own command
  } else {
    const std::string near = suggest(name);
    error("unknown command '" + name + "'",
          near.empty() ? "type cmdlist or cvarlist for the names" : "did you mean '" + near + "'?");
  }
  current_ = outer;
  current_depth_ = outer_depth;
  current_via_ = outer_via;
  current_step_ = outer_step;
  current_line_ = std::move(outer_line);
  current_team_ = outer_team;
  expanded_team_ = outer_expanded;
}

bool Console::held_by_team() const {
  // A command that expands its own words (`if`) and met a team macro holds what it runs too.
  return current_team_ || (current_ != nullptr && expanded_team_ &&
                           current_->source != Source::server && team_macro_limit() != nullptr);
}

// ---- files ----

void Console::set_search_path(std::vector<std::filesystem::path> dirs) {
  search_ = std::move(dirs);
}

void Console::set_files(Reader read, Writer write) {
  reader_ = std::move(read);
  writer_ = std::move(write);
}

void Console::set_fallback_reader(Reader read) { fallback_ = std::move(read); }

void Console::with_files(Reader read, const std::function<void()>& run) {
  Reader reader = std::exchange(reader_, std::move(read));
  Reader fallback = std::exchange(fallback_, nullptr);
  std::filesystem::path config = std::exchange(config_, {});  // config.cfg from the pack too
  run();
  reader_ = std::move(reader);
  fallback_ = std::move(fallback);
  config_ = std::move(config);
}

bool operators_words(Source source, const Origin& from) {
  return source != Source::server && !from.remote &&
         (from.file.empty() || from.file == kCommandLine);
}

bool Console::read_file(std::string_view name, std::string& text) const {
  if (!config_.empty() && name == kConfigFile) {
    std::ifstream in(config_, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    return true;
  }
  if (reader_) return reader_(name, text);
  std::vector<std::filesystem::path> dirs = search_;
  if (dirs.empty()) dirs.emplace_back(".");
  for (const auto& d : dirs) {
    std::ifstream in(d / std::filesystem::path(std::string(name)), std::ios::binary);
    if (!in) continue;
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    return true;
  }
  return fallback_ && fallback_(name, text);
}

bool Console::write_file(std::string_view name, std::string_view text) const {
  if (files_held_) return true;
  if (!config_.empty() && name == kConfigFile) {
    std::error_code ec;
    if (config_.has_parent_path()) std::filesystem::create_directories(config_.parent_path(), ec);
    return core::replace_file(config_, text);
  }
  if (writer_) return writer_(name, text);
  const std::filesystem::path dir = search_.empty() ? std::filesystem::path(".") : search_[0];
  std::error_code ec;
  const std::filesystem::path path = dir / std::filesystem::path(std::string(name));
  std::filesystem::create_directories(path.parent_path(), ec);  // a folder in the name made too
  return core::replace_file(path, text);
}

bool Console::exec_file(std::string_view name, Source source, const Origin& from) {
  const std::string file = cfg_file_name(name);
  std::string text;
  const bool inside = operators_words(source, from) || core::stays_inside(file);
  if (!inside || !read_file(file, text)) {
    Args where;
    where.where = from;
    const Args* outer = current_;
    if (current_ == nullptr) current_ = &where;
    if (!inside)
      error("couldn't exec " + file + ": the name leads out of the game's folders",
            "name a file inside them, without a drive, a leading / or ..");
    else
      error("couldn't exec " + file + ": not found",
            search_.empty() ? "check the name; files are read from the current directory"
                            : "check the name; files are read from " + search_[0].string());
    current_ = outer;
    return false;
  }
  trace_.read({.name = file, .path = file_path(file), .from = from});
  // The loaded game's own values beside it (name.<game>.cfg, cfg_save's pair) stand over it.
  if (const std::string own = game_file(file, cvars_.scope()); !own.empty()) {
    std::string mine;
    if (read_file(own, mine)) {
      trace_.read({.name = own, .path = file_path(own), .from = from});
      queue_front(scopes_settled(mine, Origin{own, 1}), source, Origin{own, 1}, current_depth_ + 1,
                  own, true);
    }
  }
  const Origin first{file, 1};
  queue_front(without_gone_settings(scopes_settled(text, first), first), source, first,
              current_depth_ + 1, file, true);
  return true;
}

void Console::append_file(std::string_view name, std::string_view path, std::string_view text,
                          Source source) {
  trace_.read({.name = std::string(name), .path = std::string(path), .from = {}});
  append(text, source, Origin{std::string(name), 1});
}

std::string game_file(std::string_view file, std::string_view scope) {
  if (scope.empty()) return {};
  const std::filesystem::path p{std::string(file)};
  const std::string tail = "." + std::string(scope);
  const std::string stem = p.stem().string();
  if (stem.size() >= tail.size() && stem.compare(stem.size() - tail.size(), tail.size(), tail) == 0)
    return {};  // already the game's own file
  return (p.parent_path() / (stem + tail + p.extension().string())).string();
}

bool Console::known_name(const std::string& name) const {
  return commands_.count(name) != 0 || aliases_.count(name) != 0 ||
         command_synonyms_.count(name) != 0 || funcs_.count(name) != 0;
}

void Console::add_command_synonym(std::string_view name, std::string_view target) {
  command_synonyms_[lower(name)] = {lower(target), cvars_.layer()};
}

void Console::add_command_own(std::string_view name, std::string_view target) {
  command_synonyms_[lower(name)] = {lower(target), cvars_.layer(), true};
}

std::vector<std::pair<std::string, std::string>> Console::command_synonyms() const {
  std::vector<std::pair<std::string, std::string>> out;
  out.reserve(command_synonyms_.size());
  for (const auto& [name, s] : command_synonyms_) out.emplace_back(name, s.target);
  return out;
}

int Console::drop_layer(std::string_view layer) {
  const std::string key = lower(layer);
  const size_t names = command_synonyms_.size();
  std::erase_if(command_synonyms_, [&key](const auto& kv) { return kv.second.layer == key; });
  return cvars_.drop_layer(key) + static_cast<int>(names - command_synonyms_.size());
}

int Console::append_command_line(const std::vector<std::string>& args) {
  int n = 0;
  std::string cur;
  auto flush = [&] {
    if (!cur.empty()) {
      append(cur, Source::local, Origin{std::string(kCommandLine), 0});
      ++n;
    }
    cur.clear();
  };
  for (const std::string& a : args) {
    if (!a.empty() && a[0] == '+' && a.size() > 1) {
      flush();
      cur = a.substr(1);
    } else if (!cur.empty()) {
      cur += " " + quote(a);
    } else {
      cur = a;  // a command with no `+` in front: its line runs to the next `+`
    }
  }
  flush();
  if (n > 0) trace_.read({.name = std::string(kCommandLine), .path = {}, .from = {}});
  return n;
}

// ---- output and problems ----

void Console::set_sink(std::function<void(std::string_view)> sink) { sink_ = std::move(sink); }

void Console::print(std::string_view line) {
  if (tap_) tap_(line);
  if (sink_) {
    sink_(line);
  } else {
    output_.emplace_back(line);
  }
}

void Console::print_quiet(std::string_view line) {
  const bool was = quiet_;
  quiet_ = true;
  print(line);
  quiet_ = was;
}

void Console::message(std::string_view line) {
  print(line);
  fire_triggers(line);
}

void Console::fire_triggers(std::string_view line) { fire_triggers(line, -1, false); }

void Console::fire_triggers(std::string_view line, int level, bool team) {
  if (triggers_quiet()) return;  // a ruleset's match: no line runs a player's script
  // The newest trigger first, as each queues its alias at the front.
  for (const Trigger& t : triggers_) {
    if (t.match.empty() || line.find(t.match) == std::string_view::npos) continue;
    if (level >= 0 && t.level != level &&
        !(t.level == kTriggerTeam && level == kTriggerChat && team))
      continue;
    if (aliases_.count(t.alias) == 0 && level >= 0) {
      print("trigger \"" + t.alias + "\" has no matching alias");
      continue;
    }
    trigger_match_ = std::string(line.substr(0, 255));
    queue_front(t.alias, Source::local, {}, current_depth_ + 1, t.alias, false);
  }
}

void Console::error(std::string_view what, std::string_view next, Problem::Severity severity) {
  Problem p;
  p.severity = severity;
  if (current_ != nullptr) p.where = current_->where;
  p.what = std::string(what);
  p.next = std::string(next);
  std::string line;
  if (!p.where.file.empty()) line = p.where.file + ":" + std::to_string(p.where.line) + ": ";
  line += p.what;
  if (!p.next.empty()) line += " (" + p.next + ")";
  print(line);
  problems_.push_back(std::move(p));
}

void Console::quiet_error(std::string_view what, std::string_view next) {
  static const core::output::Channel ch = core::output::channel("console");
  Problem p;
  if (current_ != nullptr) p.where = current_->where;
  p.what = std::string(what);
  p.next = std::string(next);
  core::output::log_on(ch, core::output::Level::debug, p.what + "; next: " + p.next);
  problems_.push_back(std::move(p));
}

// ---- keys ----

void Console::key(std::string_view name, bool down, BindMode mode, int64_t at_ns) {
  std::string k;
  if (!normalize_key(name, k)) return;
  bool first = false;  // a press, not a repeat of a key held
  // The edge's time rides on the `+`/`-` line after the key, so a button reads its own edge
  // however late the buffer runs it.
  const std::string when = " " + std::to_string(at_ns != 0 ? at_ns : steady_now_ns());
  if (down)
    first = keys_down_.insert(k).second;
  else
    keys_down_.erase(k);
  if (!down) {
    const auto it = held_.find(k);
    if (it == held_.end()) return;
    std::string up = it->second;
    up[0] = '-';
    held_.erase(it);
    append(up + " " + k + when);
    return;
  }
  std::string cmd = binds_.get(mode, k);
  if (cmd.empty()) {
    const size_t plus = k.rfind('+');
    if (plus != std::string::npos && plus + 1 < k.size())
      cmd = binds_.get(mode, k.substr(plus + 1));
  }
  if (cmd.empty()) {
    if (first && unbound_key_) unbound_key_(k, mode);
    return;
  }
  // A bind that is an `if` (`bindif`) takes its branch now, so a `+` branch is released as the
  // press took it, whatever the condition says by then.
  if (const std::vector<std::string> head = tokenize(cmd);
      !head.empty() && lower(head[0]) == "if") {
    if (held_.count(k) != 0) return;  // a repeat of a held key
    std::string branch;
    const uint64_t reads = team_reads_;
    if (!if_branch(*this, cmd, branch) || branch.empty()) return;
    cmd = std::move(branch);
    if (team_reads_ != reads && team_macro_limit() != nullptr) {
      // The press read a team value: what it runs is held to the ruleset's limit.
      const size_t before = buffer_.size();
      append(cmd[0] == '+' ? cmd + " " + k + when : cmd);
      for (size_t i = before; i < buffer_.size(); ++i) buffer_[i].team = true;
      if (cmd[0] == '+') {
        const std::vector<std::string> w = tokenize(cmd);
        held_[k] = w.empty() ? cmd : w[0];
      }
      return;
    }
  }
  if (cmd[0] == '+') {
    if (held_.count(k) != 0) return;  // a repeat of a held key
    const std::vector<std::string> w = tokenize(cmd);
    held_[k] = w.empty() ? cmd : w[0];
    append(cmd + " " + k + when);
    return;
  }
  append(cmd);
}

}  // namespace ge::console
