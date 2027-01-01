// server/scale_beside.hpp: a template's words filled in, and a program kept as it is asked for:
// started, left alone, ended and started again when its words change, tried again when it falls.
//
// ge:summary Test: the programs beside --scale's servers: words filled in, started, ended, retried
// ge:keywords test server scaling beside template spawn restart
// ge:skill net testing
#include "server/scale_beside.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "check.hpp"
#include "server/process.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gs = ge::server;
using Words = std::vector<std::string>;

TEST(scale_beside_a_word_nobody_gave_a_value_is_left_out) {
  const std::string tool = "setv --watch={server} --port={port} --web={web} --quiet";
  CHECK(gs::beside_words(tool, {{"server", "127.0.0.1:9"}, {"port", "27950"}, {"web", "8001"}}) ==
        (Words{"setv", "--watch=127.0.0.1:9", "--port=27950", "--web=8001", "--quiet"}));
  CHECK(gs::beside_words(tool, {{"server", "127.0.0.1:9"}, {"port", "27950"}, {"web", ""}}) ==
        (Words{"setv", "--watch=127.0.0.1:9", "--port=27950", "--quiet"}));
  CHECK(gs::beside_words("+set sv_tvport {feed}", {{"feed", "4"}}) ==
        (Words{"+set", "sv_tvport", "4"}));
}

TEST(scale_beside_a_program_runs_as_it_is_asked_for) {
  const std::string dir = fs::path(gs::self_dir(nullptr)).parent_path().string();
  if (!fs::exists(gs::program_path(dir, "gesample"))) {
    std::printf("skipped: no gesample beside the tests (make build makes it)\n");
    return;
  }
  const fs::path home = fs::temp_directory_path() / "ge_scale_beside_test";
  ge::test::clear_dir(home);
  fs::create_directories(home);
  const gs::BesideHost host{dir, home.string(), nullptr};
  gs::Beside b;
  b.name = "base TV 1";
  std::vector<std::string> said;
  int64_t now = 1'000'000;
  const auto step = [&](const Words& words, const std::function<bool()>& done) {
    for (int i = 0; i < 1000 && !done(); i++) {
      gs::beside_step(b, host, words, now, said);
      now += 1000;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return done();
  };
  const Words first{"gesample", "--port=27674", "--root=" + home.string()};
  Words second = first;
  second[1] = "--port=27675";
  CHECK(step(first, [&] { return gs::beside_up(b); }));
  const long pid = b.pid;
  gs::beside_step(b, host, first, now, said);
  CHECK(b.pid == pid);
  CHECK(step(second, [&] { return gs::beside_up(b) && b.pid != pid; }));
  CHECK(!gs::process_alive(pid));
  CHECK(step({}, [&] { return b.pid == 0; }));
  CHECK(said.size() == 4);  // starts, has ended, starts, has ended

  // One that falls over waits before its next start, longer each time, and says why.
  const Words wrong{"gesample", "--no-such-flag"};
  CHECK(step(wrong, [&] { return b.fails == 1; }));
  CHECK(!b.trouble.empty());
  CHECK(b.not_before_us == now - 1000 + 5'000'000);
  gs::beside_step(b, host, wrong, now, said);
  CHECK(b.pid == 0);
  now = b.not_before_us;
  CHECK(step(wrong, [&] { return b.fails == 2; }));
  // One that is not there says so.
  CHECK(step({"gesnothing"}, [&] { return b.trouble.find("gesnothing") != std::string::npos; }));
  ge::test::clear_dir(home);
}
