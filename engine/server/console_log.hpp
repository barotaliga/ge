// THE CONSOLE LOG: every line the dedicated server's terminal prints, also written to a file
// (Quake II's `logfile` and `logfile_name` are its spellings):
// - `con_logfile`: 0 no log (the default); 1 a new file at each opening; 2 or more added to the
// end.
// - `con_logfile_name` ("console"): the file is `logs/<name>.log` in the game's folder.
// - each line has the local date and time before it ("[%Y-%m-%d %H:%M] ", macros.hpp's patterns),
//   written through the C library's buffer (a game's own spellings may still ask for another
//   prefix or flushing: Quake II's window log).
// A change to any of them while the log is open closes it ("Closing console log.") and opens it
// again ("Logging console to <path>"); a file that cannot be opened says so and the log stays off.
// main.cpp checks the settings each frame and its terminal's sink writes the lines. A program with
// a window keeps the same log of its console with the same four settings
// (`add_window_log_settings`, kept in the player's config), checked as each line is printed.
//
// ge:summary The dedicated server's console log: every terminal line into logs/<name>.log
// ge:keywords console-log logfile logfile_name logfile_prefix logfile_flush con_logfile
// ge:keywords con_logfile_name log-file buffering
// ge:keywords add_window_log_settings console_log_print client-log window-log
// ge:skill net console
// ge:test tests/server_console_log_test.cpp
#pragma once

#include <cstdio>
#include <ctime>
#include <string>
#include <string_view>

#include "console/console.hpp"

namespace ge::server {

struct ConsoleLog {
  std::FILE* file = nullptr;
  std::string path;  // the open file's path
  // The settings the file was opened with (the next check compares).
  int mode = 0;
  int flush = 0;
  std::string name;
  std::string folder;

  ConsoleLog() = default;
  ConsoleLog(const ConsoleLog&) = delete;
  ConsoleLog& operator=(const ConsoleLog&) = delete;
  ~ConsoleLog();
};

// The log brought to the settings: closed, opened or both when any differs from what it was opened
// with. Each line to print (ending in a newline) is added to `said`; "Closing console log." is
// written into the file before it closes.
void console_log_update(ConsoleLog& log, int mode, std::string_view folder, std::string_view name,
                        int flush, std::string& said);
// One printed line written with `prefix` (terminal_prefix's rules) before it, when the log is open.
void console_log_line(ConsoleLog& log, std::string_view prefix, std::string_view line,
                      const std::tm& now);
// The log closed with its last line written.
void console_log_close(ConsoleLog& log);

// A window's console log settings (the four above, the server's defaults).
struct ConsoleLogSettings {
  int mode = 0;
  int flush = 0;
  std::string name = "console";
  std::string prefix = "[%Y-%m-%d %H:%M] ";
};
// The four settings over `s` for a program with a window (`s` must outlive `con`); a dedicated
// server binds its own (server_cvars.cpp).
void add_window_log_settings(console::Console& con, ConsoleLogSettings& s);
// One printed line of a window's console: the log brought to `s` (opening or closing it, each line
// that says so added to `said`), then the line written with the prefix when it is open.
void console_log_print(ConsoleLog& log, const ConsoleLogSettings& s, std::string_view folder,
                       std::string_view line, const std::tm& now, std::string& said);

}  // namespace ge::server
