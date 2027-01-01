// THE TRACE: which configs a program read, in the order they ran, and every place that set a
// setting, with the value each gave and the one in force. The console keeps it from its first
// line on, so `cfg_trace` answers for what happened at startup too, in every program that has an
// engine console (a game's window, a server's terminal, a remote console).
//
//   - A READ is a file `exec` ran (at startup, typed, or from another file), the program's own
//     command line, or a startup file that was not there.
//   - A SET is one time something gave a setting a value: a config's line, the command line, a
//     typed line, a key, a menu, the server or the program itself. A refused one is kept too, with
//     why. What put a value back without a set (another game loaded) is kept as one.
//
// THE ONE IN FORCE is worked out when asked, never stored: a game's own value stands over the
// common one while that game is loaded (cvar.hpp § SCOPES), a lock and a macro setting stand over
// every set, and a set of a latched setting waits for a restart. When the value is none of the
// sets' it says so rather than naming one.
//
// A setting that changes nothing because another one is off says so too (`idle_reason`).
//
// The last kTraceSets sets of a setting and the last kTraceReads reads are kept; sets that repeat
// from a menu or the program (a slider dragged) are one, counted.
//
// ge:summary The trace: configs read in order, every place that set a setting, which is in force
// ge:keywords cfg_trace trace config-trace configs-read load-order which-config where-set origin
// ge:keywords who-set-it setting-history provenance in-force active-value trace_reads
// ge:keywords trace_setting register_trace_command idle_reason no-effect parent-off
// ge:skill console
// ge:test tests/console_trace_test.cpp
#pragma once

#include <cstddef>
#include <deque>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"

namespace ge::console {

class Console;
struct Args;

inline constexpr size_t kTraceSets = 32, kTraceReads = 256, kTraceRan = 512;

// Where a command came from: a file and its line, or "" and 0 for typed or code-sent text.
struct Origin {
  std::string file;
  int line = 0;
  bool remote = false;  // came over the network with a password (rcon): not the operator's hands
};

// The origin the program's own command line's lines carry.
inline constexpr std::string_view kCommandLine = "command line";
// The origin a line typed into the drop-down console carries.
inline constexpr std::string_view kTypedLine = "console";

struct TraceRead {
  std::string name;  // as `exec` found it, or kCommandLine
  std::string path;  // where it lies on the disk; "" when the program did not say (a pack's)
  Origin from;       // the line that ran it; empty for the startup's own
  bool found = true;
  int sets = 0;  // settings it gave a value
};

struct TraceSet {
  // `held`: a saved value for a setting the game had not registered yet, waiting for it.
  // `back`: put back with no set of its own, `note` saying when.
  enum class How : uint8_t { set, held, back };
  How how = How::set;
  Origin where;
  Source source = Source::local;
  bool line = false;  // a line of the console's ran it (else a menu or the program did directly)
  std::string by;     // the command or alias that set it, when that was not a plain set
  std::string as;     // the name the line used, when not the setting's own
  std::string scope;  // the one game it was for
  std::string value;  // as asked
  std::string left;   // the value it left the setting at (or waiting)
  std::string note;
  SetResult result = SetResult::changed;
  int times = 1;
};

// A command a config ran that is no line of a config's own kind (a setting, a key, an alias,
// another config): a game's `enemycolor red`.
struct TraceRan {
  std::string name;  // the command's own, lower case
  std::string text;  // as run
  Origin from;
};

class Trace {
 public:
  void read(TraceRead r);
  // `line` is about to run the command `name`: kept when a config's line says it. Past kTraceRan no
  // more are, so an index of `commands_run()` stays the same command.
  void ran(const std::string& name, const Args& line);
  const std::vector<TraceRan>& commands_run() const { return ran_; }
  // A set told by the registry (`Cvars::set_trace`) while `game`'s scope was loaded, run by `line`
  // (null: none did), which `via` (an alias, or the file itself) queued.
  void set(const Cvars::SetNote& n, const std::string& game, const Args* line,
           const std::string& via);
  void held(std::string_view name, std::string_view value, const Origin& where);

  const std::deque<TraceRead>& reads() const { return reads_; }
  // The sets of the setting `name` (its own name, lower case), the oldest first; null for none.
  const std::deque<TraceSet>* sets(std::string_view name) const;
  // How many of its older sets were let go.
  int dropped(std::string_view name) const;
  int dropped_reads() const { return dropped_reads_; }

 private:
  struct Of {
    std::deque<TraceSet> sets;
    int dropped = 0;
  };
  void keep(const std::string& name, TraceSet s);
  std::deque<TraceRead> reads_;
  int dropped_reads_ = 0;
  std::vector<TraceRan> ran_;
  std::map<std::string, Of, std::less<>> of_;
};

// Which of `v`'s sets is in force: its index in `sets(v.name)`, or -1 with `why`:
enum class InForce : uint8_t { set, fallback, lock, macro, elsewhere };
int in_force(const Console& c, const Cvar& v, InForce& why);

// Why `v` changes nothing as it stands, in a player's words, or "": a setting it belongs to (its
// name's parent, docs/console.md § Names: `r_bloom` of `r_bloom_strength`) is off, or the host says
// so (`Console::set_idle_note`: a mode of the game's that overrides it).
std::string idle_reason(const Console& c, const Cvar& v);
// Whether a set gave the setting a value (taken, waiting, or kept under a lock), and where it came
// from in a player's words ("autoexec.cfg line 3", "the command line", "the game").
bool set_taken(const TraceSet& s);
std::string set_place(const TraceSet& s);

// `cfg_trace`: the reads, as printed.
std::vector<std::string> trace_reads(const Console& c);
// `cfg_trace <name>`: every place that set it, as printed.
std::vector<std::string> trace_setting(const Console& c, std::string_view name);

}  // namespace ge::console
