// The settings report, defined: made from a console, written as JSON and read back.
//
// ge:summary The settings report's definitions: made from a console, written and read as JSON
// ge:keywords cfg_report make_report report_json read_report register_report_command
// ge:skill console agent-interface
// ge:test tests/console_report_test.cpp
#include "console/report.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <utility>

#include "console/catalog.hpp"
#include "console/cfg.hpp"
#include "console/console.hpp"
#include "console/trace.hpp"
#include "core/json_tree.hpp"
#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "core/safe_path.hpp"

namespace ge::console {

using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using core::json_strs;
using core::JsonNode;

namespace {

constexpr size_t kProblems = 200;

ReportSet set_of(const TraceSet& s, const Cvar& v,
                 const std::map<std::string, std::string>& paths) {
  ReportSet out;
  out.place = set_place(s);
  if (s.where.file != kCommandLine && s.where.file != kTypedLine) {
    out.file = s.where.file;
    out.line = s.where.line;
    if (const auto it = paths.find(s.where.file); it != paths.end()) out.path = it->second;
  }
  out.value = s.value;
  out.left = s.left;
  out.by = s.by;
  out.as = s.as;
  out.scope = s.scope;
  out.note = s.note;
  out.times = s.times;
  if (!set_taken(s) || (s.result == SetResult::locked && v.lock))
    out.refused = s.result == SetResult::locked && !v.lock ? "" : set_result_text(s.result, v);
  return out;
}

ReportSetting setting_of(const Console& c, const Cvar& v,
                         const std::map<std::string, std::string>& paths) {
  ReportSetting out;
  out.name = v.name;
  out.value = v.value;
  out.fallback = v.game_default();
  out.kind = kind_name(v.kind);
  out.flags = flags_text(v.flags);
  out.range = range_text(v);
  out.help = v.help;
  out.values = v.values;
  out.idle = idle_reason(c, v);
  out.changed = !v.is_default();
  if (v.has_latched) out.waiting = v.latched;
  InForce why = InForce::fallback;
  const int at = in_force(c, v, why);
  if (const auto* sets = c.trace().sets(v.name))
    for (const TraceSet& s : *sets) out.sets.push_back(set_of(s, v, paths));
  switch (why) {
    case InForce::set:
      out.why = "set";
      out.sets[static_cast<size_t>(at)].in_force = true;
      out.from = out.sets[static_cast<size_t>(at)].place;
      break;
    case InForce::fallback:
      out.why = "default";
      break;
    case InForce::lock:
      out.why = "lock";
      out.from = v.lock->owner;
      break;
    case InForce::macro:
      out.why = "macro";
      out.from = v.implied_by;
      break;
    case InForce::elsewhere:
      out.why = "game";
      out.from = "the game";
      break;
  }
  out.trace = trace_setting(c, v.name);
  return out;
}

// READING: a member's text, number or flag, its zero when it is not there.
std::string text_of(const JsonNode& o, std::string_view key) {
  const JsonNode* n = o.find(key);
  return n != nullptr && n->kind == JsonNode::Kind::string ? n->text : std::string();
}
int int_of(const JsonNode& o, std::string_view key) {
  const JsonNode* n = o.find(key);
  const double v = n != nullptr ? n->number() : 0;
  return v > -1e9 && v < 1e9 ? static_cast<int>(v) : 0;
}
bool flag_of(const JsonNode& o, std::string_view key) {
  const JsonNode* n = o.find(key);
  return n != nullptr && n->boolean;
}
const std::vector<JsonNode>& list_of(const JsonNode& o, std::string_view key) {
  static const std::vector<JsonNode> kNone;
  const JsonNode* n = o.find(key);
  return n != nullptr ? n->items : kNone;
}
std::vector<std::string> strings_of(const JsonNode& o, std::string_view key) {
  std::vector<std::string> out;
  for (const JsonNode& n : list_of(o, key)) out.push_back(n.text);
  return out;
}

std::string set_json(const ReportSet& s) {
  return json_obj({{"place", json_str(s.place)},
                   {"file", json_str(s.file)},
                   {"path", json_str(s.path)},
                   {"line", json_num(s.line)},
                   {"value", json_str(s.value)},
                   {"left", json_str(s.left)},
                   {"by", json_str(s.by)},
                   {"as", json_str(s.as)},
                   {"scope", json_str(s.scope)},
                   {"note", json_str(s.note)},
                   {"refused", json_str(s.refused)},
                   {"in_force", json_bool(s.in_force)},
                   {"times", json_num(s.times)}});
}

}  // namespace

const ReportCommand* Report::find_command(std::string_view name) const {
  const std::string n = lower(name);
  for (const ReportCommand& c : commands)
    if (c.name == n || std::find(c.names.begin(), c.names.end(), n) != c.names.end()) return &c;
  return nullptr;
}

const ReportSetting* Report::find(std::string_view name) const {
  const std::string n = lower(name);
  for (const ReportSetting& s : settings)
    if (s.name == n) return &s;
  for (const ReportSetting& s : settings)
    if (std::find(s.names.begin(), s.names.end(), n) != s.names.end()) return &s;
  return nullptr;
}

Report make_report(const Console& c) {
  Report r;
  r.game = c.cvars().scope();
  std::map<std::string, std::string> paths;
  for (const TraceRead& t : c.trace().reads()) {
    ReportRead row;
    row.name = t.name == kCommandLine ? "the command line" : t.name;
    row.path = t.path;
    row.found = t.found;
    row.sets = t.sets;
    if (t.from.file == kTypedLine || t.from.file == kCommandLine)
      row.from = t.from.file == kTypedLine ? "the console" : "the command line";
    else if (!t.from.file.empty())
      row.from = t.from.file + " line " + std::to_string(t.from.line);
    if (!t.path.empty()) paths[t.name] = t.path;
    r.reads.push_back(std::move(row));
  }
  std::map<std::string, std::vector<std::string>> names;
  for (const Synonym& s : c.cvars().synonyms()) {
    if (s.target != nullptr && s.parts.empty()) names[s.target->name].push_back(s.name);
    for (const SynonymPart& p : s.parts)
      if (p.target != nullptr) names[p.target->name].push_back(s.name);
  }
  for (const Cvar* v : c.cvars().sorted()) {
    r.settings.push_back(setting_of(c, *v, paths));
    if (const auto it = names.find(v->name); it != names.end())
      r.settings.back().names = it->second;
  }
  std::set<std::pair<BindMode, std::string>> own;
  for (const BindChange& b : c.binds().changes()) {
    own.emplace(b.mode, b.key);
    if (b.command.empty()) r.binds.push_back({std::string(mode_name(b.mode)), b.key, "", true});
  }
  for (int m = 0; m < kBindModes; ++m) {
    const auto mode = static_cast<BindMode>(m);
    for (const auto& [key, command] : c.binds().table(mode))
      r.binds.push_back({std::string(mode_name(mode)), key, command, own.count({mode, key}) != 0});
  }
  for (const auto& [name, a] : c.aliases())
    if (!a.temp) r.aliases.push_back({name, a.body});
  for (const Problem& p : c.problems()) {
    if (r.problems.size() == kProblems) break;
    r.problems.push_back({p.where.file, p.what, p.next, p.where.line});
  }
  std::map<std::string, std::vector<std::string>> spelled;
  for (const auto& [name, command] : c.command_synonyms()) spelled[command].push_back(name);
  for (const auto& [name, command] : c.commands())
    r.commands.push_back({name, command.help, command.values, spelled[name]});
  for (const TraceRan& x : c.trace().commands_run())
    r.ran.push_back({x.name, x.text, x.from.file, x.from.line});
  return r;
}

std::string setting_json(const ReportSetting& x) {
  std::vector<std::string> sets;
  sets.reserve(x.sets.size());
  for (const ReportSet& s : x.sets) sets.push_back(set_json(s));
  return json_obj({{"name", json_str(x.name)},
                   {"value", json_str(x.value)},
                   {"default", json_str(x.fallback)},
                   {"kind", json_str(x.kind)},
                   {"flags", json_str(x.flags)},
                   {"range", json_str(x.range)},
                   {"help", json_str(x.help)},
                   {"values", json_str(x.values)},
                   {"why", json_str(x.why)},
                   {"from", json_str(x.from)},
                   {"idle", json_str(x.idle)},
                   {"waiting", json_str(x.waiting)},
                   {"changed", json_bool(x.changed)},
                   {"names", json_strs(x.names)},
                   {"trace", json_strs(x.trace)},
                   {"sets", json_arr(sets)}});
}

std::string report_json(const Report& r) {
  std::vector<std::string> reads, settings, binds, aliases, problems, commands, ran;
  for (const ReportRead& x : r.reads)
    reads.push_back(json_obj({{"name", json_str(x.name)},
                              {"path", json_str(x.path)},
                              {"from", json_str(x.from)},
                              {"found", json_bool(x.found)},
                              {"sets", json_num(x.sets)}}));
  for (const ReportSetting& x : r.settings) settings.push_back(setting_json(x));
  for (const ReportBind& x : r.binds)
    binds.push_back(json_obj({{"mode", json_str(x.mode)},
                              {"key", json_str(x.key)},
                              {"command", json_str(x.command)},
                              {"own", json_bool(x.own)}}));
  for (const ReportAlias& x : r.aliases)
    aliases.push_back(json_obj({{"name", json_str(x.name)}, {"body", json_str(x.body)}}));
  for (const ReportProblem& x : r.problems)
    problems.push_back(json_obj({{"file", json_str(x.file)},
                                 {"line", json_num(x.line)},
                                 {"what", json_str(x.what)},
                                 {"next", json_str(x.next)}}));
  commands.reserve(r.commands.size());
  for (const ReportCommand& x : r.commands)
    commands.push_back(json_obj({{"name", json_str(x.name)},
                                 {"help", json_str(x.help)},
                                 {"values", json_str(x.values)},
                                 {"names", json_strs(x.names)}}));
  ran.reserve(r.ran.size());
  for (const ReportRan& x : r.ran)
    ran.push_back(json_obj({{"name", json_str(x.name)},
                            {"text", json_str(x.text)},
                            {"file", json_str(x.file)},
                            {"line", json_num(x.line)}}));
  return json_obj({{"settings_report", "1"},
                   {"game", json_str(r.game)},
                   {"reads", json_arr(reads)},
                   {"settings", json_arr(settings)},
                   {"binds", json_arr(binds)},
                   {"aliases", json_arr(aliases)},
                   {"problems", json_arr(problems)},
                   {"commands", json_arr(commands)},
                   {"ran", json_arr(ran)}});
}

bool read_report(std::string_view text, Report& out, std::string& error) {
  JsonNode root;
  if (!core::parse_json(text, root, error)) return false;
  if (int_of(root, "settings_report") != 1) {
    error = "no settings report of this version";
    return false;
  }
  out = {};
  out.game = text_of(root, "game");
  for (const JsonNode& n : list_of(root, "reads"))
    out.reads.push_back({text_of(n, "name"), text_of(n, "path"), text_of(n, "from"),
                         flag_of(n, "found"), int_of(n, "sets")});
  for (const JsonNode& n : list_of(root, "settings")) {
    ReportSetting s;
    s.name = text_of(n, "name");
    s.value = text_of(n, "value");
    s.fallback = text_of(n, "default");
    s.kind = text_of(n, "kind");
    s.flags = text_of(n, "flags");
    s.range = text_of(n, "range");
    s.help = text_of(n, "help");
    s.values = text_of(n, "values");
    s.why = text_of(n, "why");
    s.from = text_of(n, "from");
    s.idle = text_of(n, "idle");
    s.waiting = text_of(n, "waiting");
    s.changed = flag_of(n, "changed");
    s.names = strings_of(n, "names");
    s.trace = strings_of(n, "trace");
    for (const JsonNode& k : list_of(n, "sets")) {
      ReportSet x;
      x.place = text_of(k, "place");
      x.file = text_of(k, "file");
      x.path = text_of(k, "path");
      x.line = int_of(k, "line");
      x.value = text_of(k, "value");
      x.left = text_of(k, "left");
      x.by = text_of(k, "by");
      x.as = text_of(k, "as");
      x.scope = text_of(k, "scope");
      x.note = text_of(k, "note");
      x.refused = text_of(k, "refused");
      x.in_force = flag_of(k, "in_force");
      x.times = int_of(k, "times");
      s.sets.push_back(std::move(x));
    }
    out.settings.push_back(std::move(s));
  }
  for (const JsonNode& n : list_of(root, "binds"))
    out.binds.push_back(
        {text_of(n, "mode"), text_of(n, "key"), text_of(n, "command"), flag_of(n, "own")});
  for (const JsonNode& n : list_of(root, "aliases"))
    out.aliases.push_back({text_of(n, "name"), text_of(n, "body")});
  for (const JsonNode& n : list_of(root, "problems"))
    out.problems.push_back(
        {text_of(n, "file"), text_of(n, "what"), text_of(n, "next"), int_of(n, "line")});
  for (const JsonNode& n : list_of(root, "commands"))
    out.commands.push_back(
        {text_of(n, "name"), text_of(n, "help"), text_of(n, "values"), strings_of(n, "names")});
  for (const JsonNode& n : list_of(root, "ran"))
    out.ran.push_back(
        {text_of(n, "name"), text_of(n, "text"), text_of(n, "file"), int_of(n, "line")});
  return true;
}

bool answer_lines(Console& con, const std::string& file) {
  std::ifstream in(std::filesystem::path(std::u8string(file.begin(), file.end())));
  if (!in) return false;
  for (std::string line; std::getline(in, line);)
    if (line == kNothingSaved)
      hold_saves(con);
    else
      con.execute(line);
  return true;
}

void hold_saves(Console& con) {
  con.hold_files();
  // A game's own save command may write past the console.
  constexpr std::array<std::string_view, 3> kSaves = {"cfg_save", "cfg_save_game", "writeconfig"};
  for (const std::string_view name : kSaves)
    if (con.has_command(name) && con.gate_of(name) == nullptr)
      con.gate_command(name, {.owner = "a config tried",
                              .why = "Nothing is saved while a config is only tried."});
}

void register_report_command(Console& con) {
  con.add_command(
      "cfg_report",
      "cfg_report <file>: Writes every setting, its value and every place that set it to a file as "
      "JSON, with the configs read, the key binds and the aliases.",
      [](Console& c, const Args& a) {
        if (a.size() != 2) {
          c.error("cfg_report needs a file name.", "cfg_report <file>");
          return;
        }
        if (!operators_words(a.source, a.where) && !core::stays_inside(a[1])) {
          c.error("couldn't write " + a[1] + ": the name leads out of the game's folders",
                  "name a file inside them, without a drive, a leading / or ..");
          return;
        }
        std::string why;
        if (core::replace_file(a[1], report_json(make_report(c)), &why))
          c.print("wrote " + a[1]);
        else
          c.error("couldn't write " + a[1] + ": " + why, "check the folder is there");
      });
  con.set_command_related("cfg_report", "cfg_trace writemanual");
}

}  // namespace ge::console
