// The trace, defined: reads and sets kept, the set in force worked out, and `cfg_trace`'s words.
//
// ge:summary The trace's definitions: reads and sets kept, in_force, the cfg_trace command
// ge:keywords cfg_trace trace in_force idle_reason trace_reads trace_setting file_path
// ge:keywords register_trace_command
// ge:skill console
// ge:test tests/console_trace_test.cpp
#include "console/trace.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <system_error>
#include <utility>

#include "console/cfg.hpp"
#include "console/console.hpp"
#include "console/words.hpp"

namespace ge::console {

namespace {

constexpr size_t kByLetters = 48;  // of the command that set it, as printed

// What a config is made of, each told by the trace, the binds, the aliases or the reads.
constexpr std::array<std::string_view, 21> kConfigLines = {
    "set",  "seta",     "setu",       "sets",  "setinfo",   "serverinfo", "unset",
    "bind", "unbind",   "unbindall",  "alias", "tempalias", "unalias",    "unaliasall",
    "exec", "cfg_load", "cfg_report", "echo",  "_echo",     "wait",       "if"};

bool same_text(std::string_view a, std::string_view b) {
  double x = 0, y = 0;
  return a == b || (parse_number(a, x) && parse_number(b, y) && x == y);
}

// The command or alias behind a set of `name`, or "" when the line was a plain set of it.
std::string set_by(const Args& line, const std::string& via, const std::string& name,
                   std::string_view as) {
  std::string first = lower(line[0]);
  if (!via.empty() && via != line.where.file) return "the alias " + via;
  if (const size_t colon = first.find(':'); colon != std::string::npos) first.erase(0, colon + 1);
  for (const std::string_view plain : {"set", "seta", "setu", "sets", "setinfo", "serverinfo"})
    if (first == plain) return {};
  if (first == name || first == as) return {};
  if (line.raw.size() <= kByLetters) return line.raw;
  return line.raw.substr(0, kByLetters) + "...";
}

bool taken(SetResult r) {
  return r == SetResult::changed || r == SetResult::same || r == SetResult::latched ||
         r == SetResult::locked;  // the player's own value, in force once the lock is gone
}

std::string place(const Origin& o) {
  if (o.file == kCommandLine) return "the command line";
  std::string out = o.file;
  if (o.line > 0) out += " line " + std::to_string(o.line);
  return out;
}

std::string place(const TraceSet& s) {
  if (s.how == TraceSet::How::back || s.source == Source::code) return "the game";
  if (s.source == Source::server) return "the server";
  if (s.where.remote) return "a remote console";
  if (s.where.file == kTypedLine) return "the console";
  if (!s.where.file.empty()) return place(s.where);
  return s.line ? "the console, a key or a menu" : "a menu or a start option";
}

std::string in_quotes(std::string_view v) {
  std::string out = "\"";
  return out.append(v).append("\"");
}

std::string counted(int n, const char* one, const char* many) {
  return std::to_string(n) + " " + (n == 1 ? one : many);
}

}  // namespace

bool set_taken(const TraceSet& s) { return taken(s.result); }
std::string set_place(const TraceSet& s) { return place(s); }

std::string idle_reason(const Console& c, const Cvar& v) {
  if (std::string note = c.idle_note(v); !note.empty()) return note;
  for (size_t at = v.name.rfind('_'); at != std::string::npos && at > 0;
       at = v.name.rfind('_', at - 1)) {
    const Cvar* p = c.cvars().find(std::string_view(v.name).substr(0, at));
    if (p == nullptr) continue;
    const std::string means = lower(value_meaning(*p, p->value));
    const bool off = means.empty() ? p->kind == CvarKind::boolean && !p->on()
                                   : means == "off" || means.starts_with("off ") ||
                                         means.starts_with("off,") || means.starts_with("off.") ||
                                         means.starts_with("off:") || means.starts_with("off;");
    if (off) return p->name + ", which it belongs to, is " + p->value + " (off).";
  }
  return {};
}

void Trace::read(TraceRead r) {
  reads_.push_back(std::move(r));
  if (reads_.size() <= kTraceReads) return;
  reads_.pop_front();
  ++dropped_reads_;
}

void Trace::ran(const std::string& name, const Args& line) {
  const std::string& file = line.where.file;
  if (line.source != Source::local || file.empty() || file == kTypedLine || file == kCommandLine ||
      ran_.size() >= kTraceRan ||
      std::find(kConfigLines.begin(), kConfigLines.end(), name) != kConfigLines.end())
    return;
  ran_.push_back({name, line.raw, line.where});
}

void Trace::keep(const std::string& name, TraceSet s) {
  Of& of = of_[name];
  // A slider dragged, a value the program moves every frame: one set, counted.
  const bool loose = s.where.file.empty() && s.how != TraceSet::How::held;
  if (loose && !of.sets.empty()) {
    TraceSet& last = of.sets.back();
    if (last.where.file.empty() && last.how == s.how && last.source == s.source &&
        last.line == s.line && last.by == s.by && last.as == s.as && last.scope == s.scope &&
        last.note == s.note && taken(last.result) == taken(s.result)) {
      s.times = last.times + 1;
      last = std::move(s);
      return;
    }
  }
  of.sets.push_back(std::move(s));
  if (of.sets.size() <= kTraceSets) return;
  of.sets.pop_front();
  ++of.dropped;
}

void Trace::set(const Cvars::SetNote& n, const std::string& game, const Args* line,
                const std::string& via) {
  if (n.why == kHeldGiven) {  // the saved value held for it, now the setting's
    const auto it = of_.find(n.cvar.name);
    if (it == of_.end()) return;
    for (auto s = it->second.sets.rbegin(); s != it->second.sets.rend(); ++s)
      if (s->how == TraceSet::How::held) {
        s->how = TraceSet::How::set;
        s->left = n.cvar.value;
        return;
      }
    return;
  }
  TraceSet s;
  s.source = n.source;
  s.as = std::string(n.as);
  s.scope = std::string(n.scope);
  s.value = std::string(n.value);
  s.result = n.result;
  s.note = std::string(n.why);
  if (!n.why.empty()) s.how = TraceSet::How::back;
  // A value waiting (another game's, the common one under this game's own, one a lock keeps for
  // later) or refused is as asked; else what the setting holds now.
  const bool live = s.scope.empty() ? n.cvar.scoped.count(game) == 0 : s.scope == game;
  s.left = n.result == SetResult::latched ? n.cvar.latched
           : live && (n.result == SetResult::changed || n.result == SetResult::same) ? n.cvar.value
                                                                                     : s.value;
  if (line != nullptr && s.how == TraceSet::How::set) {
    s.line = true;
    s.where = line->where;
    s.by = set_by(*line, via, n.cvar.name, n.as);
    if (taken(s.result) && !s.where.file.empty())
      for (auto r = reads_.rbegin(); r != reads_.rend(); ++r)
        if (r->found && r->name == s.where.file) {
          ++r->sets;
          break;
        }
  }
  keep(n.cvar.name, std::move(s));
}

void Trace::held(std::string_view name, std::string_view value, const Origin& where) {
  TraceSet s;
  s.how = TraceSet::How::held;
  s.where = where;
  s.line = true;
  s.value = s.left = std::string(value);
  keep(lower(name), std::move(s));
}

const std::deque<TraceSet>* Trace::sets(std::string_view name) const {
  const auto it = of_.find(name);
  return it == of_.end() ? nullptr : &it->second.sets;
}

int Trace::dropped(std::string_view name) const {
  const auto it = of_.find(name);
  return it == of_.end() ? 0 : it->second.dropped;
}

int in_force(const Console& c, const Cvar& v, InForce& why) {
  if (v.lock) {
    why = InForce::lock;
    return -1;
  }
  if (!v.implied_by.empty()) {
    why = InForce::macro;
    return -1;
  }
  const std::string& game = c.cvars().scope();
  const bool own = v.scoped.count(game) != 0;
  if (const std::deque<TraceSet>* sets = c.trace().sets(v.name)) {
    bool newest = true;
    for (size_t i = sets->size(); i-- > 0;) {
      const TraceSet& s = (*sets)[i];
      if (s.how == TraceSet::How::held || !taken(s.result)) continue;
      if (own ? s.scope != game : !s.scope.empty()) continue;
      if (same_text(s.left, v.value)) {
        why = InForce::set;
        return static_cast<int>(i);
      }
      // One that waits for a restart leaves an earlier set in force; past any other, something the
      // trace was not told of moved the value.
      if (!(newest && v.has_latched && same_text(s.left, v.latched))) {
        why = InForce::elsewhere;
        return -1;
      }
      newest = false;
    }
  }
  why = same_text(v.value, v.fallback) ? InForce::fallback : InForce::elsewhere;
  return -1;
}

std::vector<std::string> trace_reads(const Console& c) {
  const Trace& t = c.trace();
  std::vector<std::string> out, missing;
  int n = t.dropped_reads();
  for (const TraceRead& r : t.reads()) {
    if (!r.found) {
      if (std::find(missing.begin(), missing.end(), r.name) == missing.end())
        missing.push_back(r.name);
      continue;
    }
    std::string row = "  " + std::to_string(++n) + ". " +
                      (r.name == kCommandLine ? std::string("the command line") : r.name);
    if (r.from.file == kTypedLine)
      row += ", run from the console";
    else if (!r.from.file.empty())
      row += ", run by " + place(r.from);
    row += ": " + counted(r.sets, "setting", "settings");
    if (!r.path.empty()) row += " (" + r.path + ")";
    out.push_back(std::move(row));
  }
  if (out.empty())
    out.emplace_back("No config has been read.");
  else
    out.insert(out.begin(), "Configs read, in this order (a later one wins):");
  if (t.dropped_reads() > 0)
    out.insert(out.begin() + 1,
               "  (the first " + std::to_string(t.dropped_reads()) + " are no longer kept)");
  std::string names;
  for (const std::string& m : missing) {
    const bool later = std::any_of(t.reads().begin(), t.reads().end(),
                                   [&m](const TraceRead& r) { return r.found && r.name == m; });
    if (!later) names.append(names.empty() ? "" : ", ").append(m);
  }
  if (!names.empty()) out.push_back("Looked for and not there: " + names + ".");
  out.emplace_back("cfg_trace <name> shows every place that set a setting.");
  return out;
}

namespace {

// What stands after a set's value: what set it, for which game, and why it does not count.
std::string remarks(const Console& c, const Cvar* v, const TraceSet& s, bool waits) {
  std::vector<std::string> all;
  if (!s.by.empty()) all.push_back("by " + s.by);
  if (!s.as.empty()) all.push_back("as " + s.as);
  if (!s.note.empty()) all.push_back(s.note);
  if (s.times > 1) all.push_back("moved " + std::to_string(s.times) + " times, the last shown");
  if (s.how == TraceSet::How::held) all.emplace_back("kept for when the game has this setting");
  if (s.result == SetResult::locked && v != nullptr && v->lock) {
    all.push_back("not taken: " + set_result_text(s.result, *v));
  } else if (!taken(s.result)) {
    all.push_back("not taken: " + set_result_text(s.result, v != nullptr ? v->name : s.as));
  } else if (v != nullptr) {
    const std::string& game = c.cvars().scope();
    const bool own = v->scoped.count(game) != 0;
    if (!s.scope.empty())
      all.push_back((s.scope == game && !own ? "was " : "") + s.scope + "'s own value");
    else if (own && s.how == TraceSet::How::set)
      all.push_back("under " + game + "'s own value");
    if (waits) all.emplace_back("after a restart");
  }
  std::string out;
  for (const std::string& a : all) out.append(out.empty() ? " (" : "; ").append(a);
  return out.empty() ? out : out + ")";
}

void trace_one(const Console& c, const Cvar& v, std::vector<std::string>& out) {
  InForce why = InForce::fallback;
  const int at = in_force(c, v, why);
  static const std::deque<TraceSet> kNone;
  const std::deque<TraceSet>* kept = c.trace().sets(v.name);
  const std::deque<TraceSet>& sets = kept != nullptr ? *kept : kNone;
  std::string head = v.name + " is " + in_quotes(v.value);
  switch (why) {
    case InForce::set:
      head += ", set by " + place(sets[static_cast<size_t>(at)]) + ".";
      break;
    case InForce::fallback:
      head += ", its default.";
      break;
    case InForce::lock:
      head += ". " + (v.lock->why.empty() ? v.name + " is locked." : v.lock->why);
      break;
    case InForce::macro: {
      const Cvar* m = c.cvars().find(v.implied_by);
      head += ", set by " + v.implied_by + (m != nullptr ? " " + m->value : std::string()) + ".";
      break;
    }
    case InForce::elsewhere:
      head += ": the game moved it after the last line below.";
      break;
  }
  out.push_back(std::move(head));
  out.push_back((why == InForce::fallback ? "  > default: " : "    default: ") +
                in_quotes(v.fallback));
  int n = c.trace().dropped(v.name);
  if (n > 0) out.push_back("    (the first " + std::to_string(n) + " are no longer kept)");
  for (size_t i = 0; i < sets.size(); ++i) {
    const TraceSet& s = sets[i];
    const bool waits = v.has_latched && i + 1 == sets.size() && s.result == SetResult::latched;
    out.push_back((static_cast<int>(i) == at ? "  > " : "    ") + std::to_string(++n) + ". " +
                  place(s) + ": " + in_quotes(s.value) + remarks(c, &v, s, waits));
  }
  if (const std::string idle = idle_reason(c, v); !idle.empty())
    out.push_back("It has no effect now: " + idle);
}

}  // namespace

std::vector<std::string> trace_setting(const Console& c, std::string_view name) {
  const std::string n = lower(name.substr(
      name.find(':') == std::string_view::npos ? 0 : name.find(':') + 1));  // `q2:fov` is fov's
  std::vector<std::string> out;
  if (const Cvar* v = c.cvars().find(n)) {
    trace_one(c, *v, out);
    return out;
  }
  if (const Synonym* s = c.cvars().synonym(n); s != nullptr && s->target != nullptr) {
    if (s->parts.empty()) {
      trace_one(c, *s->target, out);
    } else {
      for (const SynonymPart& p : s->parts) trace_one(c, *p.target, out);
    }
    return out;
  }
  if (const std::deque<TraceSet>* sets = c.trace().sets(n)) {  // held for a game not loaded
    out.push_back("The game has no setting called " + n + " now. It was set by:");
    int k = c.trace().dropped(n);
    for (const TraceSet& s : *sets)
      out.push_back("    " + std::to_string(++k) + ". " + place(s) + ": " + in_quotes(s.value) +
                    remarks(c, nullptr, s, false));
    return out;
  }
  if (c.commands().count(n) != 0 || c.aliases().count(n) != 0) {
    out.push_back(n + " is not a setting: cfg_trace follows settings, and \"type " + n +
                  "\" says what it is.");
    return out;
  }
  const std::string near = c.suggest(n);
  out.push_back("There is no setting called " + n +
                (near.empty() ? std::string(".") : ". Did you mean " + near + "?"));
  return out;
}

std::string Console::file_path(std::string_view name) const {
  std::error_code ec;
  const auto whole = [&ec](const std::filesystem::path& p) {
    const std::filesystem::path full = std::filesystem::absolute(p, ec).lexically_normal();
    return (ec ? p : full).string();
  };
  if (!config_.empty() && name == kConfigFile) return whole(config_);
  if (reader_) return paths_ ? paths_(name) : std::string();
  std::vector<std::filesystem::path> dirs = search_;
  if (dirs.empty()) dirs.emplace_back(".");
  for (const auto& d : dirs) {
    const std::filesystem::path p = d / std::filesystem::path(std::string(name));
    if (std::filesystem::is_regular_file(p, ec)) return whole(p);
  }
  return paths_ ? paths_(name) : std::string();
}

void register_trace_command(Console& con) {
  con.add_command(
      "cfg_trace",
      "cfg_trace [<name>]: Lists the configs that were read, in order. With a "
      "setting's name, every place that set it and to what, the one in force marked.",
      [](Console& c, const Args& a) {
        for (const std::string& line : a.size() > 1 ? trace_setting(c, a[1]) : trace_reads(c))
          c.print(line);
      });
  con.set_command_related("cfg_trace", "exec cfg_load type help");
}

}  // namespace ge::console
