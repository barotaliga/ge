// The game CLI's config get, set and remove on a file by its path: one value, many from a file or
// the standard input, a dry run, all or none, one backup that puts it back, passwords hidden in
// lists, and the same with no game there.
//
// ge:summary Tests the game CLI's config get, set and remove on any file by its path
// ge:keywords test gamecli config-get config-set config-remove dry-run many-values
// ge:skill agent-interface testing
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "console/console.hpp"
#include "core/running_mark.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace con = ge::console;
namespace gc = ge::gamecli;

namespace {

fs::path g_root;
bool g_game = true;  // whether the game is found

void game_cvars(con::Console& c) {
  c.cvars().add({.name = "timelimit",
                 .fallback = "0",
                 .flags = con::kArchive,
                 .kind = con::CvarKind::number,
                 .min = 0,
                 .max = 600});
  c.cvars().add({.name = "fov", .fallback = "90", .flags = con::kArchive});
  c.cvars().add_synonym("cl_fov", "fov");
  c.cvars().know_scope("q2", "baseq2");
  c.cvars().know_scope("qw", "qw");
  c.cvars().set_scope("baseq2");
}

bool locate(const gc::Ctx&, gc::Places& out, std::string& error) {
  out.state = (g_root / "state").string();
  error = "no game here";
  if (!g_game) return false;
  out.install = g_root.string();
  out.settings = (g_root / "settings").string();
  out.logs = (g_root / "logs").string();
  out.running = (g_root / "running.lock").string();
  return true;
}

constexpr const char* kFile =
    "// our server\r\n"
    "set timelimit 20 // minutes\r\n"
    "k_mode 1\r\n"
    "rcon_password \"abc\"\r\n"
    "timelimit 25\r\n"
    "bind x \"say hi\"";

fs::path file() { return g_root / "some dir" / "server.cfg"; }
std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}
void write(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}
void fresh() {
  g_game = true;
  g_root = fs::temp_directory_path() / "ge_gamecli_config_file";
  ge::test::clear_dir(g_root);
  write(file(), kFile);
}

std::string g_out;
int run(const std::vector<std::string>& args) {
  gc::Spec s;
  s.game = "toy";
  s.title = "Toy";
  s.cli = "toycli";
  s.locate = locate;
  s.add_cvars = game_cvars;
  return gc::run(s, args, g_out, ".");
}
bool said(const std::string& part) { return g_out.find(part) != std::string::npos; }
std::string path() { return "--path=" + file().string(); }
size_t backups() {
  CHECK(run({"config", "backups", "--json"}) == 0);
  size_t n = 0;
  for (size_t at = g_out.find("\"id\""); at != std::string::npos; at = g_out.find("\"id\"", at + 1))
    ++n;
  return n;
}

}  // namespace

TEST(a_files_own_values_are_read) {
  fresh();
  CHECK(run({"config", "get", path(), "timelimit", "bind x"}) == 0);
  CHECK_MSG(said("timelimit \"25\"  line 5; also line 2") && said("bind x \"say hi\"  line 6"),
            g_out);
  CHECK(run({"config", "get", path()}) == 0);
  CHECK_MSG(said("k_mode \"1\"  line 3") && said("rcon_password \"(set)\"") && !said("abc"), g_out);
  CHECK(run({"config", "get", path(), "rcon_password", "nosuch", "--json"}) == 1);
  CHECK_MSG(said("\"abc\"") && said("\"not_there\":[\"nosuch\"]"), g_out);
  CHECK(run({"config", "get", "--path=" + (g_root / "none.cfg").string()}) == 1);
  CHECK(run({"config", "get", "timelimit"}) == 2);
}

