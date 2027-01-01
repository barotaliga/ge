// The game CLI's services (engine/cli/game/service.cpp, service_plan.cpp): the file and commands
// each system gets, read on any machine; what is refused before anything is written (a password, a
// program that is not the game's, a name, root); a dry run that writes nothing; a service's record
// listed, shown and removed. No test adds a service to the machine it runs on.
//
// ge:summary Tests the game CLI's services: each system's file, refusals, dry run, list, remove
// ge:keywords test gamecli service service_plan systemd launchd task-scheduler secret dry-run
// ge:skill agent-interface testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/commands.hpp"
#include "cli/game/gamecli.hpp"
#include "cli/game/service_plan.hpp"
#include "server/process.hpp"
#include "server/sample.hpp"
#include "server/spawn.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gs = ge::server;
using gc::ServiceOs;

namespace {

fs::path fresh(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p / "home", ec);
  const std::string home = (p / "home").string();
#ifdef _WIN32
  _putenv_s("USERPROFILE", home.c_str());
  _putenv_s("APPDATA", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_DATA_HOME", home.c_str(), 1);
  setenv("XDG_CONFIG_HOME", (home + "/.config").c_str(), 1);
#endif
  return p;
}

int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  gc::Spec spec;
  spec.game = "my_game";
  spec.title = "My Game";
  spec.cli = "mycli";
  spec.window = "mygame";
  spec.server = "gesample";
  spec.server_game = &gs::sample_game();
  spec.flags = {{"basedir", "<dir>", "where the game's files are"}};
  spec.locate = [](const gc::Ctx& ctx, gc::Places& p, std::string&) {
    p.install = ctx.has("basedir") ? ctx.flag("basedir") : "chosen";
    return true;
  };
  args.insert(args.begin(),
              {"--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()});
  return gc::run(spec, args, out, (root / "bin").string());
}

bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

gc::ServiceAsk asked() {
  gc::ServiceAsk a;
  a.cli = "mycli";
  a.title = "My Game";
  a.name = "friday";
  a.argv = {"/opt/my game/gesample", "--port=27500", "--name=100% \"fun\" $HOME & <more>"};
  a.folder = "/home/ann/state/services/friday";
  a.log = "/home/ann/logs/friday.log";
  a.home = "/home/ann";
  a.config = "/home/ann/.config";
  a.user = "ann";
  a.uid = 501;
  a.state = "/home/ann/state";
  a.cli_path = "C:\\My Game\\mycli.exe";
  a.logs = "/home/ann/logs";
  return a;
}

std::string line(const std::vector<std::string>& words) {
  std::string s;
  for (const std::string& w : words) s += (s.empty() ? "" : " ") + w;
  return s;
}

}  // namespace

TEST(a_systemd_unit_runs_the_program_as_written_and_again_when_it_fails) {
  gc::ServiceAsk a = asked();
  gc::ServicePlan p = gc::service_plan(a, ServiceOs::systemd);
  CHECK(p.file == "/home/ann/.config/systemd/user/mycli-friday.service");
  CHECK(p.staged.empty());
  // `%`, `"` and `$` reach the program as typed.
  CHECK_MSG(has(p.text,
                "ExecStart=\"/opt/my game/gesample\" --port=27500 "
                "\"--name=100%% \\\"fun\\\" $$HOME & <more>\"\n"),
            p.text);
  CHECK(has(p.text, "\nRestart=on-failure\n"));
  CHECK(has(p.text, "\nStandardOutput=append:/home/ann/logs/friday.log\n"));
  CHECK(has(p.text, "\nWantedBy=default.target\n"));
  CHECK(!has(p.text, "User="));
  CHECK(line(p.add.back()) == "systemctl --user enable --now mycli-friday.service");
  CHECK(line(p.remove[0]) == "systemctl --user disable --now mycli-friday.service");
  CHECK(gc::service_pid("MainPID=4242\n", ServiceOs::systemd) == 4242);
  CHECK(gc::service_pid("MainPID=0\n", ServiceOs::systemd) == 0);

  // The machine's: still as the user, and every command an administrator's.
  a.system = true;
  p = gc::service_plan(a, ServiceOs::systemd);
  CHECK(has(p.text, "\nUser=ann\n"));
  CHECK(has(p.text, "\nWantedBy=multi-user.target\n"));
  CHECK(p.staged == "/home/ann/state/mycli-friday.service");
  for (const auto* list : {&p.add, &p.start, &p.stop, &p.restart, &p.remove, &p.removed})
    for (const std::vector<std::string>& c : *list) CHECK_MSG(c[0] == "sudo", line(c));
  CHECK(line(p.remove[1]) == "sudo rm /etc/systemd/system/mycli-friday.service");
}

TEST(a_launch_agent_keeps_time_and_runs_again_when_it_fails) {
  gc::ServiceAsk a = asked();
  gc::ServicePlan p = gc::service_plan(a, ServiceOs::launchd);
  CHECK(p.file == "/home/ann/Library/LaunchAgents/mycli-friday.plist");
  CHECK_MSG(has(p.text, "<string>--name=100% &quot;fun&quot; $HOME &amp; &lt;more&gt;</string>"),
            p.text);
  CHECK(has(p.text, "<key>SuccessfulExit</key>\n    <false/>"));
  CHECK(has(p.text, "<key>ProcessType</key>\n  <string>Interactive</string>"));
  CHECK(!has(p.text, "UserName"));
  CHECK(line(p.add[0]) == "launchctl bootstrap gui/501 " + p.file);
  CHECK(line(p.remove[0]) == "launchctl bootout gui/501/mycli-friday");
  CHECK(gc::service_pid("gui/501/x = {\n\tstate = running\n\tpid = 77\n", ServiceOs::launchd) ==
        77);
  CHECK(gc::service_pid("gui/501/x = {\n\tstate = not running\n", ServiceOs::launchd) == 0);
  a.system = true;
  p = gc::service_plan(a, ServiceOs::launchd);
  CHECK(has(p.text, "<key>UserName</key>\n  <string>ann</string>"));
  CHECK(p.file == "/Library/LaunchDaemons/mycli-friday.plist");
  CHECK(line(p.add[1]) == "sudo launchctl bootstrap system " + p.file);
}

TEST(a_windows_task_runs_the_cli_that_keeps_the_program) {
  gc::ServiceAsk a = asked();
  a.user = "PC\\ann";
  a.state = "C:\\Users\\ann\\my state";
  a.logs = "C:\\logs";
  gc::ServicePlan p = gc::service_plan(a, ServiceOs::tasks);
  CHECK(p.file.empty() && p.utf16);
  CHECK(p.staged == "C:\\Users\\ann\\my state\\mycli-friday.xml");
  CHECK_MSG(has(p.text,
                "<Arguments>--headless &quot;C:\\My Game\\mycli.exe&quot; service run "
                "friday &quot;--state=C:\\Users\\ann\\my state&quot; --logs=C:\\logs"
                "</Arguments>"),
            p.text);
  CHECK(has(p.text, "<LogonTrigger>") && has(p.text, "<ExecutionTimeLimit>PT0S<"));
  CHECK(has(p.text, "<RunLevel>LeastPrivilege</RunLevel>"));
  a.system = true;
  p = gc::service_plan(a, ServiceOs::tasks);
  CHECK(has(p.text, "<BootTrigger>") && has(p.text, "<LogonType>S4U</LogonType>"));
  CHECK(gc::utf16_file("a\xc3\xa5\xf0\x9f\x98\x80") == std::string("\xff\xfe"
                                                                   "a\0\xe5\0\x3d\xd8\x00\xde",
                                                                   10));
}

TEST(a_word_that_sets_a_secret_is_found) {
  const auto secret = [](const std::vector<std::string>& w) { return gc::secret_word(w); };
  CHECK(secret({"--port=1", "--password=x"}) == "--password");
  CHECK(secret({"--server-password=x"}) == "--server-password");
  CHECK(secret({"+set", "rcon_password", "x"}) == "rcon_password");
  CHECK(secret({"+rcon_password", "x"}) == "rcon_password");
  CHECK(secret({"+seta sv_hostname a; rcon_password x"}) == "rcon_password");
  CHECK(secret({"--master=http://ann:pw@example.org/"}) == "the address");
  CHECK(secret({"--name=no password needed", "+set", "sv_passwordrate", "3/10"}).empty());
  CHECK(secret({"+set", "sv_motd", "ask for the password", "--cfg=hub.cfg"}).empty());
}

TEST(a_shown_word_is_quoted_only_where_a_shell_reads_it) {
  CHECK(gc::shown_words({"/tmp/RUNNER~1/a#b", "--log=c:/RUNNER~1/x"}) ==
        "/tmp/RUNNER~1/a#b --log=c:/RUNNER~1/x");
  CHECK(gc::shown_words({"~/x", "#x", "a=~/x", "a b"}) == "\"~/x\" \"#x\" \"a=~/x\" \"a b\"");
}

TEST(a_dry_run_shows_everything_and_writes_nothing) {
  const fs::path root = fresh("ge_gamecli_service_dry");
  std::string out;
  CHECK(run({"service", "add", "friday", "--dry-run", "--", "gesample", "--port=27655", "+set",
             "sv_hostname", "Friday"},
            out, root) == 0);
  for (const char* want : {"mycli-friday", "--port=27655", "--for=0", "--realtime",
                           "--commands=", "keeps running: ", "+set sv_hostname Friday",
                           "service-friday.txt", "friday.log"})
    CHECK_MSG(has(out, want), std::string(want) + " in " + out);
  CHECK(!fs::exists(root / "state") && !fs::exists(root / "logs"));
  CHECK(!fs::exists(root / "home" / ".config") && !fs::exists(root / "home" / "Library"));
  // The player's words win over what `host` would give; several servers have no one port.
  CHECK(run({"service", "add", "many", "--dry-run", "--", "gesample", "--ports=27655,27656",
             "--status=5"},
            out, root) == 0);
  CHECK_MSG(!has(out, "--port=") && !has(out, "--commands=") && !has(out, "--status=60"), out);
  // So does where the game's files are, said in the server's own words.
  CHECK(run({"service", "add", "own", "--dry-run", "--", "gesample", "+set", "basedir", "mine"},
            out, root) == 0);
  const std::string mine = fs::absolute("mine").string(), chosen = fs::absolute("chosen").string();
  CHECK_MSG(has(out, "mine") && has(out, mine) && !has(out, chosen), out);
  ge::test::clear_dir(root);
}

TEST(what_cannot_be_a_service_is_refused_before_anything_is_written) {
  const fs::path root = fresh("ge_gamecli_service_refused");
  std::string out;
  const auto refused = [&](std::vector<std::string> args, int code, const char* why) {
    args.insert(args.begin(), {"service", "add"});
    CHECK_MSG(run(args, out, root) == code && has(out, why), out);
  };
  refused({"friday"}, 2, "takes a name, then --");
  refused({"Friday Night", "--", "gesample"}, 2, "is no service's name");
  refused({"../x", "--", "gesample"}, 2, "is no service's name");
  refused({"friday", "--", "/bin/sh", "-c", "x"}, 2, "only the game's own programs");
  refused({"friday", "--", "mygame"}, 2, "not a program to keep running");
  refused({"friday", "--", "gesample", "--password=hunter2"}, 1, "--password would stand");
  CHECK(has(out, "mycli server set") && !has(out, "hunter2"));
  refused({"friday", "--", "gesample"}, 1, "is not there");
  CHECK(!fs::exists(root / "state"));
  ge::test::clear_dir(root);
}

// A record as `add` leaves it, its program not running: listed, shown, and all of it removed
// but the log and a folder with something in it. Nothing of the system's is touched: it has never
// heard of the service.
TEST(a_service_is_listed_shown_and_taken_out_whole) {
  const fs::path root = fresh("ge_gamecli_service_kept");
  const fs::path folder = root / "state" / "services" / "ge-test-gone";
  fs::create_directories(folder);
  fs::create_directories(root / "logs");
  std::ofstream(root / "logs" / "ge-test-gone.log") << "said\n";
  std::ofstream(root / "state" / "service-ge-test-gone.txt", std::ios::binary)
      << "name ge-test-gone\nword /opt/gesample\nword --name=My  place\nfolder " << folder.string()
      << "\nlog " << (root / "logs" / "ge-test-gone.log").string()
      << "\nfile nowhere\nport 27657\nsystem 0\nadded 5\n";
  gs::hosted_write((root / "state").string(),
                   {1, 27657, "dedicated", "x", 5, "gesample", "ge-test-gone"});
  std::string out;
  CHECK(run({"service", "list"}, out, root) == 0);
  CHECK_MSG(has(out, "ge-test-gone  stopped  gesample  port 27657"), out);
  CHECK(run({"service", "show", "ge-test-gone"}, out, root) == 0);
  CHECK_MSG(has(out, "\"--name=My  place\""), out);
  // `host` knows whose it is, and that it does not run: its record goes.
  CHECK(run({"host", "list"}, out, root) == 0);
  CHECK_MSG(has(out, "0 of 0 started servers"), out);
  CHECK(run({"service", "stop", "ge-test-gone"}, out, root) == 0);
  CHECK(has(out, "was not running"));
  CHECK(run({"service", "remove", "ge-test-gone"}, out, root) == 0);
  CHECK_MSG(has(out, "removed ge-test-gone"), out);
  CHECK(!fs::exists(root / "state" / "service-ge-test-gone.txt") && !fs::exists(folder));
  CHECK(fs::exists(root / "logs" / "ge-test-gone.log"));
  CHECK(run({"service", "remove", "ge-test-gone"}, out, root) == 1);
  CHECK(run({"service", "list"}, out, root) == 0);
  CHECK(has(out, "0 of 0 services"));
  ge::test::clear_dir(root);
}

// What the task on Windows runs, on any system: the program in its folder, its log kept, its
// process said while it runs, and an end of its own (exit code 0) left ended.
TEST(the_runner_keeps_the_log_and_ends_with_the_program) {
  const fs::path bin = fs::path(gs::self_dir(nullptr)).parent_path();
  const std::string program = gs::program_path(bin.string(), "gesample");
  if (!fs::exists(program)) return;
  const fs::path root = fresh("ge_gamecli_service_run");
  fs::create_directories(root / "state");
  fs::create_directories(root / "logs");
  const fs::path log = root / "logs" / "short.log";
  std::ofstream(root / "state" / "service-short.txt", std::ios::binary)
      << "name short\nword " << program << "\nword --offline\nword --for=1\nfolder "
      << root.string() << "\nlog " << log.string() << "\nfile x\nport 0\nsystem 0\nadded 5\n";
  std::string out;
  CHECK_MSG(run({"service", "run", "short"}, out, root) == 0, out);
  CHECK(has(out, "short ended"));
  CHECK(fs::file_size(log) > 0);
  CHECK(!fs::exists(root / "state" / "service-short.pid"));
  ge::test::clear_dir(root);
}
