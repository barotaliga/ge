// What `secli` learns of Shooter's Edge's settings: the window's report of its own start (the ask's
// lines answered, the catalog beside it, the asker's own game words left out), the mark a running
// window holds, a server's settings with the defaults its rules start from, and the flags of the
// TV, the proxy and the forwarder held to the words those programs read.
//
// ge:summary Tests the settings report, the running mark, servers' defaults and the hops' flags
// ge:keywords test settings-report report_main running-mark told_server_game side_programs
// ge:keywords hops-flags told-commands
// ge:skill shooter console testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/catalog.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/report.hpp"
#include "core/running_mark.hpp"
#include "shooters_edge/cli/side_settings.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/settings_report.hpp"
#include "shooters_edge/net/hops_flags.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "temp_dir.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace con = ge::console;
namespace fs = std::filesystem;
namespace gs = ge::server;
namespace sn = shooters_edge::net;

fs::path fresh(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / "ge_settings_report_test" / name;
  ge::test::clear_dir(d);
  fs::create_directories(d);
  return fs::canonical(d);
}

std::string read(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// "": the game has no such rule.
std::string fallback_of(const gs::ServerGame& g, std::string_view name) {
  for (int i = 0; i < g.rule_count; i++)
    if (g.rules[i].name == name)
      return g.rules[i].fallback != nullptr ? g.rules[i].fallback : "(none)";
  return "";
}

}  // namespace

TEST(a_started_window_answers_the_ask_and_writes_its_catalog) {
  const fs::path dir = fresh("report");
  con::Console c(false);
  c.set_sink([](std::string_view) {});
  double fov = 90;
  c.cvars().bind({.name = "fov", .fallback = "90", .help = "How wide you see."}, &fov);
  c.set_files(
      [&](std::string_view name, std::string& text) {
        text = read(dir / name);
        return fs::is_regular_file(dir / name);
      },
      [&](std::string_view name, std::string_view text) {
        std::ofstream(dir / name, std::ios::binary) << text;
        return true;
      });
  c.append_file("config.cfg", (dir / "config.cfg").string(), "// mine\nfov 100\n");
  c.run();
  const fs::path ask = dir / "ask.cfg", out = dir / "answer.json";
  std::ofstream(ask) << "cfg_report \"" << out.generic_string() << "\"\n";
  CHECK(cl::report_main(c, ask.string()) == 0);
  CHECK(read(dir / con::kCatalogFile).find("\nfov\t") != std::string::npos);
  CHECK(read(dir / cl::kCommandsFile).find("\nexec\t") != std::string::npos);
  con::Report r;
  std::string error;
  CHECK(con::read_report(read(out), r, error));
  const con::ReportSetting* s = r.find("fov");
  CHECK(s != nullptr && s->value == "100" && s->sets.size() == 1 && s->sets[0].line == 2);
  CHECK(r.reads.size() == size_t{1});
  CHECK(r.reads[0].sets == 1);
  CHECK(cl::report_main(c, (dir / "none.cfg").string()) == 1);
}

TEST(the_windows_commands_are_known_to_a_console_without_it) {
  con::Console window(false), asker(false);
  int ran = 0;
  window.add_command("enemycolor", "Every enemy\tin one\ncolour.",
                     [&ran](con::Console&, const con::Args&) { ran++; });
  double fov = 90;
  asker.cvars().bind({.name = "fov", .fallback = "90", .help = "How wide you see."}, &fov);
  asker.set_sink([](std::string_view) {});
  CHECK(!con::check_cfg(asker, "enemycolor 4 4\n").empty());
  cl::add_told_commands(asker, cl::commands_text(window) + "fov\tno command\nbroken\n\tno name");
  CHECK(con::check_cfg(asker, "enemycolor 4 4\nfov 100\n").empty());
  CHECK(asker.commands().at("enemycolor").help == "Every enemy in one colour.");
  CHECK(!asker.has_command("fov") && !asker.has_command("broken") && !asker.has_command(""));
  asker.append("enemycolor 4 4\n");
  asker.run();
  CHECK(ran == 0);
}

