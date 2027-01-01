// The window's last words (crash_note.hpp).
//
// ge:summary An uncaught exception's line on stderr and in crash.txt in the settings folder
// ge:keywords crash crash-txt uncaught-exception say_crash
// ge:skill platform shooter
#include "shooters_edge/client/window/crash_note.hpp"

#include <cstdio>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>

#include "platform/window.hpp"
#include "shooters_edge/client/demos/hot_append.hpp"
#include "shooters_edge/client/demos/net_refine.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"

namespace shooters_edge::client {

void say_crash(const std::string& what) {
  const std::string line =
      "shooters_edge: stopped by " + what +
      ". This is a bug: run the same command under lldb or gdb with a breakpoint on __cxa_throw "
      "to see where it was thrown.";
  std::fprintf(stderr, "%s\n", line.c_str());
  const std::string prefs = ge::platform::prefs_dir("gameengine2", "shooters_edge");
  if (prefs.empty()) return;
  const std::filesystem::path at = std::filesystem::path(prefs) / "crash.txt";
  std::ofstream out(at, std::ios::app);
  if (!out) return;
  const std::time_t now = std::time(nullptr);
  char when[32] = {};
  std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", std::localtime(&now));  // NOLINT
  out << when << " " << line << "\n";
  std::fprintf(stderr, "shooters_edge: the line above is kept in %s\n", at.string().c_str());
}

static int caught_run(int argc, char** argv, int (*run)(int, char**)) {
  try {
    return run(argc, argv);
  } catch (const std::exception& e) {
    say_crash(std::string("an uncaught exception: ") + e.what());
  } catch (...) {
    say_crash("an uncaught exception that is not a std::exception");
  }
  return 1;
}

int guarded_main(int argc, char** argv, int (*run)(int, char**)) {
#ifndef _WIN32
  // A log file shows each line as it is said: `secli logs demo` is read while the demo plays.
  // (Windows' C library takes a line buffer for a full one.)
  std::setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
#endif
  const int code = caught_run(argc, argv, run);
  own_maps_stop();
  hot_wait();
  net_wait();
  return code;
}

}  // namespace shooters_edge::client
