// `secli scale`, `scale init` and `scale check` (games/shooters_edge/cli/scale.hpp) in a player's
// folder made for the test: the file written once and never again, a wrong line refused with what
// is wrong, what would be served, and the state of the program that runs, or of one that died.
//
// ge:summary Tests secli scale: the file written, checked and refused, the state shown or stale
// ge:keywords test secli scale init check status scaling-cfg scaling-state
// ge:skill shooter agent-interface testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;

namespace {

struct Host {
  fs::path data;
  std::string out;
  explicit Host(const std::string& name)
      : data(fs::temp_directory_path() / "ge_cli_scale_test" / name) {
    ge::test::clear_dir(data);
    fs::create_directories(data);
  }
  int run(std::vector<std::string> args) {
    args.push_back("--fs_data=" + data.string());
    return ge::gamecli::run(shooters_edge::cli::spec(), args, out, data.string());
  }
  bool says(const std::string& words) const { return out.find(words) != std::string::npos; }
  fs::path cfg() const { return data / "servers/scaling.cfg"; }
};

void state(const Host& h, long long written) {
  std::ofstream(h.data / "servers/scaling-state.json")
      << R"({"pid":1,"written":)" << written
      << R"(,"servers":1,"max_servers":4,"cores":0.02,"max_cores":3,"memory_mb":80,)"
      << R"("max_memory_mb":900,"hub_port":28080,"games":[)"
      << R"({"id":"q2","title":"Quake II","port":27910,"asleep":true,"servers":[]},)"
      << R"({"id":"qw","title":"QuakeWorld","port":27500,"why_no_more":"4 servers run","servers":)"
      << R"([{"slot":1,"ready":true,"people":3,"seats":16,"map":"dm6","bots":2}]}]})";
}

}  // namespace

TEST(the_file_is_written_once_and_checked) {
  Host h("init");
  CHECK(h.run({"scale"}) == 1);
  CHECK(h.says("scale init"));
  CHECK(h.run({"scale", "check"}) == 1);
  CHECK(h.run({"scale", "init", "--json"}) == 0);
  CHECK(h.says("\"written\":true") && fs::exists(h.cfg()));
  CHECK(h.run({"scale", "check"}) == 0);
  CHECK(h.says("port ") && h.says("sesv --scale="));
  std::ofstream(h.cfg()) << "scale_games \"nothing_known\"\n";
  CHECK(h.run({"scale", "check"}) == 1);
  CHECK(h.says("nothing_known"));
  CHECK(h.run({"scale", "init", "--json"}) == 0);
  CHECK(h.says("\"written\":false") && fs::file_size(h.cfg()) < 64);
}

TEST(what_runs_is_told_from_its_state) {
  Host h("state");
  fs::create_directories(h.data / "servers");
  const long long now = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
  state(h, now);
  CHECK(h.run({"scale"}) == 0);
  CHECK(h.says("asleep, a server starts when somebody joins"));
  CHECK(h.says("3/16 people on dm6, 2 bots") && h.says("No more are started: 4 servers run."));
  CHECK(h.says("1 of 4 servers, 2% of a core of 300%, 80 of 900 MB"));
  state(h, now - 600);
  CHECK(h.run({"scale"}) == 1);
  CHECK(h.says("ended without a word"));
}
