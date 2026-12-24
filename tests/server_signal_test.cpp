// engine/server: the dedicated process stopped by a signal, as `kill` or a service manager stops
// it. It ends as `quit` ends it: its loop comes to its end, the recording closed, exit code 0.
//
// ge:summary Test: a dedicated server stopped by a terminate signal ends cleanly
// ge:keywords test sigterm stop-signal clean-stop dedicated-server recording server_main
// ge:skill net testing
#include <chrono>
#include <csignal>
#include <filesystem>
#include <future>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "server/main.hpp"
#include "server/sample.hpp"

namespace {

// Whether `sig` has a handler. Windows can only tell by setting one: the default is put in and what
// was there put back; one that comes in between is left alone.
bool handled(int sig) {
  void (*const was)(int) = std::signal(sig, SIG_DFL);
  if (was == SIG_DFL || was == SIG_ERR) return false;
  std::signal(sig, was);
  return true;
}

}  // namespace

TEST(a_terminate_signal_ends_the_server_as_quit_does) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_server_signal";
  fs::remove_all(root);
  fs::create_directories(root / "base");
  const fs::path rec = root / "match.ged";
  std::vector<std::string> args{"gesample",
                                "--offline",
                                "--realtime",
                                "--for=0",
                                "--root=" + root.string(),
                                "--record=" + rec.string()};
  std::vector<char*> argv;
  argv.reserve(args.size());
  for (std::string& a : args) argv.push_back(a.data());
  const bool before = handled(SIGTERM);
  CHECK(!before);
  if (before) return;
  std::future<int> code = std::async(std::launch::async, [&argv] {
    return ge::server::server_main(static_cast<int>(argv.size()), argv.data(),
                                   ge::server::sample_game());
  });
  // Up once it listens for the signal; one sent sooner would end this test.
  for (int i = 0; i < 1000 && !handled(SIGTERM); i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(handled(SIGTERM));
  if (!handled(SIGTERM)) std::_Exit(1);  // it never came up: nothing would end it
  std::raise(SIGTERM);
  CHECK(code.get() == 0);
  CHECK(fs::exists(rec) && fs::file_size(rec) > 0);
  fs::remove_all(root);
}
