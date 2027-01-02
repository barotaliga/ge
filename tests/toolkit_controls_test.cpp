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

TEST(a_recording_becomes_a_films_movement) {
  const auto dir = std::filesystem::temp_directory_path() / "ge_toolkit_controls_film";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  const std::string file = (dir / "a.controls").string(), film = (dir / "a.ges").string();
  std::ofstream(file) << "ge-controls 1\nmap: dm3\ngame: q1\nbind mouse1 +attack\n"
                         "start 0 0 24 look 0 90 move 0 320 0\nwait 500\n"
                         "player 0 160 24 look 0 90 move 0 320 0\npress mouse_left\nwait 500\n"
                         "player 0 320 24 look 0 90 move 0 320 0\nwait 20\nend\n";
  Call c;
  c.words = {file, film};
  const Row* row = find_row("controls film");
  CHECK(row != nullptr);
  const Outcome o = run_row(*row, c);
  CHECK(o.findings.empty() && o.written.size() == 2);
  CHECK(o.result.find("\"jumps\":0") != std::string::npos);
  CHECK(std::filesystem::exists(dir / "a.motion"));
  CHECK(run_row(*row, c).findings.size() == 1);  // never over a film somebody worked on
  const std::string script = (dir / "moves").string();
  std::ofstream(script) << "ge-moves 1\nhold w for 1\n";
  c.words = {script, (dir / "b.motion").string()};
  const Outcome asked = run_row(*row, c);
  CHECK(asked.findings.size() == 1 && asked.findings[0].next.find("record=") != std::string::npos);
}
