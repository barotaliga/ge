// THE CONSOLE: the one place a game's settings, commands, aliases and binds meet the text a
// player, a server's owner or an agent types or keeps in a cfg file (docs/console.md). A game
// owns one `Console` (a dedicated server one of its own); everything it exposes is registered on
// it at startup, and the language is the engine's, so every game's cfg reads the same.
//
// THE COMMAND BUFFER. Text is queued (`append` at the end, `insert` at the front: `exec` and an
// alias insert, so their commands run before what followed them) and `run` executes it, once a
// frame, until it is empty or a `wait` ends the frame's share; the rest runs on the next `run`.
// A command is looked up as a COMMAND, then an ALIAS, then a CVAR (a cvar's name alone prints
// it, with a value sets it). An alias or a trigger calling itself is stopped at kMaxDepth nested
// calls within one `run`, with a problem naming the alias; a loop that waits is a loop on
// purpose and runs on. Nothing here reads a clock: a frame is one `run`. A host that has a clock
// (a game's window) hands it in with `set_clock` (clock_macros.hpp's `add_clock_macros` does), and
// a recipe's `sleep <seconds>` (add_recipe_commands, only in a window started to run recipes)
// then holds the rest of the buffer until that time has passed; with no clock, it is a `wait`.
// That is what a RECIPE runs on: a cfg an agent writes to drive a window step by step (docs/
// console.md § Recipes).
//
// SOURCES. Every queued command carries who sent it (cvar.hpp's `Source`): a server's stuffed
// text may run only commands flagged kStuffable and set only the server's cvars.
//
// PROBLEMS. Every refusal is printed and kept as a `Problem` with the file and line the command
// came from and the next action (an unknown name gets the nearest known one), so `ge cfg check`
// can list a cfg's mistakes like a compiler's.
//
// FILES. `exec name` reads `name` (".cfg" added when it has no extension) from the first of the
// search directories that holds it; `cfg_save` writes to the first. A host may replace both with
// its own reader and writer (an archive, a test's strings).
//
// The built-in commands are console_builtins.cpp's (variables, aliases, exec, cfg_save),
// script.cpp's (if, set_calc, inc, dec, toggle, cycle, triggers) and console_binds.cpp's (bind,
// unbind, bindlist): docs/console.md lists each with its syntax.
//
// ge:summary The console: the command buffer, commands, aliases, macros, exec, keys, problems
// ge:keywords console command commands buffer append insert run wait alias aliases macro exec
// ge:keywords cfg config autoexec problem problems stuff stuffcmd kstuffable source depth
// ge:keywords set_fallback_reader fallback-reader set_unknown unknown-command host-commands
// ge:keywords on_unbound_key unbound-key
// ge:keywords complete completion key press release button command-line plus-set
// ge:skill console
// ge:test tests/console_console_test.cpp tests/console_script_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "console/binds.hpp"
#include "console/cvar.hpp"
#include "console/expr.hpp"
#include "console/manual.hpp"
#include "console/markup.hpp"
#include "console/trace.hpp"