TEST(a_report_is_no_game_played_and_leaves_out_the_askers_words) {
  std::vector<std::string> words = {"shooters_edge", "-report", "ask.cfg", "+set",
                                    "fs_basegame",   "q2",      "+fov",    "90"};
  std::vector<char*> argv;
  argv.reserve(words.size());
  for (std::string& w : words) argv.push_back(w.data());
  cl::Args a;
  std::string why;
  CHECK(cl::parse(static_cast<int>(argv.size()), argv.data(), a, why));
  CHECK(a.report == "ask.cfg" && !cl::played_live(a));
  CHECK((cl::without_game_words(a.plus) == std::vector<std::string>{"+fov", "90"}));
}

TEST(a_window_that_saves_its_settings_is_marked_as_running) {
  const fs::path dir = fresh("mark");
  const std::vector<fs::path> series = {dir / "settings" / "config.cfg"};
  const fs::path mark = cl::running_mark_file(series);
  CHECK(mark.parent_path() == dir / "settings");
  con::Console c(false);
  {
    const ge::core::RunningMark held = cl::hold_running_mark(c, series);
    CHECK(ge::core::is_running(mark));
  }
  CHECK(!ge::core::is_running(mark));
  CHECK(cl::running_mark_file({}).empty());
}

TEST(a_servers_settings_are_told_with_the_defaults_its_rules_start_from) {
  for (const sn::NetModule* m : sn::net_modules()) {
    const gs::ServerGame& plain = m->server_game();
    const gs::ServerGame& told = shooters_edge::cli::told_server_game(*m);
    CHECK(told.rule_count == plain.rule_count);
    CHECK(&told == &shooters_edge::cli::told_server_game(*m));
    for (int i = 0; i < told.rule_count; i++) {
      CHECK(told.rules[i].fallback != nullptr);
      if (plain.rules[i].fallback != nullptr && told.rules[i].fallback != nullptr)
        CHECK(std::string_view(told.rules[i].fallback) == plain.rules[i].fallback);
    }
    const std::string id = m->id;
    if (id == "q1" || id == "q2") {
      CHECK(fallback_of(plain, "timelimit") == "(none)");  // a server is still told "not set"
      CHECK(fallback_of(told, "timelimit") == "0");
      CHECK(fallback_of(told, "sv_gravity") == "800");  // off its words
    }
    if (id == "q2") CHECK(fallback_of(told, "sv_zombietime") == "2");
    if (id == "q3") {
      CHECK(fallback_of(told, "g_gametype") == "0");
      CHECK(fallback_of(told, "capturelimit") == "8");
    }
  }
}

TEST(the_tv_the_proxy_and_the_forwarder_list_every_word_they_take) {
  // `flag(a, "delay", v)` and `a == "--open"`.
  const std::string code = read(fs::path(GE_SOURCE_DIR) / "games/shooters_edge/net/hops_main.cpp");
  std::set<std::string> taken;
  for (const std::string& open : {std::string("flag(a, \""), std::string("a == \"--")})
    for (size_t at = code.find(open); at != std::string::npos; at = code.find(open, at + 1)) {
      const size_t from = at + open.size();
      taken.insert(code.substr(from, code.find('"', from) - from));
    }
  taken.erase("help");
  std::set<std::string> listed;
  for (const sn::HopFlag& f : sn::kHopFlags) listed.insert(f.name);
  CHECK(taken.size() > 30);
  for (const std::string& t : taken)
    if (!listed.contains(t)) CHECK_MSG(false, "--" + t + " has no row in net/hops_flags.hpp");
  for (const std::string& l : listed)
    if (!taken.contains(l)) CHECK_MSG(false, "net/hops_main.cpp reads no --" + l);
  for (const ge::gamecli::SideProgram& p : shooters_edge::cli::side_programs()) {
    std::set<std::string> names;
    for (const ge::gamecli::Flag& f : p.flags) CHECK(names.insert(f.name).second);
    CHECK(names.contains("port") && names.contains("server"));
  }
}
