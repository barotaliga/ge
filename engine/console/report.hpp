// THE SETTINGS REPORT: everything a console holds after its start, as data another program reads:
// each setting's value with every place that set it and the one in force (trace.hpp), why it has no
// effect, the configs read in order, the key binds, the aliases and the configs' faults. The
// console command `cfg_report <file>` writes it as JSON, so a tool that asks the game itself
// (`config try`, `settings trace` of a player's CLI, docs/gamecli.md § The player's configs)
// answers with what the game really ends up with, never with a copy of its rules.
//
//   make_report(con)              the report of a console in this process
//   report_json(r), read_report   the same across a process
//
// ge:summary The settings report: values, every place that set each, configs, binds, as JSON
// ge:keywords cfg_report report settings-report make_report report_json read_report
// ge:keywords effective-config in-force provenance why-set no-effect json machine-readable
// ge:keywords register_report_command answer_lines setting_json hold_saves
// ge:skill console agent-interface
// ge:test tests/console_report_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::console {

class Console;

// One time something gave a setting a value (TraceSet), in words.
struct ReportSet {
  std::string place;  // "autoexec.cfg line 3", "the command line", "the game"
  std::string file;   // the config's file name ("": none), its path when known, and the line
  std::string path;
  int line = 0;
  std::string value, left;  // as asked; what the setting held after it
  std::string by, as, scope, note;
  std::string refused;    // why it was not taken ("": it was)
  bool in_force = false;  // this one decides the value
  int times = 1;
};

struct ReportSetting {
  std::string name, value, fallback;
  std::string kind, flags, range, help, values;
  // What decides the value: "set" (the set marked), "default", "lock" (a ruleset), "macro"
  // (another setting's level) or "game" (the program moved it).
  std::string why;
  std::string from;     // the place of it in words ("" for the default)
  std::string idle;     // why it has no effect now ("": it has)
  std::string waiting;  // a value that waits for a restart
  bool changed = false;
  std::vector<std::string> names;  // other names that reach it
  std::vector<std::string> trace;  // `cfg_trace <name>`'s lines
  std::vector<ReportSet> sets;     // oldest first
};

struct ReportRead {
  std::string name, path, from;  // `from`: the line that ran it ("": the start's own)
  bool found = true;
  int sets = 0;
};

struct ReportBind {
  std::string mode, key, command;  // command "": a default key the player unbound
  bool own = false;                // not the game's default
};

struct ReportAlias {
  std::string name, body;
};

// A command the program has: what a config may run that is no setting.
struct ReportCommand {
  std::string name, help, values;
  std::vector<std::string> names;  // other names that run it
};

// A command a config's line ran (trace.hpp, TraceRan).
struct ReportRan {
  std::string name, text, file;
  int line = 0;
};

struct ReportProblem {
  std::string file, what, next;
  int line = 0;
};

struct Report {
  std::string game;  // the loaded game's scope ("": none)
  std::vector<ReportRead> reads;
  std::vector<ReportSetting> settings;  // by name
  std::vector<ReportBind> binds;
  std::vector<ReportAlias> aliases;
  std::vector<ReportProblem> problems;
  std::vector<ReportCommand> commands;  // by name
  std::vector<ReportRan> ran;           // in order

  // By its own name or another that reaches it, any case; null for none.
  const ReportSetting* find(std::string_view name) const;
  const ReportCommand* find_command(std::string_view name) const;
};

Report make_report(const Console& c);
std::string report_json(const Report& r);
// False with `error` when `text` is no report.
bool read_report(std::string_view text, Report& out, std::string& error);

// One setting of a report as its JSON object, the same as in `report_json`.
std::string setting_json(const ReportSetting& s);

// THE ASK: the console lines of `file` (a caller's `cfg_report "<file>"`, `cfg_load duel`, ...) run
// as the operator's own, each to its end (waits and all). What a program started to report calls
// once its start is over; false when there is no such file.
bool answer_lines(Console& con, const std::string& file);

// NOTHING SAVED: this line among them, and no config is written or deleted by the lines after it (a
// config tried that says `cfg_save` itself). `hold_saves` does the same to a console of the
// caller's.
inline constexpr std::string_view kNothingSaved = "// nothing is saved from here on";
void hold_saves(Console& con);

void register_report_command(Console& con);

}  // namespace ge::console