namespace ge::console {

struct PresetTable;  // console/preset.hpp

// A message trigger's levels: the game's print levels, and the team's own chat.
inline constexpr int kTriggerLow = 0, kTriggerMedium = 1, kTriggerHigh = 2, kTriggerChat = 3,
                     kTriggerTeam = 4;
inline constexpr int kMaxDepth = 64;       // nested alias, exec and trigger calls in one run
inline constexpr int kMaxPerRun = 100000;  // commands one run executes before it stops
inline constexpr int kMaxFrames = 1000;
inline constexpr size_t kUndoSteps =
    64;  // steps `undo` keeps (UNDO)    // runs `execute` and startup take before they return

class Console;

// Whether a line is the operator's own words (typed here, or the program's command line), which
// may name any file; a line from a cfg, a server or a remote console (`Origin::remote`) names
// files only inside the game's folders (core/safe_path.hpp: `exec`, `cfg_save`, `writemanual`).
bool operators_words(Source source, const Origin& from);

struct Args {
  std::vector<std::string> words;  // words[0] the command's name
  std::string raw;                 // the whole command as run (after expansion)
  Source source = Source::local;
  Origin where;
  size_t size() const { return words.size(); }
  // Word i, or "" past the end.
  const std::string& operator[](size_t i) const;
  // The text after word `i` as written (quotes kept).
  std::string rest(size_t i) const;
};

using CommandFn = std::function<void(Console&, const Args&)>;

enum CommandFlag : uint8_t {
  kNoExpand = 1u << 0,   // its words are not $-expanded before it runs (alias, bind, if)
  kStuffable = 1u << 1,  // a server may stuff it into a client
};

struct Problem {
  enum class Severity : uint8_t { error, warning };
  Severity severity = Severity::error;
  Origin where;
  std::string what;  // the line printed
  std::string next;  // the next action
};

// A `+name` / `-name` pair a held key drives: down while any key holding it is down.
struct Button {
  int held = 0;          // keys holding it
  bool pressed = false;  // went down since the game last cleared it
  bool down() const { return held > 0; }
  // HELD TIME (steady clock, ns): when the first key holding it went down (the edge's time
  // `Console::key` was given, so a tap shorter than a frame keeps its true length), and the time
  // it was held since the game last took it and let go again.
  int64_t down_at_ns = 0;
  int64_t held_ns = 0;
  // The time held since the last take, up to `now_ns` (still held: counted to now, and the next
  // take counts from now), then reset. A game reads it once per command it builds.
  int64_t take_held_ns(int64_t now_ns);
  double take_held_ms(int64_t now_ns) { return static_cast<double>(take_held_ns(now_ns)) / 1e6; }
};

// The steady clock in ns: the clock Button's held times are on.
int64_t steady_now_ns();

// What a save does with the settings each game keeps for itself (cvar.hpp § PER GAME).
enum class SavePerGame : uint8_t {
  named,     // one file for everything: each under its game's name (`set q3:demo_folders ...`)
  left_out,  // a config games share, each with a file of its own: none, but for a value given to a
             // game that has not been loaded since, which waits here for its file
  own,       // the loaded game's own file: its values, and no other game's
};

// Which part of the config `save_text` writes (cfg.hpp § SAVING ONE PART): a series' shared config
// and each game's own file are two parts of one console's settings.
struct SaveScope {
  bool binds = true;  // the binds and the aliases
  // With `binds`: only the player's changes to the binds (binds.hpp § THE DEFAULTS), each key
  // bound or unbound, and no `unbindall`, so the file lays them over a game's own defaults.
  // The aliases too: only those the player made or changed (`keep_alias_defaults`). False:
  // `unbindall` and every bind, a whole snapshot.
  bool bind_changes = true;
  // Only the settings whose value differs from their default (and every variable a `seta` made),
  // so a later change to the shipped defaults reaches a player who never changed that setting.
  // False: every archived setting at its value, a whole snapshot.
  bool setting_changes = true;
  // The layers whose settings are written; empty: every layer.
  std::function<bool(std::string_view layer)> layers = {};
  // The game scopes whose own values are written (`<scope>:<name>`, cvar.hpp § SCOPES); empty:
  // every scope.
  std::function<bool(std::string_view scope)> scopes = {};
  SavePerGame per_game = SavePerGame::named;
  // The settings about the program itself (`kProgramWide`). False for a game's own config, which is
  // read last: a copy there would stand over the one the player changes.
  bool program_wide = true;
  // The save parts (`Console::add_save_part`) written, by name; empty: every part.
  std::function<bool(std::string_view part)> parts = {};
};

// A COMMAND GATE (console/ruleset.hpp): a command refused while `when` holds (always when
// empty), `why` printed in its place; `owner` names who set it, for `ungate`. What a server
// stuffs is never gated: a gate is about what the player does.
struct CommandGate {
  std::string owner;
  std::string why;
  std::function<bool()> when = {};
};

// A `$` macro's kind: a TEAM macro tells what a player holds or where they are (health, armour,
// weapons, powerups, places), the words a strict ruleset keeps scripts from acting on.
enum class MacroKind : uint8_t { plain, team };

// What the reference manual (manual.hpp) and `script help` say about a game value or a function:
// its arguments as a script writes them ("n", "kind"; "" none) and what it answers, in a player's
// words.
struct ValueDoc {
  std::string name;
  std::string args;
  std::string help;
  bool team = false;  // MacroKind::team
};

// A TEAM MACRO LIMIT (console/ruleset.hpp): while `when` holds (always when empty), a command line
// that expanded a team macro may run only the `allowed` commands; any other command or setting
// prints its name followed by `why`. `owner` names who set it, for `ungate`.
struct TeamMacroLimit {
  std::string owner;
  std::string why;
  std::vector<std::string> allowed;
  std::function<bool()> when = {};
};

// QUIET TRIGGERS (console/ruleset.hpp): while `when` holds, no game line fires a trigger
// (`msg_trigger`, `re_trigger`) and a game's event triggers ask `triggers_quiet` before they run;
// `sounds`: a game's sound triggers (a team line's sound word) keep quiet at all times.
struct TriggerQuiet {
  std::string owner;
  std::function<bool()> when = {};
  bool sounds = false;
};

class Console {
 public:
  // `is_server`: the console of a dedicated server or a listen host (cvar.hpp's tiers).
  explicit Console(bool is_server = true);
  ~Console();
  Console(const Console&) = delete;
  Console& operator=(const Console&) = delete;

  Cvars& cvars() { return cvars_; }
  const Cvars& cvars() const { return cvars_; }
  Binds& binds() { return binds_; }
  const Binds& binds() const { return binds_; }
  // The text markup's settings (markup.hpp: con_escapes, con_colorcodes).
  const MarkupSettings& markup() const { return markup_; }