TEST(a_dry_run_says_both_values_and_writes_nothing) {
  fresh();
  const std::vector<std::string> ask = {"config",    "set", "--path",    file().string(),
                                        "timelimit", "10",  "fraglimit", "30",
                                        "k_mode",    "1"};
  std::vector<std::string> dry = ask;
  dry.emplace_back("--dry-run");
  CHECK(run(dry) == 0);
  CHECK_MSG(said("timelimit: \"25\" -> \"10\"  line 5; taken out: line 2"), g_out);
  CHECK_MSG(said("fraglimit: (not in the file) -> \"30\"  added at the end"), g_out);
  CHECK_MSG(said("k_mode: \"1\"  line 3, unchanged") && said("2 of 3 would change"), g_out);
  CHECK(slurp(file()) == kFile && backups() == 0);
  CHECK(run(ask) == 0);
  const std::string now = slurp(file());
  CHECK_MSG(now ==
                "// our server\r\nk_mode 1\r\nrcon_password \"abc\"\r\ntimelimit 10\r\n"
                "bind x \"say hi\"\r\nset fraglimit \"30\"",
            now);
  CHECK(backups() == 1);
  const size_t at = g_out.find("\"id\":\"") + 6;
  CHECK(run({"config", "restore", g_out.substr(at, g_out.find('"', at) - at)}) == 0);
  CHECK(slurp(file()) == kFile);
}

TEST(many_values_come_from_a_file_or_the_standard_input) {
  fresh();
  write(g_root / "values",
        "// duel\nset timelimit 10\nk_mode 2\nbind x \"say gg\"\nalias go \"a\"\n");
  CHECK(run({"config", "set", path(), "--from=" + (g_root / "values").string(), "k_mode", "3"}) ==
        0);
  const std::string now = slurp(file());
  CHECK_MSG(now.find("k_mode 3") != now.npos && now.find("timelimit 10") != now.npos &&
                now.find("bind x \"say gg\"\r\nalias go \"a\"") != now.npos,
            now);
  CHECK(backups() == 1);

  std::istringstream in("timelimit\nbind x\n// done\nalias go\nnosuch\n");
  std::streambuf* const was = std::cin.rdbuf(in.rdbuf());
  CHECK(run({"config", "remove", path(), "--from", "-"}) == 0);
  std::cin.rdbuf(was);
  CHECK_MSG(said("bind x: \"say gg\" removed, line 5") && said("nosuch: not in the file"), g_out);
  CHECK(slurp(file()) == "// our server\r\nk_mode 3\r\nrcon_password \"abc\"\r\n");
}

TEST(one_fault_and_nothing_is_written) {
  fresh();
  CHECK(run({"config", "set", path(), "k_mode", "2", "timelimit", "9999"}) == 2);
  CHECK_MSG(said("timelimit takes 0 to 600, not 9999"), g_out);
  CHECK(run({"config", "set", path(), "k_mode", "2", "timelimit", "soon"}) == 2);
  CHECK(run({"config", "set", path(), "k_mode"}) == 2);
  CHECK(run({"config", "set", path(), "k_mode", "a\"b"}) == 2);
  CHECK(run({"config", "set", path(), "exec", "a.cfg"}) == 1);
  write(g_root / "values", "k_mode 2\nquit\n");
  CHECK(run({"config", "set", path(), "--from=" + (g_root / "values").string()}) == 2);
  CHECK_MSG(said("line 2 of "), g_out);
  CHECK(slurp(file()) == kFile && backups() == 0);
  CHECK(run({"config", "set", path(), "timelimit", "9999", "--force"}) == 0);
  CHECK_MSG(slurp(file()).find("timelimit 9999") != std::string::npos, slurp(file()));
}

