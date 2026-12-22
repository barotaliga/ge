// The match log on disk (gen3/match_log.hpp): what a match logs is added as it comes, the next
// match after it, another file when the setting names one, and a file that cannot be opened said
// once.
//
// ge:summary Test: a match log's file grows with the match, across matches, and by its setting
// ge:keywords test match-log g_log g_logsync append file
// ge:skill gen3 testing
#include "gen3/match_log.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"

namespace con = ge::console;
namespace fs = std::filesystem;
namespace gn = ge::gen3;

namespace {

std::string text_of(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

}  // namespace

TEST(a_log_grows_with_its_match_and_the_next_match_comes_after) {
  const fs::path dir = fs::temp_directory_path() / "ge_gen3_match_log";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  con::Cvars cvars;
  gn::MatchLog log;
  gn::bind_match_log(cvars, log, "games.log");
  log.folder = dir.string();
  cvars.set("g_logsync", "1", con::Source::local);
  std::vector<std::string> said;
  const int first = 0, second = 0;  // two matches, by where they are
  gn::keep_match_log(log, &first, "start\n", said);
  gn::keep_match_log(log, &first, "start\nkill\n", said);
  gn::keep_match_log(log, &first, "start\nkill\n", said);
  CHECK(text_of(dir / "games.log") == "start\nkill\n");
  gn::keep_match_log(log, &second, "start two\n", said);
  CHECK(text_of(dir / "games.log") == "start\nkill\nstart two\n");
  cvars.set("g_log", "other.log", con::Source::local);
  gn::keep_match_log(log, &second, "start two\nend\n", said);
  CHECK(text_of(dir / "other.log") == "end\n" && said.empty());
  cvars.set("g_log", "no/such/folder.log", con::Source::local);
  gn::keep_match_log(log, &second, "start two\nend\nlost\n", said);
  gn::keep_match_log(log, &second, "start two\nend\nlost\nlost\n", said);
  CHECK(said.size() == 1);  // once
  log.file.close();
  ge::test::clear_dir(dir);
}
