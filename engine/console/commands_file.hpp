// A CONSOLE FED BY A FILE: a program started by a launcher (a player's game CLI, a host page)
// runs each whole line another process appends to a file, a few times a second. The lines
// already there when it starts are old ones, a file cut shorter is read again from its start, and
// a last line without its newline waits for it. The dedicated server's `--commands` and the
// window's `-commands` read theirs this way; server/spawn.hpp's `hosted_command` writes one.
//
//   CommandsFile f = commands_file_open(path);   // what is there now is skipped
//   con.execute(commands_added(f));              // each frame, or a few times a second
//   CommandsFeed{f}.feed(con, now_ns);           // the same, four times a second at most
//
// ge:summary A console fed by a file: the whole lines another process appended since the last look
// ge:keywords commands-file console-file launcher hosted_command commands_added run-at-runtime
// ge:keywords window-console append tail
// ge:skill console agent-interface
// ge:test tests/console_commands_file_test.cpp
#pragma once

#include <cstdint>
#include <ios>
#include <string>

namespace ge::console {

class Console;

struct CommandsFile {
  std::string path;         // "": none (commands_added answers nothing)
  std::streamoff seen = 0;  // the bytes already run
};

// The file at `path`, its present lines taken as already run.
CommandsFile commands_file_open(const std::string& path);

// The whole lines appended since the last look ("" when none), each ending in a newline.
std::string commands_added(CommandsFile& f);

// A program's frame loop over a commands file: looks four times a second at most and runs what
// was added on `con` as typed there.
struct CommandsFeed {
  CommandsFile file;
  uint64_t next_ns = 0;
  void feed(Console& con, uint64_t now_ns);
};

}  // namespace ge::console