  // A command; a second registration of a name replaces the first.
  void add_command(std::string_view name, std::string_view help, CommandFn fn, uint32_t flags = 0);
  bool has_command(std::string_view name) const;
  // What each value a command takes does, in the values grammar (console/words.hpp): `help
  // <name>` and the reference manual show them under its help. False when no command has the name.
  bool set_command_values(std::string_view name, std::string_view values);
  // The settings and commands related to a command, names split by spaces: `help <name>` lists
  // them last. False when no command has the name.
  bool set_command_related(std::string_view name, std::string_view related);
  // The same for whatever has the name, a setting (`Cvar::related`) or a command, for the names a
  // table or a loop registers. False when nothing has the name.
  bool set_related(std::string_view name, std::string_view related);
  // COMMAND GATES (above): `name` refused while the gate holds; a second gate replaces the first.
  void gate_command(std::string_view name, CommandGate gate);
  // Every gate `owner` set taken away; returns how many.
  int ungate(std::string_view owner);
  // The gate refusing `name` now, or null.
  const CommandGate* gate_of(std::string_view name) const;
  // The command taken away (a game's own that only some content has); false when there was none.
  bool remove_command(std::string_view name);
  // `name` runs our command `target`: a game's own spelling of it, in the cvars' current layer
  // (cvar.hpp § LAYERS), so it goes with that layer (`drop_layer`).
  void add_command_synonym(std::string_view name, std::string_view target);
  // ONE NAME, ONE MEANING for a command: while the cvars' current layer is loaded, `name` runs our
  // command `target` even where `name` is a command of ours too (the game's own meaning of a
  // shared word, ours set aside: Quake's `toggle a b c` flips each name, ours cycles `a`). It goes
  // with its layer (`drop_layer`), and ours is back.
  void add_command_own(std::string_view name, std::string_view target);
  // THE MANUAL (manual.hpp): what the program says about itself (its name, games and flags) for
  // `writemanual` and the generated reference manual.
  void set_manual(ManualInfo info) { manual_ = std::move(info); }
  ManualInfo& manual() { return manual_; }
  const ManualInfo& manual() const { return manual_; }
  // Every command synonym as (its name, the command it runs), sorted by name.
  std::vector<std::pair<std::string, std::string>> command_synonyms() const;
  // A layer taken away: its cvars and setting synonyms (`Cvars::drop_layer`) and its command
  // synonyms. Returns how many moved.
  int drop_layer(std::string_view layer);
  // `$name` expands to `fn()` at run time (a team message's $health), ahead of a cvar's value.
  // `help` is what it reads, in a player's words, for the reference manual and `script help`.
  void add_macro(std::string_view name, std::function<std::string()> fn,
                 MacroKind kind = MacroKind::plain, std::string_view help = {});
  // Whether `$name` is a team macro (`MacroKind::team`).
  bool is_team_macro(std::string_view name) const;
  // GAME VALUES AND THE GAME'S FUNCTIONS (docs/console.md § Functions, conditions, variables and
  // game values): a macro is a game value, `$health` in a line and `health` in an expression. A
  // game's function answers `name(args)` in an expression. Either of the team kind is what a
  // ruleset's team macro limit holds: a line that read one (inside a function or a condition it
  // called too) runs only the limit's commands.
  using GameFn =
      std::function<bool(const std::vector<ExprValue>& args, ExprValue& out, std::string& why)>;
  // `args` the arguments as a script writes them ("n"), `help` what it answers (ValueDoc).
  void add_game_func(std::string_view name, GameFn fn, MacroKind kind = MacroKind::plain,
                     std::string_view args = {}, std::string_view help = {});
  bool has_game_func(std::string_view name) const;
  const std::map<std::string, std::function<std::string()>>& macros() const { return macros_; }
  // The game's functions' names, and whether each is of the team kind.
  std::vector<std::pair<std::string, bool>> game_funcs() const;
  // Every game value (a `$` macro) and every game function documented, sorted by name.
  std::vector<ValueDoc> value_docs() const;
  std::vector<ValueDoc> game_func_docs() const;
  // TEAM MACRO LIMIT (above): a second replaces the first; `ungate(owner)` takes it away.
  void limit_team_macros(TeamMacroLimit limit);
  // The limit in force now, or null.
  const TeamMacroLimit* team_macro_limit() const;
  // QUIET TRIGGERS (above): a second replaces the first; `ungate(owner)` takes it away.
  void quiet_triggers(TriggerQuiet quiet);
  // Whether triggers keep quiet now; whether sound triggers do.
  bool triggers_quiet() const;
  bool sound_triggers_quiet() const { return trigger_quiet_ && trigger_quiet_->sounds; }
  // At most `n` frames in a row may end on a `wait` with commands still waiting (0: no limit);
  // past it the buffer is emptied and `why` printed. `ungate(owner)` takes it away.
  void limit_waits(std::string owner, int n, std::string why);
  // Every `$` macro's name, sorted.
  std::vector<std::string> macro_names() const;
  // Fixed widths for `$` words (a team line's columns): with `length_prefix` set ("tp_length_"), a
  // `$word` whose cvar `<length_prefix><word>` the player made is padded or cut to that many
  // letters (1..40; `fit_width`), set left, or right or centred by `<align_prefix><word>`
  // starting with r or c. Empty prefixes (the default) leave every value as it is.
  void set_macro_widths(std::string length_prefix, std::string align_prefix) {
    width_prefix_ = std::move(length_prefix);
    align_prefix_ = std::move(align_prefix);
  }
  // A settings block bound cvars write into, kept alive as long as the console (a game's
  // registration hook that has nowhere else to keep its struct).
  void keep(std::shared_ptr<void> block) { kept_.push_back(std::move(block)); }
  // A subsystem's own block found again by its name, kept as long as the console: the slot is
  // empty the first time a name is asked for, and the caller fills it (the HUD's book of the
  // player's places, which every layout registered on this console shares).
  std::shared_ptr<void>& named_block(std::string_view name);
  // SAVE PARTS (cfg.hpp § SAVING): a subsystem's own lines in the player's config, written after
  // the settings by `save_text` when its scope takes the part (`SaveScope::parts`); `text` gives
  // whole lines, each ending in a newline, that run back to the same state. A second part of the
  // same name replaces the first.
  void add_save_part(std::string_view name, std::function<std::string()> text);
  // `+name` and `-name`; the button stays at its address.
  Button& add_button(std::string_view name, std::string_view help);
  // The button `name` (`attack` for +attack), or null.
  const Button* button(std::string_view name) const;
  // Whether the key `name` is down now, as `key` was told.
  bool key_down(std::string_view name) const;

