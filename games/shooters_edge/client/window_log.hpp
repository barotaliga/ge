// THE WINDOW'S CONSOLE LOG: every line the console prints copied to a text file while the engine's
// `con_logfile` is on (server/console_log.hpp: `con_logfile`, `con_logfile_flush`,
// `con_logfile_name`, `con_logfile_prefix`), in the folder the settings are saved in (the console's
// first search directory), as `logs/<name>.log`. Every game's: Quake II's `logfile*` spellings are
// synonyms in its layer.
// The settings are checked as each line is printed: a change closes the file ("Closing console
// log.") and opens it again ("Logging console to <path>"), those lines shown before the line and
// the opening written into the new file.
//
// ge:summary The window's console log: the engine's con_logfile settings and the console's lines
// ge:keywords window-log console-log con_logfile logfile log-file add_window_log
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_spellings_test.cpp
#pragma once

#include "console/console.hpp"
#include "server/console_log.hpp"

namespace shooters_edge::client {

struct WindowLog {
  ge::server::ConsoleLogSettings settings;
  ge::server::ConsoleLog file;
};

// The engine's log settings on `c` over `log` (in the engine layer), and the console's sink (set
// first) wrapped to write each printed line; `log` must outlive `c`.
void add_window_log(ge::console::Console& c, WindowLog& log);

}  // namespace shooters_edge::client
