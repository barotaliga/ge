// THE PROGRAMS A GAME STARTS (its player CLI, its HOST page, `ge server`; spawn.hpp): the
// window joined to a server or hosting one, the dedicated server, each started DETACHED (its own
// session, so it outlives whoever started it and a closed terminal), its output and errors written
// to a log file, and later asked whether it still runs and stopped.
// POSIX (`posix_spawn`, a new session where the C library offers one) on Linux and macOS;
// `CreateProcess`, detached, on Windows.
//
// ge:summary The programs a game starts: detached, logged, asked after, stopped
// ge:keywords gamecli process spawn detached posix_spawn createprocess pid alive stop kill log
// ge:keywords idle low-priority
// ge:keywords self_dir self_program program_path executable
// ge:skill net agent-interface
// ge:test tests/gamecli_cli_test.cpp tests/server_process_test.cpp
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace ge::server {

// `argv` (argv[0] the program's path) started detached in `cwd` ("": the CLI's), its output and
// errors appended to `log`; true with its process id in `pid`, false with `error`. `idle`: at the
// lowest priority, for work beside a game that is being played.
bool spawn_detached(const std::vector<std::string>& argv, const std::string& cwd,
                    const std::string& log, long& pid, std::string& error, bool idle = false);
// `argv` run to its end (argv[0] found on the PATH when it names no folder), its output and errors
// appended to `log`; true with its exit code in `code`, false with `error` when it did not start.
// Run in `cwd` ("": the caller's); `started` is told its process id as soon as it runs.
bool run_wait(const std::vector<std::string>& argv, const std::string& log, int& code,
              std::string& error, const std::string& cwd = "",
              const std::function<void(long)>& started = {});
// Whether process `pid` still runs (a child of this process that ended is reaped). `code`: when it
// has ended just now, its exit code (128 and the signal's number for one a signal ended); -1 when
// the system no longer knows it.
bool process_alive(long pid, int* code = nullptr);
// Process `pid` asked to stop, then made to after `grace_ms`; false with `error` when it cannot be.
bool process_stop(long pid, int grace_ms, std::string& error);
// The asking alone, without waiting (Windows, where a program cannot be asked, ends it).
void process_ask_stop(long pid);
// The last line of the log at `path` that says something; "" when none does.
std::string last_line(const std::string& path);

// The running program's own file, and the folder it is in (`argv0` when the platform cannot say),
// without a trailing separator; "" and "." when unknown.
std::string self_program(const char* argv0);
std::string self_dir(const char* argv0);
// `<dir>/<name>` with the platform's executable suffix (".exe" on Windows).
std::string program_path(const std::string& dir, const std::string& name);

}  // namespace ge::server