  // THE BUFFER.
  void append(std::string_view text, Source source = Source::local, const Origin& where = {});
  void insert(std::string_view text, Source source = Source::local, const Origin& where = {});
  // Execute until the buffer is empty or a `wait`; returns the commands executed.
  int run();
  // `text` appended and run to the end, `wait`s included (a tool's or a test's way in). While a
  // `sleep` holds the buffer, `text` runs at once and the held commands wait on behind it.
  int execute(std::string_view text, Source source = Source::local, const Origin& where = {});
  bool pending() const { return !buffer_.empty(); }

  // UNDO: each line typed at the console or run by `execute` (a menu's, a tool's) is one step, and
  // every setting it moved, through aliases, an exec'd file or a command such as r_quality, is
  // noted in it. `undo` puts the last step's settings back, printing each; again, the step before;
  // `redo` changes them again. A step that moved nothing is not kept, a new one forgets what was
  // undone, and the oldest go past kUndoSteps. Lines from a file the host execs (the config at
  // startup), the command line, the server and the game itself are no steps.
  struct UndoStep {
    std::string line;  // what was typed
    std::vector<CvarChange> changes;
  };
  const std::deque<UndoStep>& undo_steps() const { return undo_; }
  const std::deque<UndoStep>& redo_steps() const { return redo_; }

  // `exec`: the file's commands inserted at the front. False, with a problem, when not found.
  bool exec_file(std::string_view name, Source source = Source::local, const Origin& from = {});
  // The command line's commands, appended in order: a `+` starts each (`+exec my.cfg +set r_x 1`),
  // and the first needs none (`coopgame 2 expert +map e1m2` is two). Returns how many it appended.
  int append_command_line(const std::vector<std::string>& args);

