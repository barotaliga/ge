// `secli host templates` and `secli host new` (games/shooters_edge/cli/host_templates.hpp) in a
// player's folder made for the test: every template read and its settings held to the server's own,
// a server made with parameters, and what is refused.
//
// ge:summary Tests secli's server templates: each one's settings known, parameters, refusals
// ge:keywords test secli host new templates server-config fill_template passwords dry-run
// ge:skill shooter agent-interface testing
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/cli/host_templates.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace cli = shooters_edge::cli;

namespace {

struct Host {
  fs::path data;
  std::string out;
  explicit Host(const std::string& name)
      : data(fs::temp_directory_path() / "ge_cli_templates_test" / name) {
    ge::test::clear_dir(data);
    fs::create_directories(data);
  }
  int run(std::vector<std::string> args) {
    args.push_back("--fs_data=" + data.string());
    return ge::gamecli::run(cli::spec(), args, out, data.string());
  }
  bool says(const std::string& words) const { return out.find(words) != std::string::npos; }
};

std::string text_of(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
bool holds(const std::string& text, const std::string& words) {
  return text.find(words) != std::string::npos;
}

}  // namespace

TEST(every_template_makes_a_server_its_game_understands) {
  Host h("every");
  std::set<std::string> names;
  for (const cli::ServerTemplate& t : cli::server_templates()) {
    CHECK_MSG(names.insert(t.name).second, t.name + " is there twice");
    for (const char* need : {"sv_hostname", "sv_maxclients", "sv_map "})
      CHECK_MSG(holds(t.cfg, need), t.name + " sets no " + need);
    const fs::path file = h.data / (t.name + ".cfg");
    CHECK_MSG(h.run({"host", "new", t.name, "--out=" + file.string()}) == 0, t.name + ": " + h.out);
    CHECK_MSG(!h.says("is no setting of the server's"), t.name + ": " + h.out);
    CHECK_MSG(holds(text_of(file), t.cfg), t.name + " was not written as it stands");
  }
  CHECK(names.size() > 5);
  CHECK(h.run({"host", "templates"}) == 0);
  for (const std::string& n : names) CHECK_MSG(h.says("  " + n + " "), n + " is not listed");
}

TEST(a_template_that_says_too_little_is_refused) {
  cli::ServerTemplate t;
  std::string error;
  const std::string whole =
      "topic: a-b\ntitle: T\nabout: A\ngame: q1\nkind: qw\nsource: S\n---\nsv_map dm4\n";
  CHECK(cli::read_template(whole, t, error));
  CHECK(t.name == "a-b" && t.cfg == "sv_map dm4\n" && t.sources.size() == 1);
  CHECK(!cli::read_template("mod: ktx\n" + whole, t, error) && holds(error, "'get'"));
  CHECK(!cli::read_template("colour: red\n" + whole, t, error) && holds(error, "colour"));
  CHECK(!cli::read_template(whole.substr(0, whole.find("---")), t, error));
}

TEST(a_value_goes_on_its_own_line) {
  std::string cfg = "sv_map dm4  // the first map\nset k_count 10\n", error;
  CHECK(cli::fill_template(cfg, {{"sv_map", "dm 6"}, {"k_count", "5"}, {"timelimit", "7"}}, error));
  CHECK(holds(cfg, "sv_map \"dm 6\"  // the first map\nset k_count \"5\"\n"));
  CHECK(holds(cfg, "\ntimelimit \"7\"\n"));
  CHECK(!cli::fill_template(cfg, {{"sv_map", "a\"; quit"}}, error));
  CHECK(!cli::fill_template(cfg, {{"sv_map", "a\nquit"}}, error));
}

TEST(a_server_is_made_from_words_and_never_over_another) {
  Host h("new");
  // A game of this build that has its own rules' templates, whichever were built in.
  std::string name;
  for (const cli::ServerTemplate& t : cli::server_templates())
    if (t.mod.empty()) name = t.name;
  CHECK(!name.empty());
  const fs::path file = h.data / "friday.cfg";
  const std::string out = "--out=" + file.string();
  CHECK(h.run({"host", "new", name, out, "--dry-run"}) == 0);
  CHECK(!fs::exists(file));
  CHECK(h.run({"host", "new", name, out, "--name=Ann's league", "--maps=one two", "timelimit=7",
               "--rcon", "--private", "--json"}) == 0);
  const std::string made = text_of(file);
  CHECK(holds(made, "sv_hostname \"Ann's league\"") && holds(made, "timelimit \"7\""));
  CHECK(holds(made, "sv_map \"one\"") && holds(made, "sv_maprotation \"one two\""));
  const size_t at = made.find("rcon_password \"");
  CHECK(at != std::string::npos && holds(made, "sv_password \""));
  CHECK(!h.says(made.substr(at + 15, 20)));  // the answer never shows it
#ifndef _WIN32
  CHECK((fs::status(file).permissions() & (fs::perms::group_all | fs::perms::others_all)) ==
        fs::perms::none);
#endif
  CHECK(h.run({"host", "new", name, out}) == 1);
  CHECK(text_of(file) == made);
  CHECK(h.run({"host", "new", name, out, "--force", "--json"}) == 0);
  CHECK(h.says("\"replaced\":true") && !holds(text_of(file), "Ann's league"));
}

TEST(what_makes_no_server_is_refused) {
  Host h("refused");
  const std::string name = cli::server_templates().front().name;
  CHECK(h.run({"host", "new"}) == 2);
  CHECK(h.run({"host", "new", "no-such-template"}) == 1);
  CHECK(h.run({"host", "new", name, "rcon_password=moon", "--dry-run"}) == 2);
  CHECK(h.says("--rcon") && !h.says("moon"));
  CHECK(h.run({"host", "new", name, "timelimit", "--dry-run"}) == 2);
  CHECK(h.run({"host", "new", name, "--as=../up", "--dry-run"}) == 2);
  for (const cli::ServerTemplate& t : cli::server_templates())
    if (t.mod.empty()) {
      CHECK(h.run({"host", "new", t.name, "no_such_setting=1", "--dry-run"}) == 1);
      CHECK(h.says("no_such_setting"));
      break;
    }
}
