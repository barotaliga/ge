// engine/server/main: many servers from one process (`--ports`). On the sample game's dedicated
// server: two ports from one command, each answering with the name and slots its own
// servers/<port>.cfg gives over the shared server.cfg, every line tagged with its port, a commands
// file's `@PORT quit` ending one while the other plays on and `@all quit` ending the process; the
// flags one server takes alone refused with --ports, a port given twice or no port refused, and
// --explain explaining each port's values.
//
// ge:summary Test: many servers from one process, --ports and servers/<port>.cfg
// ge:keywords test ports many-servers one-process port-cfg servers-folder host_main gesample
// ge:skill net testing
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "net/discovery.hpp"
#include "server/process.hpp"
#include "server/sample.hpp"
#include "server/spawn.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gs = ge::server;

namespace {

fs::path fresh(const std::string& name) {
  const fs::path p = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p);
  return p;
}

void write(const fs::path& file, const std::string& text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

std::string read(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The sample game's dedicated server, built beside the tests' folder; "" when this build has none.
std::string sample_server() {
  const fs::path dir = fs::path(gs::self_dir(nullptr)).parent_path();
  const std::string p = gs::program_path(dir.string(), "gesample");
  return fs::exists(p) ? p : std::string();
}

// The folder with a base game: its server.cfg and a file for each of two ports.
fs::path game_folder(const std::string& name) {
  const fs::path root = fresh(name);
  write(root / "base" / "server.cfg", "sv_hostname \"Shared\"\nsv_maxclients 8\n");
  write(root / "base" / "servers" / "27661.cfg", "sv_hostname \"Port One\"\n");
  write(root / "base" / "servers" / "27662.cfg", "sv_hostname \"Port Two\"\nsv_maxclients 4\n");
  return root;
}

// `args` run on the sample server to its end: its exit code, and its output in `out`.
int run(const std::string& program, const fs::path& root, std::vector<std::string> args,
        std::string& out) {
  args.insert(args.begin(), {program, "--root=" + root.string()});
  const fs::path log = root / "run.log";
  std::error_code ec;
  fs::remove(log, ec);
  int code = -1;
  std::string error;
  CHECK_MSG(gs::run_wait(args, log.string(), code, error), error);
  out = read(log);
  return code;
}

}  // namespace

TEST(server_ports_two_servers_from_one_process_each_with_its_own_cfg) {
  const std::string program = sample_server();
  if (program.empty()) {
    std::printf("skipped: no gesample beside the tests (make build makes it)\n");
    return;
  }
  const fs::path root = game_folder("ge_server_ports_run");
  const fs::path commands = root / "console.txt";
  write(commands, "");
  const fs::path log = root / "host.log";
  long pid = 0;
  std::string error;
  CHECK_MSG(gs::spawn_detached({program, "--root=" + root.string(), "--ports=27661,27662",
                                "--commands=" + commands.string(), "--status=0"},
                               "", log.string(), pid, error),
            error);
  const uint32_t protocol = gs::sample_game().protocol;
  ge::net::Advert one, two;
  CHECK_MSG(gs::server_answers(27661, protocol, 20000, &one), "no answer on 27661: " + read(log));
  CHECK_MSG(gs::server_answers(27662, protocol, 20000, &two), "no answer on 27662: " + read(log));
  CHECK_MSG(std::string(one.name) == "Port One", one.name);
  CHECK_MSG(std::string(two.name) == "Port Two", two.name);
  CHECK(one.max_players == 8);  // the shared server.cfg's
  CHECK(two.max_players == 4);  // its own file's over it
  // One server ended by a tagged line; the other plays on.
  write(commands, "@27662 quit\n");
  bool ended = false;
  for (int i = 0; i < 40 && !ended; i++) ended = !gs::server_answers(27662, protocol, 250);
  CHECK_MSG(ended, "27662 still answers after @27662 quit: " + read(log));
  CHECK(gs::process_alive(pid));
  CHECK(gs::server_answers(27661, protocol, 2000, &one));
  // The rest by @all.
  write(commands, "@27662 quit\n@all quit\n");
  for (int i = 0; i < 100 && gs::process_alive(pid); i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK_MSG(!gs::process_alive(pid), "the process did not end after @all quit: " + read(log));
  const std::string text = read(log);
  CHECK_MSG(text.find("2 servers in this process, on ports 27661, 27662") != std::string::npos,
            text);
  CHECK_MSG(text.find("[27661] ") != std::string::npos, text);
  CHECK_MSG(text.find("[27662] ended (0)") != std::string::npos, text);
  CHECK_MSG(text.find("[27661] ended (0)") != std::string::npos, text);
  if (gs::process_alive(pid)) gs::process_stop(pid, 1000, error);
  ge::test::clear_dir(root);
}

// `mod` to one the match cannot start under (its server.cfg asks for more bots than seats): the
// server says so and plays on under the mods it had, rather than end.
TEST(server_a_mod_that_does_not_start_leaves_the_server_up_on_the_mods_before) {
  const std::string program = sample_server();
  if (program.empty()) {
    std::printf("skipped: no gesample beside the tests (make build makes it)\n");
    return;
  }
  const fs::path root = game_folder("ge_server_mod_back");
  write(root / "good" / "server.cfg", "sv_maxclients 6\n");
  write(root / "broken" / "server.cfg", "sv_maxclients 2\nset sv_bots 5\n");
  const fs::path commands = root / "console.txt", log = root / "host.log";
  write(commands, "");
  long pid = 0;
  std::string error;
  CHECK_MSG(gs::spawn_detached({program, "--root=" + root.string(), "--port=27663", "--mod=good",
                                "--commands=" + commands.string(), "--status=0"},
                               "", log.string(), pid, error),
            error);
  const uint32_t protocol = gs::sample_game().protocol;
  ge::net::Advert a;
  CHECK_MSG(gs::server_answers(27663, protocol, 20000, &a), "no answer: " + read(log));
  CHECK(a.max_players == 6);
  write(commands, "mod broken\n");
  bool told = false;
  for (int i = 0; i < 100 && !told; i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    told = read(log).find("mod: broken did not start: ") != std::string::npos;
  }
  CHECK_MSG(told, read(log));
  CHECK_MSG(gs::server_answers(27663, protocol, 5000, &a), "the server is gone: " + read(log));
  CHECK_MSG(a.max_players == 6, std::to_string(a.max_players));
  CHECK_MSG(read(log).find("mod: good (read ") != std::string::npos, read(log));
  write(commands, "mod broken\nquit\n");
  for (int i = 0; i < 100 && gs::process_alive(pid); i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  if (gs::process_alive(pid)) gs::process_stop(pid, 1000, error);
  ge::test::clear_dir(root);
}

TEST(server_ports_refusals_and_explain) {
  const std::string program = sample_server();
  if (program.empty()) {
    std::printf("skipped: no gesample beside the tests (make build makes it)\n");
    return;
  }
  const fs::path root = game_folder("ge_server_ports_refusals");
  std::string out;
  CHECK(run(program, root, {"--ports=27661", "--port=27000"}, out) == 1);
  CHECK_MSG(out.find("--ports cannot go with --port") != std::string::npos, out);
  CHECK(run(program, root, {"--ports=27661", "--record=x.ged"}, out) == 1);
  CHECK_MSG(out.find("servers/<port>.cfg") != std::string::npos, out);
  CHECK(run(program, root, {"--ports=27661,27660-27662"}, out) == 1);
  CHECK_MSG(out.find("port 27661 is given twice") != std::string::npos, out);
  CHECK(run(program, root, {"--ports=dm4"}, out) == 1);
  CHECK_MSG(out.find("'dm4' is not a port") != std::string::npos, out);
  CHECK(run(program, root, {"--ports="}, out) == 1);
  // --explain: each port's values in turn, tagged, with the file that set them.
  CHECK(run(program, root, {"--ports=27661-27662", "--explain=sv_hostname"}, out) == 0);
  CHECK_MSG(out.find("[27661] sv_hostname") != std::string::npos &&
                out.find("base/servers/27661.cfg:1") != std::string::npos,
            out);
  CHECK_MSG(out.find("[27662] read: base/server.cfg base/servers/27662.cfg") != std::string::npos,
            out);
  ge::test::clear_dir(root);
}