  // FILES: the search directories, the first also where cfg_save writes.
  void set_search_path(std::vector<std::filesystem::path> dirs);
  const std::vector<std::filesystem::path>& search_path() const { return search_; }
  // A host's own reader and writer in place of the directories.
  using Reader = std::function<bool(std::string_view name, std::string& text)>;
  using Writer = std::function<bool(std::string_view name, std::string_view text)>;
  void set_files(Reader read, Writer write);
  // A host's reader tried after the directories find nothing (a game's packs, say); the
  // directories still come first and writes still go to the first of them.
  void set_fallback_reader(Reader read);
  // `run` with `read` the only files `exec` finds (a preset's own pack, whose configs exec each
  // other by name and must not reach the player's files of the same names); the directories, the
  // host's reader and the fallback come back after. Writes still go where they went.
  void with_files(Reader read, const std::function<void()>& run);
  // A SESSION'S OWN CONFIG (a game's `-config <file>`): `config.cfg` is read from and written to
  // this file in place of the search directories' (startup, `cfg_save`, `cfg_load`, a game's
  // save of its settings), and the startup skips `autoexec.cfg`, so a session (a measurement, a
  // test) neither reads nor touches the player's own. A file not there yet starts from the
  // defaults and is made by the first save. Empty: the player's, as always.
  void set_config_file(std::filesystem::path file) { config_ = std::move(file); }
  const std::filesystem::path& config_file() const { return config_; }
  // CONFIG LAYERS: files read after config.cfg at startup (`client_order`), each standing over it
  // (a game's own config beside the series' one). `cfg_reset all` deletes them with config.cfg.
  void add_config_layer(std::string file) { layers_.push_back(std::move(file)); }
  const std::vector<std::string>& config_layers() const { return layers_; }
  // A host's own way to delete a file, beside `set_files`; without one, a host writer's file is
  // written empty (a config with nothing in it: every default).
  void set_remover(std::function<bool(std::string_view name)> remove) {
    remover_ = std::move(remove);
  }
  // `name` deleted where `write_file` would write it (a session's own config for config.cfg); true
  // when it is gone, also when it was never there.
  bool remove_file(std::string_view name) const;
  // A host's own command set past the console's: a line whose first word is no command, cvar or
  // alias goes to `run` (the whole line, as typed) and is not refused when it returns true (a
  // window driving bots takes `skill expert` and `bot1 skill expert`). Null: refused as unknown.
  void set_unknown(std::function<bool(const Args&)> run) { unknown_ = std::move(run); }
  const std::function<bool(const Args&)>& unknown() const { return unknown_; }
  // A host's own line under a setting's value when its name is typed alone (what a running match
  // plays by, where that is not what the console holds); "" adds none. Null: no setting has one.
  void set_answer_note(std::function<std::string(const Cvar&)> note) {
    answer_note_ = std::move(note);
  }
  std::string answer_note(const Cvar& cvar) const {
    return answer_note_ ? answer_note_(cvar) : std::string();
  }
  // A host's own reason a setting changes nothing now ("vid_classic is 1."), "" for none: what
  // `cfg_trace` and the settings report (report.hpp) say beside its value. Null: no reasons.
  void set_idle_note(std::function<std::string(const Cvar&)> note) { idle_note_ = std::move(note); }
  std::string idle_note(const Cvar& cvar) const {
    return idle_note_ ? idle_note_(cvar) : std::string();
  }
  bool read_file(std::string_view name, std::string& text) const;
  // Where the file `read_file` finds lies on the disk, for `cfg_trace`; "" when only the host
  // knows and gave no `set_file_paths` (its own reader's, a pack's).
  std::string file_path(std::string_view name) const;
  void set_file_paths(std::function<std::string(std::string_view name)> paths) {
    paths_ = std::move(paths);
  }
  // THE TRACE (console/trace.hpp): the configs read and every place that set a setting.
  const Trace& trace() const { return trace_; }
  // A startup file that is not there, told so `cfg_trace` can say it was looked for.
  void note_missing(std::string_view name) {
    trace_.read({.name = std::string(name), .path = {}, .from = {}, .found = false});
  }
  // A config the host read itself and runs as `text`: appended, and listed by `cfg_trace` as `name`
  // at `path`, its settings counted as an `exec`'d file's are.
  void append_file(std::string_view name, std::string_view path, std::string_view text,
                   Source source = Source::local);
  bool write_file(std::string_view name, std::string_view text) const;
  // From here on `write_file` and `remove_file` touch no file and say they did, so a config can be
  // run only to see what it does (report.hpp § NOTHING SAVED).
  void hold_files() { files_held_ = true; }

  // OUTPUT: every printed line goes to the sink (default: kept in `output()`).
  void set_sink(std::function<void(std::string_view)> sink);
  // THE TYPIST: what types a line into the console as a player would (the drop-down console's
  // view sets it); a recipe's `con_type <line>` calls it, and does nothing without one.
  void set_typist(std::function<void(std::string_view)> typist) { typist_ = std::move(typist); }
  const std::function<void(std::string_view)>& typist() const { return typist_; }
  const std::function<void(std::string_view)>& sink() const { return sink_; }
  // A TAP sees every printed line too, before the sink (a log of a stretch of play); one at a
  // time, cleared by an empty function.
  void set_tap(std::function<void(std::string_view)> tap) { tap_ = std::move(tap); }
  void print(std::string_view line);
  // A line for the scrollback alone: printed like `print`, but `printing_quiet()` is true while the
  // sink takes it, so the drop-down console keeps it out of the notify lines (a game's print
  // marked for the console only).
  void print_quiet(std::string_view line);
  bool printing_quiet() const { return quiet_; }
  // A line from the game (a chat line, the server's print): printed, then every message trigger
  // it matches queues its alias.
  void message(std::string_view line);
  // Every message trigger `line` matches queues its alias (what `message` does after printing),
  // whatever its level.
  void fire_triggers(std::string_view line);
  // The same for a line of the game's print `level` (kTriggerLow .. kTriggerChat; `team`: a chat
  // line from the player's own team): a trigger fires on lines of its own level, a `t` trigger
  // on the team's chat alone. A firing sets `$triggermatch` to the line (cut at 255 bytes).
  void fire_triggers(std::string_view line, int level, bool team);
  const std::string& trigger_match() const { return trigger_match_; }
  void clear_trigger_match() { trigger_match_.clear(); }
  const std::vector<std::string>& output() const { return output_; }
  void clear_output() { output_.clear(); }

  // PROBLEMS since the last clear.
  const std::vector<Problem>& problems() const { return problems_; }
  void clear_problems() { problems_.clear(); }
  // Printed as "file:line: what (next)" and kept; `where` is the running command's when empty.
  void error(std::string_view what, std::string_view next,
             Problem::Severity severity = Problem::Severity::error);
  // Kept as a problem like `error`, but never printed: logged on the `console` channel at debug.
  // For what the player can do nothing about (a server's stuffed line the game refuses).
  void quiet_error(std::string_view what, std::string_view next);

