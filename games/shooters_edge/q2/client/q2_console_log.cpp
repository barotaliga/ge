// Quake II's console log (q2_console_log.hpp).
//
// ge:summary Quake II's console log: the cvars, the log kept to them, each printed line written
// ge:keywords q2 logfile logfile_flush logfile_name logfile_prefix console-log
// ge:skill console shooter
// ge:test tests/shooters_edge_q2_console_log_test.cpp
#include "shooters_edge/q2/client/q2_console_log.hpp"

#include "shooters_edge/client/cvar_layers.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_console_log_cvars(con::Cvars& v, ConsoleLog& log) {
  v.bind({.name = "logfile",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Whether everything the console prints is kept in a log file.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 9,
          .values = "0: no log (the default); 1: kept in logs/<logfile_name>.log, a new file each "
                    "time it opens; 2 or more: added to the end of the file"},
         &log.mode);
  v.bind({.name = "logfile_flush",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "How soon each line of the log file reaches the disk.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 9,
          .values = "0: now and then (the default); 1: each line at once; 2 or more: nothing held "
                    "back at all"},
         &log.flush);
  v.bind({.name = "logfile_name",
          .fallback = "console",
          .flags = con::kArchive,
          .help = "The log file's name, in the logs folder beside your settings.",
          .kind = con::CvarKind::text,
          .values = "TEXT: the name, .log added (console the default)"},
         &log.name);
  v.bind({.name = "logfile_prefix",
          .fallback = "[%Y-%m-%d %H:%M] ",
          .flags = con::kArchive,
          .help = "What is written before each line of the log file.",
          .kind = con::CvarKind::text,
          .values = "TEXT: a time pattern, %Y-%m-%d the date and %H:%M:%S the time, <?> the "
                    "line's kind and @ the seconds ([%Y-%m-%d %H:%M] the default); \"\": none"},
         &log.prefix);
}

void console_log_line(ConsoleLog& log, const std::filesystem::path& dir, std::string_view line,
                      std::time_t now, const std::function<void(std::string_view)>& show) {
  std::tm parts{};
#if defined(_WIN32)
  localtime_s(&parts, &now);
#else
  localtime_r(&now, &parts);
#endif
  std::string said;
  ge::server::console_log_update(*log.file, log.name.empty() ? 0 : log.mode, dir.string(), log.name,
                                 log.flush, said);
  for (size_t at = 0; at < said.size();) {
    const size_t end = said.find('\n', at);
    const std::string_view one(said.data() + at,
                               (end == std::string::npos ? said.size() : end) - at);
    if (show) show(one);
    if (one != "Closing console log.")  // the closed file had it; the new one starts with its own
      ge::server::console_log_line(*log.file, log.prefix, one, parts);
    at = end == std::string::npos ? said.size() : end + 1;
  }
  ge::server::console_log_line(*log.file, log.prefix, line, parts);
}

namespace {

// Quake II's console log kept across switches: the console's sink wrapped once (when it has one),
// the log off while another game is loaded (its file closed by the next line printed).
struct LogState final : ModuleCvarState {
  std::shared_ptr<ConsoleLog> log = std::make_shared<ConsoleLog>();
  bool hooked = false;
  void set_aside() override {
    log->mode = 0;
    log->flush = 0;
  }
};

}  // namespace

void add_q2_console_log(con::Console& c, GameCvarValues& v) {
  std::unique_ptr<ModuleCvarState>& slot = v.module_state["q2"];
  if (!slot) slot = std::make_unique<LogState>();
  auto& state = static_cast<LogState&>(*slot);
  state.set_aside();  // the settings' defaults, bound again below
  if (!state.hooked && c.sink()) {
    state.hooked = true;
    c.set_sink([&c, log = state.log, before = c.sink()](std::string_view line) {
      if (log->mode > 0 || log->file->file != nullptr)  // its opening or closing shown first
        console_log_line(*log, c.search_path().empty() ? "." : c.search_path().front(), line,
                         std::time(nullptr), before);
      before(line);
    });
  }
  add_console_log_cvars(c.cvars(), *state.log);
}

}  // namespace shooters_edge::client
