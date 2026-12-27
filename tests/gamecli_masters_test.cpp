// engine/gamecli/masters.cpp: `masters add`, `masters` and `masters remove` keep the files of the
// shared servers folder, asking only unless told to announce.
//
// ge:summary Test: the game CLI keeps the masters every program shares
// ge:keywords test gamecli masters shared-servers servers-folder announce
// ge:skill agent-interface testing
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "gamecli/gamecli.hpp"
#include "net/shared_servers.hpp"
#include "temp_dir.hpp"

namespace gc = ge::gamecli;
namespace gn = ge::net;
namespace fs = std::filesystem;

namespace {

struct Cli {
  gc::Spec spec;
  fs::path folder = fs::temp_directory_path() / "ge_gamecli_masters_test";
  std::string out;
  Cli() {
    ge::test::clear_dir(folder);
    spec.game = "toy";
    spec.title = "Toy";
    spec.cli = "toy_cli";
  }
  int run(std::vector<std::string> args) {
    args.push_back("--shared-servers=" + folder.string());
    out.clear();
    return gc::run(spec, args, out, ".");
  }
  bool says(const std::string& text) const { return out.find(text) != std::string::npos; }
};

}  // namespace

TEST(a_master_is_added_listed_and_removed) {
  Cli cli;
  CHECK_MSG(cli.run({"masters", "add", "master.example.org:27000", "--name=example"}) == 0,
            cli.out);
  CHECK_MSG(cli.run({"masters", "add", "10.0.0.2", "--type=community", "--announce"}) == 0,
            cli.out);
  CHECK_MSG(cli.run({"masters", "add", "https://hub.example.org", "--type=hub"}) == 0, cli.out);
  const gn::SharedServers all = gn::read_shared_servers(cli.folder);
  CHECK(all.all.size() == 3 && all.problems.empty());
  for (const gn::SharedServer& s : all.all) CHECK(s.announce == (s.address == "10.0.0.2"));
  CHECK(cli.run({"masters"}) == 0);
  CHECK_MSG(cli.says("example  master.example.org:27000  game\n"), cli.out);
  CHECK_MSG(cli.says("10.0.0.2  10.0.0.2  community  announced to\n"), cli.out);
  CHECK(cli.run({"masters", "--json"}) == 0);
  CHECK_MSG(cli.says("\"type\": \"hub\"") || cli.says("\"type\":\"hub\""), cli.out);
  CHECK(cli.run({"masters", "remove", "example"}) == 0);
  CHECK(cli.run({"masters", "remove", "example"}) == 1);
  CHECK(gn::read_shared_servers(cli.folder).all.size() == 2);
}

TEST(what_would_not_read_is_refused) {
  Cli cli;
  CHECK(cli.run({"masters", "add"}) == 2);
  CHECK(cli.run({"masters", "add", "master.example.org"}) == 1);  // a game's master names its port
  CHECK_MSG(cli.says("has no port"), cli.out);
  CHECK(cli.run({"masters", "add", "10.0.0.1:1", "--type=odd"}) == 2);
  CHECK(gn::read_shared_servers(cli.folder).all.empty());
}