  // KEYS: `key` (a name, normalize_key's form or any spelling of it) going down or up in `mode`.
  // A `+` bind runs on both edges. Unknown keys do nothing.
  // `at_ns` is the edge's time on `steady_now_ns`'s clock (an input event's own time; 0: now),
  // passed to the `+`/`-` command after the key's name (`+forward w <ns>`) for its Button.
  void key(std::string_view key, bool down, BindMode mode = BindMode::game, int64_t at_ns = 0);
  // Told when a key with no bind in `mode` goes down (its first press, not a repeat while held):
  // the key's normalized name, so a game can say so in its own words ("x is unbound"). One;
  // null removes it, and a game that sets it clears it when it goes.
  using UnboundKey = std::function<void(std::string_view key, BindMode mode)>;
  void on_unbound_key(UnboundKey fn) { unbound_key_ = std::move(fn); }

  // PRESETS (console/preset.hpp): the tables `add_preset_command` registered, by command name, so
  // `type <name>` can say what each level sets. A table outlives the console (it is static data).
  void note_preset(const PresetTable& table);
  const PresetTable* preset(std::string_view name) const;
  const std::map<std::string, const PresetTable*, std::less<>>& presets() const { return presets_; }

  // ALIASES.
  struct Alias {
    std::string body;
    bool temp = false;  // tempalias: not written by cfg_save
  };
  const std::map<std::string, Alias>& aliases() const { return aliases_; }
  void set_alias(std::string_view name, std::string_view body, bool temp);
  bool remove_alias(std::string_view name);
  void clear_aliases() { aliases_.clear(); }
  // THE GAME'S ALIASES, as for its binds (binds.hpp § THE DEFAULTS): the aliases as they stand
  // become the game's own (its default.cfg's), so a save with `bind_changes` writes only the
  // aliases the player made or changed since; `drop_default_aliases` takes away those still as
  // the game made them (another game's defaults coming), and returns how many.
  void keep_alias_defaults();
  int drop_default_aliases();

  // FUNCTIONS, CONDITIONS AND VARIABLES (funcs.cpp, docs/console.md § Functions, conditions and
  // variables). A function is a body of commands with named parameters, run at once when called
  // (as a command, or as `name(args)` in an expression) with a frame of its own variables, and
  // answering what its `return` gives ("" without one). A function never waits: a call ends in
  // the frame it is made in. A condition is a function of no parameters whose body is one
  // expression. A variable is a value a script keeps: in a function, that call's own; outside
  // one, the session's. Variables are never cvars, never listed by cvarlist and never saved.
  struct Func {
    std::vector<std::string> params;
    std::string body;   // the commands, or a condition's expression
    bool cond = false;  // `cond`: the body is one expression
    Origin where;       // where it was defined
  };
  const std::map<std::string, Func>& funcs() const { return funcs_; }
  // `name` defined (replacing one of that name); false with `why` when the name is taken by a
  // command, a cvar or an alias.
  bool define_func(std::string_view name, Func f, std::string& why);
  bool remove_func(std::string_view name);
  // One of the pure functions every expression may call (min, max, clamp, abs, len, lower,
  // contains, exists): no function, variable or alias may take its name.
  static bool builtin_func(std::string_view name);
  // Those functions documented, in the order a guide lists them.
  static std::vector<ValueDoc> builtin_func_docs();
  // `name` called with `args`: its result in `result`; false with `why` when it cannot run (none
  // of that name, too deep, a `wait` in it, a fault in its body's `return`).
  bool call_func(std::string_view name, const std::vector<std::string>& args, std::string& result,
                 std::string& why);
  // `text` evaluated as an expression (expr.hpp) where a bare word is a variable or a condition,
  // `name(...)` calls a function and `%name` reads a variable or a cvar.
  bool eval(std::string_view text, ExprValue& out, std::string& why);
  // The variable `name` as a script sees it here (the call's own, then the session's); null when
  // there is none.
  const std::string* var(std::string_view name) const;
  // `name` set where the running script is: in the call's frame inside a function, else the
  // session's. False with `why` when the name belongs to a command, cvar, macro or function.
  bool set_var(std::string_view name, std::string_view value, std::string& why);
  bool remove_var(std::string_view name);
  const std::map<std::string, std::string>& session_vars() const { return vars_; }
  // Inside a function: its own variables; null outside one.
  const std::map<std::string, std::string>* call_vars() const;
  // `return`: the running function's result, and the rest of its body left; false outside one.
  bool set_return(std::string value);

  // `wait [n]`: the running `run` stops after this command, and the next `n` - 1 runs run
  // nothing (n frames held; 1 when not given).
  void wait(int frames = 1) {
    waiting_ = true;
    held_runs_ = frames > 1 ? frames - 1 : 0;
  }
  // The host's clock in seconds (a window's wall time). Until one is set, `sleep` waits one frame.
  void set_clock(std::function<double()> now_s) { clock_ = std::move(now_s); }
  // `sleep <seconds>`: the running `run` stops after this command, and the runs after it do
  // nothing until the host's time is `seconds` later.
  void sleep(double seconds);
  // Whether a `sleep` holds the buffer now.
  bool sleeping() const { return clock_ && clock_() < wake_s_; }
  // `work` (a host's own commands: a config it runs at startup) run with the held commands set
  // aside, then put back behind whatever `work` left; the sleep holds on as it was.
  void past_sleep(const std::function<void()>& work);

