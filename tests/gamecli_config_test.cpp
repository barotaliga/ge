// The game CLI's config commands: the files listed in the order the game reads them, the value
// the start ends up with traced to its line, a config tried without a write, keys and aliases
// changed in one line of a file whose every other byte stays, backups put back, a write refused
// while the game runs, and the answer taken from the game's own report when it gives one.
//
// ge:summary Tests the game CLI's configs: list, show, try, trace, search, bind, backups, running
// ge:keywords test gamecli config-try config-show settings-trace settings-search config-bind
// ge:keywords config-alias config-restore while-running report_words
// ge:skill agent-interface testing
#include <filesystem>
#include <fstream>
#include <sstream>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "console/catalog.hpp"
#include "console/report.hpp"
#include "core/running_mark.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
using namespace ge::console;
namespace gc = ge::gamecli;

namespace {

fs::path g_root;

void game_cvars(Console& c) {
  Cvars& v = c.cvars();
  v.add({.name = "fov",
         .fallback = "90",
         .flags = kArchive,
         .help = "How wide you see, in degrees: your field of view.",
         .kind = CvarKind::number,
         .min = 10,
         .max = 170});
  v.add({.name = "r_bloom",
         .fallback = "1",
         .flags = kArchive,
         .help = "Glow round bright lights.",
         .kind = CvarKind::boolean});
  v.add({.name = "r_bloom_size",
         .fallback = "3",
         .flags = kArchive,
         .help = "How far the glow goes.",
         .kind = CvarKind::number});
}

bool locate(const gc::Ctx&, gc::Places& out, std::string&) {
  out.install = g_root.string();
  out.settings = (g_root / "settings").string();
  out.configs = {(g_root / "settings").string()};
  out.logs = (g_root / "logs").string();
  out.state = (g_root / "state").string();
  out.running = (g_root / "running.lock").string();
  return true;
}

gc::Spec toy() {
  gc::Spec s;
  s.game = "toy";
  s.title = "Toy";
  s.cli = "toycli";
  s.locate = locate;
  s.add_cvars = game_cvars;
  return s;
}

void write(const std::string& name, const std::string& text) {
  const fs::path p = g_root / "settings" / name;
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}
std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}
std::string config() { return slurp(g_root / "settings/config.cfg"); }

constexpr const char* kConfig =
    "// my settings, do not lose\n"
    "fov \"100\"   // wide\n"
    "bind f5 \"say hi\"\n"
    "some_mod_thing 3\n";

void fresh() {
  g_root = fs::temp_directory_path() / "ge_gamecli_config";
  ge::test::clear_dir(g_root);
  write("config.cfg", kConfig);
}

std::string g_out;
int run(const std::vector<std::string>& args) { return gc::run(toy(), args, g_out, "."); }
bool said(const std::string& part) { return g_out.find(part) != std::string::npos; }

}  // namespace

TEST(a_value_is_traced_to_the_line_that_decides_it) {
  fresh();
  write("autoexec.cfg", "r_bloom 0\nfov 110\n");
  CHECK(run({"settings", "trace", "fov"}) == 0);
  CHECK_MSG(said("config.cfg line 2") && said("> ") && said("autoexec.cfg line 2"), g_out);
  CHECK(run({"settings", "trace", "fov", "--args=+set fov 120"}) == 0);
  CHECK_MSG(said("the command line"), g_out);
  CHECK(run({"settings", "trace", "r_bloom_size"}) == 0);
  CHECK_MSG(said("no effect") && said("r_bloom"), g_out);
  CHECK(run({"settings", "trace", "nosuch"}) == 1);
  CHECK(run({"config", "show"}) == 0);
  CHECK_MSG(said("fov \"110\"") && said("say hi") && !said("r_bloom_size"), g_out);
  CHECK(run({"config", "list"}) == 0);
  CHECK_MSG(g_out.find("config.cfg") < g_out.find("autoexec.cfg"), g_out);
  CHECK(config() == kConfig);
}

TEST(a_config_is_tried_without_a_write) {
  fresh();
  write("duel.cfg", "fov 500\nfov 120\nr_bloom 0\nr_bloom_size 5\nbind f5 \"say gg\"\n");
  CHECK(run({"config", "try", "duel"}) == 0);
  CHECK_MSG(said("fov \"100\" -> \"120\""), g_out);
  CHECK_MSG(said("without effect") && said("r_bloom_size"), g_out);
  CHECK_MSG(said("say hi -> say gg"), g_out);
  CHECK(config() == kConfig);
  write("wide.cfg", "fov 500\n");
  CHECK(run({"config", "try", "wide"}) == 0);
  CHECK_MSG(said("so it is 170"), g_out);
  CHECK(run({"settings", "trace", "fov", "--with=duel"}) == 0);
  CHECK_MSG(said("duel.cfg line"), g_out);
  CHECK(run({"config", "try", "nosuch"}) == 1);
  CHECK(run({"config", "list"}) == 0);
  CHECK_MSG(said("duel"), g_out);
}

