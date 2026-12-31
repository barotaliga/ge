// The controls rows (engine/cli/toolkit/controls.hpp): a recording shown, and cut to a stretch.
//
// ge:summary Tests: controls show names the presses and the longest picture; tidy keeps a stretch
// ge:keywords test toolkit controls show tidy trim longest-picture
// ge:skill agent-interface input testing
#include <filesystem>
#include <fstream>

#include "check.hpp"
#include "cli/toolkit/call.hpp"
#include "input/controls_file.hpp"

using namespace ge::toolkit;

TEST(a_recording_is_shown_and_cut_to_a_stretch) {
  const auto dir = std::filesystem::temp_directory_path() / "ge_toolkit_controls";
  std::filesystem::create_directories(dir);
  const std::string file = (dir / "a.controls").string(), cut = (dir / "b.controls").string();
  std::ofstream(file) << "ge-controls 1\nmap: dm3\nbind w +forward\nbind g say\nstart 1 2 3\n"
                         "wait 1000\nplayer 50 2 3 look 0 90\n1021 press mouse_left; mouse 9 0\n"
                         "wait 1000\npress w\nend\n";
  Call c;
  c.words = {file};
  const Row* show = find_row("controls show");
  const Row* tidy = find_row("controls tidy");
  CHECK(show != nullptr && tidy != nullptr);
  const Outcome o = run_row(*show, c);
  CHECK(o.findings.empty());
  CHECK(o.text.find("press   mouse left") != std::string::npos);
  CHECK(o.text.find("1021.0  at 1.000  mouse press") != std::string::npos);
  CHECK(o.text.find("map: dm3") != std::string::npos);

  c.words = {file, cut};
  c.flags = {{"from", "2.5"}};
  CHECK(run_row(*tidy, c).written.size() == 1);
  std::ifstream in(cut);
  const std::string text{std::istreambuf_iterator<char>(in), {}};
  ge::input::ControlsFile f;
  std::string error;
  CHECK(ge::input::read_controls(text, f, error));
  CHECK(f.start.place && f.start.place->at[0] == 50);
  CHECK(f.start.binds.size() == 1 && f.frames.size() < 60);

  c.words = {(dir / "none").string()};
  c.flags.clear();
  CHECK(run_row(*show, c).findings.size() == 1);
}