  // COMPLETION: every command, alias and cvar starting with `prefix`, sorted.
  std::vector<std::string> complete(std::string_view prefix) const;
  // The nearest name to `name` (edit distance at most 2), or "".
  std::string suggest(std::string_view name) const;
  // A word's argument values (Quake II's `use`, `drop` and `give` complete the item names the
  // server listed), asked when a line `<word> <part>` is completed; the word need not be a
  // command here (a server's own words are forwarded by `set_unknown`). Null removes it.
  using ArgValues = std::function<std::vector<std::string>()>;
  void set_arg_values(std::string_view word, ArgValues values);
  // The values `word`'s argument completes to, in their own order; empty when none. A command
  // synonym with no values of its own completes as the command it runs.
  std::vector<std::string> arg_values(std::string_view word) const;

  // The whole player config cfg_save writes (cfg.hpp's format).
  std::string save_text() const;
  // One part of it (cfg.hpp § SAVING ONE PART).
  std::string save_text(const SaveScope& scope) const;

  struct Command {
    std::string help;
    CommandFn fn;
    uint32_t flags = 0;
    std::string layer;    // the cvars' layer when it was added (cvar.hpp § LAYERS)
    std::string values;   // what each value it takes does (set_command_values); "" none
    std::string related;  // related settings and commands (set_command_related); "" none
  };
  const std::map<std::string, Command>& commands() const { return commands_; }

  // MESSAGE TRIGGERS (script.cpp): a line containing `match` queues `alias`.
  struct Trigger {
    std::string alias;
    std::string match;
    int level = kTriggerHigh;  // the print level it fires on (kTriggerTeam: the team's chat)
  };
  std::vector<Trigger>& triggers() { return triggers_; }

  // Where a name no code reads was first set (`set`, `seta`, `setinfo`), for `ge cfg check`.
  const Origin* created_at(std::string_view name) const;
  void note_created(std::string_view name, const Origin& where);

  // The command running now (its origin and source), for a command's own problems.
  const Args* current() const { return current_; }
  // Set the command problems are reported against (a tool reporting outside a run); null: none.
  void set_current(const Args* a) { current_ = a; }
  // Expansion of `$name` against macros and cvars (what run does before a command).
  std::string expand_text(std::string_view text) const;
  // Run one command now, bypassing the buffer (if's branches use the buffer; this is for tests).
  void run_now(std::string_view command, Source source = Source::local);

 private:
  struct Entry {
    std::string text;
    Source source;
    Origin where;
    int depth;
    std::string via;      // the alias or file it came from, for a depth problem
    bool team = false;    // queued by a line under a team macro limit: held to it too
    uint32_t step = 0;    // the UNDO step it belongs to (0: none)
    std::string line;     // the step's line, as typed
    bool config = false;  // read from a config (cvar.hpp § SCOPES), or run by a line that was
  };
  void open_step(const Entry& e);  // UNDO: its step noting, the one before closed
  void close_step();
  friend void register_undo_commands(Console&);
  friend void register_func_commands(Console&);
  void dispatch(Entry& e);
  void run_entry(Entry& e);  // dispatched as a config's line or a typed one (cvar.hpp § SCOPES)
  // A command or an alias of that (lower-case) name.
  bool known_name(const std::string& name) const;
  void queue_front(std::string_view text, Source source, const Origin& where, int depth,
                   const std::string& via, bool keep_lines);
  // A config cfg_save wrote (its first line `kSavedHeader` or the older `kOldSavedHeader`,
  // cfg.hpp) with the lines of settings no game has any more left out (one taken away or renamed:
  // a line by its name, a game's own `set <game>:<name>`, and the older file's `seta`), and one
  // line in the scrollback saying which; any other text as it is.
  std::string without_gone_settings(std::string_view text, const Origin& where);
  // A file's text with its scopes settled (scope.hpp): a setting under its game's name, another
  // game's commands out. A name no game here has is a warning.
  std::string scopes_settled(std::string_view text, const Origin& where);
  void register_builtins();
  friend void register_script(Console&);
  friend void register_bind_commands(Console&);
  friend void register_builtin_commands(Console&);

