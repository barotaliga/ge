// The ask, defined (config_ask.hpp): the game's window run to report, or the CLI's own working out.
//
// ge:summary The ask's definitions: the game run to report, and the CLI's own working out
// ge:keywords gamecli ask_game settings-report report_words spawn timeout
// ge:skill agent-interface console
// ge:test tests/gamecli_config_test.cpp
#include "cli/game/config_ask.hpp"

#include <cctype>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

#include "cli/game/commands.hpp"
#include "cli/game/player_config.hpp"
#include "console/cfg.hpp"
#include "console/lex.hpp"
#include "core/replace_file.hpp"
#include "server/process.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;

namespace {

constexpr auto kMostWait = std::chrono::seconds(90);

// The folder of one ask, gone with it.
struct Scratch {
  fs::path dir;
  explicit Scratch(const Ctx& ctx) {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    std::error_code ec;
    dir = fs::absolute(fs::path(ctx.places.state) / ("ask-" + std::to_string(now)), ec);
    fs::create_directories(dir, ec);
  }
  ~Scratch() {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
  Scratch(const Scratch&) = delete;
  Scratch& operator=(const Scratch&) = delete;
};

bool read_back(const fs::path& file, con::Report& out, std::string& error) {
  std::string text;
  if (!read_text(file, text)) {
    error = "it wrote no report";
    return false;
  }
  return con::read_report(text, out, error);
}

// The commands of the last report of this game: a report that holds nothing else.
fs::path commands_file(const Ctx& ctx) {
  std::string name = "commands-";
  for (const char c : ctx.places.game.empty() ? std::string(ctx.spec.game) : ctx.places.game)
    name += std::isalnum(static_cast<unsigned char>(c)) != 0 ? c : '-';
  return fs::path(ctx.places.state) / (con::lower(name) + ".json");
}

int ask_window(Ctx& ctx, const std::string& program, const std::vector<std::string>& lines,
               bool writes, Asked& out) {
  const Scratch scratch(ctx);
  const fs::path now = scratch.dir / "now.json", then = scratch.dir / "then.json",
                 ask = scratch.dir / "ask.txt";
  std::string text = "cfg_report " + quoted(now.generic_string()) + "\n";
  if (!lines.empty() && !writes) text += std::string(con::kNothingSaved) + "\n";
  for (const std::string& l : lines) text += l + "\n";
  if (!lines.empty()) text += "cfg_report " + quoted(then.generic_string()) + "\n";
  std::error_code ec;
  fs::create_directories(ctx.places.logs, ec);
  const std::string log = (fs::path(ctx.places.logs) / "settings-report.log").string();
  fs::remove(log, ec);
  const std::string read_log = "read " + log;
  if (!core::replace_file(ask, text))
    return refuse(ctx, 1, scratch.dir.string() + " cannot be written",
                  "check the folder's permissions, or pass --state=<dir>");
  std::vector<std::string> argv = {program};
  ctx.spec.report_words(ctx, ask.generic_string(), argv);
  for (const std::string& w : con::tokenize(ctx.flag("args"))) argv.push_back(w);
  long pid = 0;
  std::string error;
  if (!server::spawn_detached(argv, "", log, pid, error)) return refuse(ctx, 1, error, read_log);
  const auto start = std::chrono::steady_clock::now();
  while (server::process_alive(pid)) {
    if (std::chrono::steady_clock::now() - start > kMostWait) {
      server::process_stop(pid, 2000, error);
      return refuse(ctx, 1,
                    std::string(ctx.spec.title) + " did not finish its start in " +
                        std::to_string(kMostWait.count()) + " seconds",
                    read_log);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  if (!read_back(now, out.now, error) || (!lines.empty() && !read_back(then, out.then, error)))
    return refuse(ctx, 1,
                  std::string(ctx.spec.title) + " could not say what its settings are: " + error,
                  read_log);
  con::Report commands;
  commands.commands = out.now.commands;
  core::replace_file(commands_file(ctx), con::report_json(commands));
  return 0;
}

int work_out(Ctx& ctx, const std::vector<std::string>& lines, Asked& out) {
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  con::Console& c = *p.console;
  std::vector<fs::path> dirs = config_folders(ctx);
  dirs.push_back(p.dir);
  c.set_search_path(dirs);
  // The engine's own order (console/cfg.hpp § STARTUP) over the game's files.
  std::vector<con::StartStep> order;
  using Kind = con::StartStep::Kind;
  order.push_back({Kind::file, std::string(con::kDefaultFile), {}});
  order.push_back({Kind::keep_defaults, {}, {}});
  // The loaded game's own file runs with config.cfg, which it stands beside (`Console::exec_file`).
  const std::string beside = con::game_file(con::kConfigFile, c.cvars().scope());
  for (const Player::File& f : p.files)
    if (f.there && !(p.have_config && f.path == p.dir / beside))
      order.push_back({Kind::file, f.path.string(), {}});
  // With no config.cfg there it is read all the same.
  if (std::error_code ec;
      !beside.empty() && !p.have_config && ctx.places.own.empty() && fs::exists(p.dir / beside, ec))
    order.push_back({Kind::file, (p.dir / beside).string(), {}});
  order.push_back({Kind::file, std::string(con::kAutoexecFile), {}});
  order.push_back({Kind::command_line, {}, {}});
  con::start(c, order, con::tokenize(ctx.flag("args")));
  out.now = con::make_report(c);
  con::hold_saves(c);
  for (const std::string& l : lines) c.execute(l);
  if (!lines.empty()) out.then = con::make_report(c);
  out.from_game = false;
  out.note = "worked out from the configs by " + std::string(ctx.spec.cli) +
             ", not asked of the game: what " + ctx.spec.title +
             " changes itself as it starts is not in it";
  if (!p.have_catalog) out.note += "; " + no_catalog_note(ctx);
  return 0;
}

// A server's and the hub's settings: read here, by their own code and in their own order.
int ask_side(Ctx& ctx, const std::vector<std::string>& lines, Asked& out) {
  Player p;
  if (!load_player(ctx, p, true)) return 1;
  con::Console& c = *p.console;
  out.now = con::make_report(c);
  if (lines.empty()) return 0;
  c.set_search_path(config_folders(ctx));
  con::hold_saves(c);
  for (const std::string& l : lines) c.execute(l);
  c.cvars().apply_latched();  // as if started on it: nothing waits for a new map
  out.then = con::make_report(c);
  return 0;
}

}  // namespace

std::string quoted(const std::string& name) { return "\"" + name + "\""; }

void have_catalog_written(Ctx& ctx) {
  const std::string program = window_path(ctx);
  std::error_code ec;
  if (ctx.spec.report_words == nullptr || ctx.spec.window[0] == '\0' || !fs::exists(program, ec))
    return;
  const std::string said = ctx.out;
  Asked a;
  ask_window(ctx, program, {}, false, a);
  ctx.out = said;
}

std::vector<con::ReportCommand> game_commands(Ctx& ctx) {
  const std::string program = window_path(ctx);
  std::error_code ec;
  if (!need_places(ctx) || ctx.spec.report_words == nullptr || ctx.spec.window[0] == '\0' ||
      !fs::exists(program, ec))
    return {};
  const fs::path file = commands_file(ctx);
  if (!fs::exists(file, ec) || fs::last_write_time(file, ec) < fs::last_write_time(program, ec))
    have_catalog_written(ctx);
  con::Report kept;
  std::string error;
  return read_back(file, kept, error) ? kept.commands : std::vector<con::ReportCommand>();
}

namespace {

int ask(Ctx& ctx, const std::vector<std::string>& lines, bool only_game, Asked& out) {
  if (!need_places(ctx)) return 1;
  if (ctx.side != Side::client) return ask_side(ctx, lines, out);
  const std::string program = window_path(ctx);
  std::error_code ec;
  const bool can = ctx.spec.report_words != nullptr && ctx.spec.window[0] != '\0';
  if (can && fs::exists(program, ec)) return ask_window(ctx, program, lines, only_game, out);
  if (only_game)
    return refuse(ctx, 1,
                  can ? "the game writes its own configs, and " + program + " is not there"
                      : std::string(ctx.spec.title) + " cannot do this from outside",
                  can ? "pass --bin=<the folder holding " + std::string(ctx.spec.window) + ">"
                      : "type `" + (lines.empty() ? std::string("cfg_save") : lines.back()) +
                            "` in the game's console");
  return work_out(ctx, lines, out);
}

void put_over(std::string& text, const std::string& value) {
  const std::string was = "\"" + value + "\"", now = "\"(set)\"";
  for (size_t at = 0; (at = text.find(was, at)) != std::string::npos; at += now.size())
    text.replace(at, was.size(), now);
}

// The passwords of a report hidden (player_config.hpp § PASSWORDS).
void hide_passwords(con::Report& r) {
  for (con::ReportRan& x : r.ran)
    for (const std::string& w : con::tokenize(x.text))
      if (secret_name(w)) {
        x.text = x.name + " (hidden)";
        break;
      }
  for (con::ReportSetting& s : r.settings) {
    if (!secret_name(s.name)) continue;
    std::vector<std::string*> values = {&s.value, &s.waiting};
    for (con::ReportSet& x : s.sets) values.insert(values.end(), {&x.value, &x.left});
    for (std::string* v : values) {
      if (v->empty()) continue;
      for (std::string& line : s.trace) put_over(line, *v);
      *v = "(set)";
    }
  }
}

}  // namespace

int ask_game(Ctx& ctx, const std::vector<std::string>& lines, bool only_game, Asked& out) {
  const int rc = ask(ctx, lines, only_game, out);
  hide_passwords(out.now);
  hide_passwords(out.then);
  return rc;
}

}  // namespace ge::gamecli
