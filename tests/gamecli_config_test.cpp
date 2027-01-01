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

// Before the game has said its settings, a name it may well have is not called wrong.
TEST(a_setting_nobody_has_told_of_is_not_called_wrong) {
  fresh();
  for (const char* command : {"get", "trace"}) {
    CHECK(run({"settings", command, "cl_bob"}) == 1);
    CHECK_MSG(said("'cl_bob' cannot be looked up") && said("start Toy once"), g_out);
    CHECK_MSG(!said("no setting is called") && !said("the nearest"), g_out);
  }
  gc::Spec s = toy();
  s.window = "toygame";
  s.report_words = [](const gc::Ctx&, const std::string&, std::vector<std::string>&) {};
  CHECK(gc::run(s, {"settings", "get", "cl_bob"}, g_out, ".") == 1);
  CHECK_MSG(said("pass --bin=<the folder holding toygame>"), g_out);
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

TEST(what_the_game_looked_for_in_vain_is_listed) {
  fresh();
  CHECK(run({"config", "list"}) == 0);
  const size_t vain = g_out.find("but not there");
  CHECK_MSG(vain != std::string::npos && g_out.find("default.cfg", vain) != std::string::npos,
            g_out);
}

TEST(a_command_is_no_unknown_word) {
  fresh();
  CHECK(run({"settings", "trace", "writemanual", "fov"}) == 0);
  CHECK_MSG(said("writemanual is a command") && said("no config runs it") && said("fov: "), g_out);
  write("duel.cfg", "fov 100\nr_bloom 0\nhelp\n");
  CHECK(run({"config", "try", "duel"}) == 0);
  CHECK_MSG(said("Commands it runs:\n  help  (duel.cfg line 3)"), g_out);
  CHECK(run({"settings", "trace", "help", "--with=duel"}) == 0);
  CHECK_MSG(said("duel.cfg line 3") && !said("no config runs it"), g_out);
}

TEST(what_is_so_already_is_not_asked_in_vain) {
  fresh();
  write("config.cfg", "r_bloom 0\nr_bloom_size 5\n");
  write("duel.cfg", "r_bloom_size 5.0\n");
  CHECK(run({"config", "try", "duel"}) == 0);
  CHECK_MSG(said("nothing would change") && !said("without effect"), g_out);
}

TEST(a_config_that_saves_is_tried_without_a_write) {
  fresh();
  write("duel.cfg", "fov 120\ncfg_save\ncfg_save other\ncfg_reset\n");
  CHECK(run({"config", "try", "duel"}) == 0);
  CHECK(config() == kConfig);
  CHECK(!fs::exists(g_root / "settings/other.cfg"));
}

TEST(a_new_config_is_undone) {
  fresh();
  CHECK(run({"settings", "set", "fov", "120", "--file=duel"}) == 0);
  CHECK(run({"config", "backups"}) == 0);
  CHECK_MSG(said("duel.cfg  (not there yet)"), g_out);
  const std::string id = g_out.substr(0, g_out.find(' '));
  CHECK_MSG(run({"config", "restore", id}) == 0, g_out);
  CHECK_MSG(said("is gone again") && !fs::exists(g_root / "settings/duel.cfg"), g_out);
  // ... and that is undone too.
  CHECK(run({"config", "backups"}) == 0);
  CHECK(run({"config", "restore", g_out.substr(0, g_out.find(' '))}) == 0);
  CHECK(slurp(g_root / "settings/duel.cfg") == "fov \"120\"\n");
}

TEST(a_name_with_a_dot_finds_its_config) {
  fresh();
  write("config.id1.cfg", "fov 95\n");
  CHECK(run({"settings", "set", "fov", "96", "--file=config.id1"}) == 0);
  CHECK(slurp(g_root / "settings/config.id1.cfg") == "fov \"96\"\n");
  CHECK(!fs::exists(g_root / "settings/config.id1"));
  CHECK_MSG(run({"config", "try", "config.id1"}) == 0 && said("\"96\""), g_out);
  CHECK(run({"config", "bind", "f6", "+zoom", "--file=duel.v2"}) == 0);
  CHECK(fs::exists(g_root / "settings/duel.v2.cfg"));
}

TEST(a_key_is_bound_for_one_game) {
  fresh();
  CHECK(run({"config", "bind", "f6", "+zoom", "--one-game"}) == 2);
  gc::Spec s = toy();
  s.add_game_layer = [](const gc::Ctx&, Console& c) { c.cvars().set_scope("q1"); };
  const auto as_q1 = [&](const std::vector<std::string>& args) {
    return gc::run(s, args, g_out, ".");
  };
  CHECK(as_q1({"config", "bind", "f6", "+zoom", "--one-game"}) == 0);
  CHECK_MSG(said("for q1 only") && said("config.q1.cfg"), g_out);
  CHECK(as_q1({"config", "alias", "zoom", "fov 30", "--one-game", "--file=duel"}) == 0);
  CHECK(slurp(g_root / "settings/duel.q1.cfg") == "alias zoom \"fov 30\"\n");
  CHECK(config() == kConfig);
  CHECK(as_q1({"config", "bind", "f6"}) == 0);
  CHECK_MSG(said("+zoom"), g_out);
  CHECK(as_q1({"settings", "set", "fov", "95", "--file=duel"}) == 0);
  CHECK_MSG(said("every game that loads this config"), g_out);
  CHECK(as_q1({"settings", "set", "fov", "95", "--one-game"}) == 0);
  CHECK_MSG(said("fov for q1 only") && said("q1:fov \"95\""), g_out);
}

TEST(a_key_for_one_game_goes_where_that_game_reads_it) {
  fresh();
  gc::Spec s = toy();
  s.add_game_layer = [](const gc::Ctx&, Console& c) { c.cvars().set_scope("q1"); };
  // The games' shared config is in another folder than this game's own, which is not there yet.
  s.locate = [](const gc::Ctx& ctx, gc::Places& out, std::string& error) {
    if (!locate(ctx, out, error)) return false;
    out.series = (g_root / "settings/config.cfg").string();
    out.settings = (g_root / "q1/settings").string();
    return true;
  };
  CHECK(gc::run(s, {"config", "bind", "f6", "+zoom", "--one-game"}, g_out, ".") == 0);
  CHECK_MSG(fs::exists(g_root / "q1/settings/config.q1.cfg"), g_out);
  CHECK(gc::run(s, {"config", "bind", "f6"}, g_out, ".") == 0);
  CHECK_MSG(said("f6 runs: +zoom"), g_out);
  CHECK(gc::run(s, {"config", "alias", "zoom", "fov 30", "--one-game"}, g_out, ".") == 0);
  CHECK(slurp(g_root / "q1/settings/config.q1.cfg").find("alias zoom") != std::string::npos);
}

TEST(lines_for_another_game_are_told_apart) {
  fresh();
  gc::Spec s = toy();
  s.add_game_layer = [](const gc::Ctx&, Console& c) {
    c.cvars().set_scope("q1");
    c.cvars().know_scope("q1", "q1");
    c.cvars().know_scope("q2", "q2");
    c.cvars().know_scope("q3", "q3");
  };
  const std::string cfg = "fov 90\nscope q1 { fov 80 }\nscope q2 q3 { r_bloom_size 9 }\n";
  write("duel.cfg", cfg);
  CHECK(gc::run(s, {"config", "try", "duel"}, g_out, ".") == 0);
  CHECK_MSG(said("-> \"80\"") && !said("without effect"), g_out);
  CHECK(gc::run(s, {"settings", "set", "fov", "100", "--file=duel"}, g_out, ".") == 0);
  CHECK_MSG(said("taken out, as it would win for that game: line 2, q1:fov \"80\""), g_out);
  CHECK_MSG(slurp(g_root / "settings/duel.cfg").find("80") == std::string::npos, g_out);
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
                            "grep -q '^cfg_save \"duel.cfg\"' \"$2\" && echo 'fov 77' > \""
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
  // ... and a command, by its name, kept for the next search.
  CHECK(ask({"settings", "search", "writemanual"}) == 0);
  CHECK_MSG(g_out.starts_with("writemanual  (command)") && said("1 command"), g_out);
  CHECK(fs::exists(g_root / "state/commands-toy.json"));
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