TEST(a_new_file_is_made_only_when_asked) {
  fresh();
  const std::string made = (g_root / "new" / "duel.cfg").string();
  CHECK(run({"config", "set", "--path=" + made, "fov", "100"}) == 1);
  CHECK_MSG(said("--create makes the file") && !fs::exists(made), g_out);
  CHECK(run({"config", "set", "--path=" + made, "--create", "--dry-run", "fov", "100"}) == 0);
  CHECK(!fs::exists(made));
  CHECK(run({"config", "set", "--path=" + made, "--create", "fov", "100", "cost", "5$"}) == 0);
  CHECK(slurp(made) == "fov \"100\"\nset cost \"5$$\"\n");
  CHECK(run({"config", "get", "--path=" + made, "cost"}) == 0);
  CHECK_MSG(said("cost \"5$\""), g_out);
  // The same setting by its other name is left, and said.
  write(made, "cl_fov 80\n");
  CHECK(run({"config", "set", "--path=" + made, "fov", "100"}) == 0);
  CHECK_MSG(said("line 1 sets it too, by its other name cl_fov"), g_out);
}

TEST(a_password_is_not_printed_by_a_change) {
  fresh();
  CHECK(run({"config", "set", path(), "rcon_password", "xyz"}) == 0);
  CHECK_MSG(said("rcon_password: \"(set)\" -> \"(set)\"  line 4") && !said("xyz") && !said("abc"),
            g_out);
}

TEST(a_file_is_changed_with_no_game_there) {
  fresh();
  g_game = false;
  CHECK(run({"config", "set", path(), "timelimit", "9999"}) == 0);
  CHECK_MSG(said("not checked: timelimit"), g_out);
  CHECK(slurp(file()) != kFile && backups() == 1);
  CHECK(run({"config", "get", path(), "timelimit"}) == 0);
}

TEST(the_config_a_running_game_saves_is_left) {
  fresh();
  const fs::path own = g_root / "settings" / "config.cfg";
  write(own, "fov 90\n");
  const ge::core::RunningMark mark(g_root / "running.lock");
  CHECK(run({"config", "set", "--path=" + own.string(), "fov", "100"}) == 1);
  CHECK_MSG(said("Toy is running") && slurp(own) == "fov 90\n", g_out);
  CHECK(run({"config", "set", "--path=" + own.string(), "fov", "100", "--dry-run"}) == 0);
  CHECK(run({"config", "set", path(), "fov", "100"}) == 0);
}

TEST(a_line_for_one_game_is_told_from_everybodys) {
  fresh();
  const std::string cfg =
      "timelimit 10\nscope baseq2 {\n  timelimit 20\n}\nscope q2 qw { fov 1 }\n";
  write(file(), cfg);
  CHECK(run({"config", "get", path(), "timelimit"}) == 0);
  CHECK_MSG(said("timelimit \"10\"  line 1") && !said("20"), g_out);
  CHECK(run({"config", "set", path(), "timelimit", "5", "--dry-run"}) == 0);
  CHECK_MSG(said("line 3 says it for baseq2 alone and is left"), g_out);
  // By any name of the game.
  CHECK(run({"config", "get", path(), "q2:timelimit"}) == 0);
  CHECK_MSG(said("\"20\"  line 3"), g_out);
  CHECK(run({"config", "get", path(), "qw:fov"}) == 0);
  CHECK_MSG(said("q2 qw: fov \"1\"  line 5"), g_out);
  CHECK(run({"config", "set", path(), "q2:timelimit", "9999"}) == 2);
  CHECK(run({"config", "set", path(), "--one-game", "timelimit", "30", "bind x", "go"}) == 0);
  CHECK_MSG(slurp(file()) ==
                "timelimit 10\nscope baseq2 {\n  timelimit 30\n}\n"
                "scope q2 qw { fov 1 }\nscope baseq2 { bind x \"go\" }\n",
            slurp(file()));
  CHECK(run({"config", "set", path(), "qw:fov", "2"}) == 0);
  CHECK_MSG(said("line 5 says it for several games and is left"), g_out);
  CHECK(slurp(file()).ends_with("\nqw:fov \"2\"\n"));
  CHECK(run({"config", "remove", path(), "timelimit"}) == 0);
  CHECK(slurp(file()).starts_with("scope baseq2 {\n  timelimit 30\n"));
}
