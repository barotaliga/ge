// The movie rows (engine/cli/toolkit/movie.hpp).
//
// ge:summary Tests: movie check names bad lines and missing files; show lists; pack writes a .gesz
// ge:keywords test toolkit movie check show pack ges gesz
// ge:skill agent-interface movie testing
// ge:test tests/toolkit_movie_test.cpp
#include <filesystem>
#include <fstream>

#include "check.hpp"
#include "cli/toolkit/call.hpp"

using namespace ge::toolkit;

TEST(a_film_checked_shown_and_packed) {
  const auto dir = std::filesystem::temp_directory_path() / "ge_toolkit_movie";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  const std::string film = (dir / "a.ges").string(), bad = (dir / "b.ges").string();
  std::ofstream(film) << "movie \"Gone\"\nmap m\ncamera c at 0 0 0\nscene \"One\"\n  cut to c\n"
                         "  music a.flac\n  sound b.wav\n";
  std::ofstream(dir / "a.flac") << "x";
  std::ofstream(bad) << "map m\ncamera c at 0 0 0\nscene \"One\"\n  jumble\n";
  Call c;
  c.words = {film};
  Outcome o = run_row(*find_row("movie check"), c);
  CHECK(o.findings.size() == 1 && o.findings[0].severity == Severity::note);
  o = run_row(*find_row("movie show"), c);
  CHECK(o.text.find("file: a.flac") != std::string::npos);
  CHECK(o.text.find("file of the game's: b.wav") != std::string::npos);
  o = run_row(*find_row("movie pack"), c);
  CHECK(o.written.size() == 1 && std::filesystem::exists(dir / "a.gesz"));
  c.words = {(dir / "a.gesz").string()};
  CHECK(run_row(*find_row("movie check"), c).findings.size() == 1);
  c.words = {bad};
  o = run_row(*find_row("movie check"), c);
  CHECK(o.findings.size() == 1 && o.findings[0].severity == Severity::error);
  CHECK(o.findings[0].where.ends_with("b.ges:4"));
  std::filesystem::remove_all(dir);
}