  MarkupSettings markup_;  // before cvars_, which binds to it
  Cvars cvars_;
  Binds binds_;
  std::map<std::string, Command> commands_;
  std::map<std::string, CommandGate> gates_;
  struct CommandSynonym {
    std::string target, layer;
    bool own = false;  // runs in place of our command of the same name (`add_command_own`)
  };
  std::map<std::string, CommandSynonym> command_synonyms_;
  ManualInfo manual_;
  std::map<std::string, Alias> aliases_;
  std::map<std::string, const PresetTable*, std::less<>> presets_;
  std::map<std::string, Func> funcs_;
  std::map<std::string, std::string> vars_;  // the session's variables
  struct Frame {
    std::map<std::string, std::string> vars;
    std::string result;
    bool returned = false;
  };
  std::vector<Frame> frames_;                          // the functions running, innermost last
  std::map<std::string, std::string> alias_defaults_;  // keep_alias_defaults: name to body
  std::map<std::string, std::function<std::string()>> macros_;
  std::string width_prefix_, align_prefix_;        // set_macro_widths
  std::map<std::string, std::string> macro_help_;  // add_macro's help, by name
  std::set<std::string> team_macros_;              // MacroKind::team
  std::optional<TeamMacroLimit> macro_limit_;
  std::optional<TriggerQuiet> trigger_quiet_;
  std::string wait_owner_, wait_why_;  // limit_waits
  std::map<std::string, std::unique_ptr<Button>> buttons_;
  std::map<std::string, std::string> held_;  // key → the + command it went down with
  std::set<std::string> keys_down_;          // every key down now (`key_down`)
  UnboundKey unbound_key_;                   // told of a press no bind takes (`on_unbound_key`)
  std::vector<Trigger> triggers_;
  std::string trigger_match_;  // $triggermatch: the line the last trigger fired on
  std::vector<std::shared_ptr<void>> kept_;
  std::map<std::string, Origin> created_;
  Trace trace_;
  std::function<std::string(std::string_view name)> paths_;  // set_file_paths
  std::deque<Entry> buffer_;
  std::vector<std::filesystem::path> search_;
  std::filesystem::path config_;     // the session's config.cfg, or empty
  std::vector<std::string> layers_;  // add_config_layer
  std::function<bool(std::string_view)> remover_;
  Reader reader_;
  Reader fallback_;
  std::function<bool(const Args&)> unknown_;
  std::function<std::string(const Cvar&)> answer_note_;
  std::function<std::string(const Cvar&)> idle_note_;  // set_idle_note
  std::map<std::string, ArgValues, std::less<>> arg_values_;
  Writer writer_;
  std::map<std::string, std::shared_ptr<void>, std::less<>> named_;         // named_block
  std::map<std::string, std::function<std::string()>, std::less<>> parts_;  // add_save_part
  std::function<void(std::string_view)> sink_;
  std::function<void(std::string_view)> typist_;
  std::function<void(std::string_view)> tap_;
  std::vector<std::string> output_;
  std::vector<Problem> problems_;
  std::string current_via_;
  // Whether what the running command queues is held by the team macro limit.
  bool held_by_team() const;
  std::function<double()> clock_;  // set_clock: the host's clock, when it has one
  struct GameFunc {
    GameFn fn;
    bool team = false;
    std::string args, help;
  };
  std::map<std::string, GameFunc> game_funcs_;
  // UNDO: the steps kept each way and the one noting now.
  std::deque<UndoStep> undo_, redo_;
  UndoStep open_;
  std::string current_line_;
  // The small values last, widest first, so the class carries no padding.
  const Args* current_ = nullptr;
  double wake_s_ = 0;                // a `sleep` holds the buffer until the host's time reaches it
  mutable uint64_t team_reads_ = 0;  // team values read, ever: a call's own reads carried out
  int current_depth_ = 0;
  int wait_limit_ = 0, waits_in_row_ = 0;  // limit_waits
  // UNDO's numbers: the step noting now, the last step and the running command's (below).
  uint32_t open_id_ = 0, last_step_ = 0, current_step_ = 0;
  int held_runs_ = 0;   // `wait n`: runs still to pass with nothing run
  bool quiet_ = false;  // inside print_quiet
  bool waiting_ = false;
  bool files_held_ = false;             // hold_files
  mutable bool expanded_team_ = false;  // the last expansion used a team macro
  bool current_team_ = false;           // the running line is held by a team macro limit
};

// The game `scope`'s own file beside a cfg file: "empezar.cfg" under "baseq2" is
// "empezar.baseq2.cfg". Empty with no scope or when `file` is already one (cfg_save and exec's
// pair).
std::string game_file(std::string_view file, std::string_view scope);

// The built-in command sets, each registered by the Console's constructor.
void register_builtin_commands(Console& c);  // console_builtins.cpp
// A RECIPE's commands (`sleep`; docs/console.md § Recipes), registered only by a host started to
// run recipes (a window's `-recipes`), never in a player's console: a cfg, a bind or a server
// cannot reach them.
void add_recipe_commands(Console& c);      // console_builtins.cpp
void register_script(Console& c);          // script.cpp
void register_script_strings(Console& c);  // script_strings.cpp
// `hash`'s number: each byte with bit 5 cleared (letters in either case alike), h = c + 64h +
// 65536h - h, wrapping at 2^32.
uint32_t text_hash(std::string_view text);
void register_bind_commands(Console& c);     // console_binds.cpp
void register_pattern_commands(Console& c);  // console_patterns.cpp
void register_more_commands(Console& c);     // console_more.cpp
void register_undo_commands(Console& c);     // undo.cpp
void register_func_commands(Console& c);     // funcs.cpp
void register_trace_command(Console& c);     // trace.cpp

// The branch an `if` command (`command`, its first word `if`) takes now, its condition tested as
// `if` tests it; false, the fault printed, when it cannot be tested (script.cpp). A bind whose
// command is an `if` (`bindif`) chooses so on the press.
bool if_branch(Console& c, std::string_view command, std::string& branch);

}  // namespace ge::console
