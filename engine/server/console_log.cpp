// ge:summary The dedicated server's console log: every terminal line into logs/<name>.log
// ge:keywords console-log logfile logfile_flush con_logfile
// ge:skill net console
// ge:test tests/server_console_log_test.cpp
#include "server/console_log.hpp"

#include <filesystem>
#include <string>
#include <system_error>

#include "server/macros.hpp"

namespace ge::server {

ConsoleLog::~ConsoleLog() {
  if (file != nullptr) std::fclose(file);
}

void console_log_close(ConsoleLog& log) {
  if (log.file == nullptr) return;
  std::fputs("Closing console log.\n", log.file);
  std::fclose(log.file);
  log.file = nullptr;
  log.path.clear();
}

void console_log_update(ConsoleLog& log, int mode, std::string_view folder, std::string_view name,
                        int flush, std::string& said) {
  if (mode == log.mode && flush == log.flush && name == log.name && folder == log.folder) return;
  if (log.file != nullptr) said += "Closing console log.\n";
  console_log_close(log);
  log.mode = mode;
  log.flush = flush;
  log.name = name;
  log.folder = folder;
  if (mode <= 0) return;
  const std::filesystem::path dir = std::filesystem::path(folder) / "logs";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  const std::string path = (dir / (std::string(name) + ".log")).generic_string();
  // Binary: every line ends in one newline on every platform, as the file is read back.
  log.file = std::fopen(path.c_str(), mode == 1 ? "wb" : "ab");
  if (log.file == nullptr) {
    said += "Couldn't open " + path + " for logging.\n";
    return;
  }
  if (flush >= 2) std::setvbuf(log.file, nullptr, _IONBF, 0);  // 1: flushed after each line
  log.path = path;
  said += "Logging console to " + path + "\n";
}

void console_log_line(ConsoleLog& log, std::string_view prefix, std::string_view line,
                      const std::tm& now) {
  if (log.file == nullptr) return;
  std::string text = terminal_prefix(prefix, LineLevel::normal, now);
  text.append(line);
  text.push_back('\n');
  std::fwrite(text.data(), 1, text.size(), log.file);
  if (log.flush == 1) std::fflush(log.file);
}

void add_window_log_settings(console::Console& con, ConsoleLogSettings& s) {
  console::Cvars& v = con.cvars();
  v.bind({.name = "con_logfile",
          .fallback = "0",
          .flags = console::kArchive,
          .help = "Whether everything the console prints is kept in a log file too.",
          .kind = console::CvarKind::integer,
          .min = 0,
          .max = 9,
          .values = "0: no log (the default); 1: kept in logs/<con_logfile_name>.log, a new file "
                    "each time it opens; 2 or more: added to the end of the file",
          .related = "con_logfile_name con_logfile_flush con_logfile_prefix"},
         &s.mode);
  v.bind({.name = "con_logfile_flush",
          .fallback = "0",
          .flags = console::kArchive,
          .help = "How soon each line of the log file reaches the disk.",
          .kind = console::CvarKind::integer,
          .min = 0,
          .max = 9,
          .values = "0: now and then (the default); 1: each line at once; 2 or more: nothing held "
                    "back at all",
          .related = "con_logfile"},
         &s.flush);
  v.bind({.name = "con_logfile_name",
          .fallback = "console",
          .flags = console::kArchive,
          .help = "The log file's name, in the logs folder.",
          .kind = console::CvarKind::text,
          .values = "TEXT: the name, .log added (console the default)",
          .related = "con_logfile"},
         &s.name);
  v.bind({.name = "con_logfile_prefix",
          .fallback = "[%Y-%m-%d %H:%M] ",
          .flags = console::kArchive,
          .help = "What is written before each line of the log file.",
          .kind = console::CvarKind::text,
          .values = "TEXT: a time pattern, %Y-%m-%d the date and %H:%M:%S the time, <?> the "
                    "line's kind and @ its letter ([%Y-%m-%d %H:%M] the default); \"\": none",
          .related = "con_logfile"},
         &s.prefix);
}

void console_log_print(ConsoleLog& log, const ConsoleLogSettings& s, std::string_view folder,
                       std::string_view line, const std::tm& now, std::string& said) {
  console_log_update(log, s.mode, folder, s.name, s.flush, said);
  // A printed text of several lines is written line by line, each with its own prefix.
  while (!line.empty()) {
    const size_t end = line.find('\n');
    console_log_line(log, s.prefix, line.substr(0, end), now);
    if (end == std::string_view::npos) break;
    line.remove_prefix(end + 1);
  }
}

}  // namespace ge::server