TEST(a_change_touches_one_line_and_is_put_back) {
  fresh();
  CHECK(run({"config", "bind", "F5", "say bye"}) == 0);
  CHECK(run({"config", "alias", "zoom", "fov 30"}) == 0);
  CHECK(run({"settings", "set", "fov", "110"}) == 0);
  CHECK_MSG(config() ==
                "// my settings, do not lose\n"
                "fov \"110\"   // wide\n"
                "bind f5 \"say bye\"\n"
                "some_mod_thing 3\n"
                "alias zoom \"fov 30\"\n",
            config());
  CHECK(run({"config", "bind", "f5"}) == 0);
  CHECK_MSG(said("say bye"), g_out);
  CHECK(run({"config", "bind", "f5", ""}) == 0);
  CHECK_MSG(config().find("unbind f5\n") != std::string::npos, config());
  CHECK(run({"config", "bind", "f5", "--remove"}) == 0);
  CHECK_MSG(config().find("f5") == std::string::npos, config());
  CHECK(run({"config", "alias", "fov", "quit"}) == 1);  // a setting's name
  CHECK(run({"config", "bind", "nokey", "x"}) == 2);
  // The oldest of them is the config as it began.
  CHECK(run({"config", "backups"}) == 0);
  std::istringstream lines(g_out);
  std::string id;
  for (std::string l; std::getline(lines, l) && l.find("config.cfg") != std::string::npos;)
    id = l.substr(0, l.find(' '));
  CHECK_MSG(run({"config", "restore", id}) == 0, g_out);
  CHECK_MSG(config() == kConfig, config());
}

TEST(a_named_config_is_written_beside_the_active_one) {
  fresh();
  CHECK(run({"settings", "set", "fov", "120", "--file=duel"}) == 0);
  CHECK(run({"config", "bind", "f6", "+zoom", "--file=duel"}) == 0);
  CHECK_MSG(slurp(g_root / "settings/duel.cfg") == "fov \"120\"\nbind f6 \"+zoom\"\n",
            slurp(g_root / "settings/duel.cfg"));
  CHECK(config() == kConfig);
  CHECK(run({"settings", "set", "fov", "120", "--file=../out"}) == 2);
}

TEST(a_config_the_game_writes_is_left_while_it_runs) {
  fresh();
  const ge::core::RunningMark mark(g_root / "running.lock");
  CHECK(run({"settings", "set", "fov", "110"}) == 1);
  CHECK_MSG(said("Toy is running") && said("type `fov 110`"), g_out);
  CHECK(run({"config", "bind", "f5", "say x"}) == 1);
  CHECK(config() == kConfig);
  CHECK(run({"settings", "set", "fov", "110", "--file=duel"}) == 0);
  CHECK(run({"settings", "set", "fov", "110", "--while-running"}) == 0);
  CHECK(config() != kConfig);
}

TEST(a_setting_is_found_by_what_it_does) {
  fresh();
  CHECK(run({"settings", "search", "field", "of", "view"}) == 0);
  CHECK_MSG(g_out.starts_with("fov"), g_out);
  CHECK(run({"settings", "search", "glow"}) == 0);
  CHECK_MSG(said("2 settings"), g_out);
  CHECK(run({"settings", "search", "zzz"}) == 0);
  CHECK_MSG(said("0 settings"), g_out);
}

TEST(the_game_writes_its_own_configs) {
  fresh();
  CHECK(run({"config", "save", "duel"}) == 1);  // no program to ask
  write("duel.cfg", "fov 120\n");
  CHECK(run({"config", "use", "duel"}) == 1);
  CHECK(run({"config", "save", "../x"}) == 2);
  CHECK(run({"config", "save", "config"}) == 2);
  CHECK(config() == kConfig);
}

#ifndef _WIN32
// A program that answers as the game's window does: its reports written beforehand, copied to
// where the ask names them; a cfg_save makes the file.
TEST(the_answer_is_the_games_own) {
  fresh();
  Console c;
  game_cvars(c);
  c.set_sink([](std::string_view) {});
  c.execute("fov 77", Source::code);
  write("../report.json", report_json(make_report(c)));
  c.cvars().add({.name = "r_quality", .fallback = "5", .help = "How good the picture is."});
  write("../catalog.txt", catalog_text(c.cvars()));
  const fs::path program = g_root / "toygame";
  std::ofstream(program) << "#!/bin/sh\n"
                            "grep '^cfg_report' \"$2\" | cut -d'\"' -f2 | while read -r f; do cp \""
                         << (g_root / "report.json").string()
                         << "\" \"$f\"; done\n"
                            "grep -q '^cfg_save \"duel\"' \"$2\" && echo 'fov 77' > \""
                         << (g_root / "settings/duel.cfg").string() << "\"\ncp \""
                         << (g_root / "catalog.txt").string() << "\" \""
                         << (g_root / "settings" / kCatalogFile).string() << "\"\n";
  fs::permissions(program, fs::perms::owner_all);
  gc::Spec s = toy();
  s.window = "toygame";
  s.report_words = [](const gc::Ctx&, const std::string& ask, std::vector<std::string>& words) {
    words.insert(words.end(), {"-report", ask});
  };
  const auto ask = [&](const std::vector<std::string>& args) {
    return gc::run(s, args, g_out, g_root.string());
  };
  // A setting only the game knows, before the game was ever started.
  CHECK(ask({"settings", "search", "picture"}) == 0);
  CHECK_MSG(g_out.starts_with("r_quality"), g_out);
  CHECK_MSG(ask({"settings", "trace", "fov"}) == 0, g_out);
  CHECK_MSG(said("77") && !said("worked out"), g_out);
  CHECK_MSG(ask({"config", "save", "duel"}) == 0, g_out);
  CHECK(ask({"config", "save", "duel"}) == 1);  // there already
  CHECK(said("--force"));
  std::ofstream(program) << "#!/bin/sh\necho broken\n";
  CHECK(ask({"settings", "trace", "fov"}) == 1);
  CHECK_MSG(said("settings-report.log"), g_out);
  for (const auto& e : fs::directory_iterator(g_root / "state"))
    CHECK_MSG(!e.path().filename().string().starts_with("ask-"), e.path().string());
}
#endif
