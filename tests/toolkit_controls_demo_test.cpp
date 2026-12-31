// The controls rows over a demo (engine/cli/toolkit/controls_demo.hpp), with a reader made here.
//
// ge:summary Tests: controls find names the command that cuts, controls cut writes a file that reads
// ge:keywords test toolkit controls cut find demo way
// ge:skill agent-interface input testing
#include <filesystem>
#include <fstream>
#include <iterator>

#include "check.hpp"
#include "cli/toolkit/call.hpp"
#include "input/controls_demo.hpp"

namespace gi = ge::input;
using namespace ge::toolkit;

TEST(a_way_is_found_and_cut) {
  const std::vector<gi::ControlsDemoReader> readers = {
      {".demo",
       [](const std::string&, gi::ControlsDemo& d, const gi::ControlsMoment& moment, std::string&) {
         d.start.set_fact("map", "dm3");
         d.hands.degrees_a_count = {0.1, 0.1};
         for (int i = 0; i <= 500; i++) {
           gi::Watched w;
           w.player = 4;
           w.name = "Fi \"fi\"";
           w.t = i * 0.01;
           w.place.at[0] = i * 2;
           w.place.velocity[0] = 200;
           w.has_commands = true;
           w.commands = {{.seconds = 0.01, .forward = 1, .also = {}}};
           if (!moment(w)) break;
         }
         return true;
       }}};
  const Row* find = find_row("controls find");
  const Row* cut = find_row("controls cut");
  CHECK(find != nullptr && cut != nullptr && cut->needs == "demo-controls");
  Call c;
  c.program = "game_cli";
  c.controls_readers = readers;
  c.words = {"a.demo"};
  c.flags = {{"start", "100,0,0"}, {"end", "500,0,0"}, {"near", "20"}};
  Outcome o = run_row(*find, c);
  CHECK(o.findings.empty());
  CHECK_MSG(o.next == "game_cli controls cut a.demo way.controls --player=4 --from=0.60 --to=2.40",
            o.next);

  const auto dir = std::filesystem::temp_directory_path() / "ge_toolkit_controls_demo";
  std::filesystem::create_directories(dir);
  const std::string file = (dir / "way.controls").string();
  c.words = {"a.demo", file};
  c.flags = {{"player", "4"}, {"from", "0.60"}, {"to", "2.40"}};
  o = run_row(*cut, c);
  CHECK(o.written.size() == 1 && o.findings.size() == 1);  // he is running as it starts
  CHECK(o.result.find("\"exact\":true") != std::string::npos);
  std::ifstream in(file);
  const std::string text{std::istreambuf_iterator<char>(in), {}};
  gi::ControlsFile f;
  std::string error;
  CHECK_MSG(gi::read_controls(text, f, error), error);
  CHECK(f.start.fact("demo") == "a.demo" && f.start.fact("play") == "follow");

  c.flags = {{"player", "4"}, {"from", "3"}, {"to", "2"}};
  CHECK(run_row(*cut, c).exit == 2);
  c.words = {"a.other", file};
  c.flags = {{"player", "4"}, {"from", "1"}, {"to", "2"}};
  CHECK(run_row(*cut, c).findings.size() == 1);
}
