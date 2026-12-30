// Tests: `replay metadata` shows a demo and writes its file, `replay index` writes a folder's index
// and brings it up to date, neither writes over a file that is not its own.
//
// ge:summary Tests: the replay metadata and replay index rows
// ge:keywords test toolkit replay metadata index written refused
// ge:skill agent-interface replay testing
// ge:test tests/toolkit_replay_metadata_test.cpp
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/metadata.hpp"
#include "replay_sample_format.hpp"
#include "toolkit/call.hpp"

using namespace ge::toolkit;
namespace fs = std::filesystem;
namespace md = ge::replay::metadata;

namespace {

fs::path folder(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / ("ge_toolkit_metadata_" + name);
  fs::remove_all(d);
  fs::create_directories(d / "sub");
  return d;
}
void put(const fs::path& p, const std::vector<uint8_t>& b) {
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
std::string slurp(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
Outcome run(const char* row, const fs::path& word,
            std::vector<std::pair<std::string, std::string>> flags = {}) {
  Call c;
  c.words = {word.generic_string()};
  c.flags = std::move(flags);
  const Row* r = find_row(row);
  CHECK(r != nullptr);
  return r ? run_row(*r, c) : Outcome{};
}
md::Metadata read(const fs::path& p) {
  md::Metadata m;
  std::string error;
  if (!md::read_metadata(slurp(p), m, error)) ge::test::fail(p.string().c_str(), 0, error);
  return m;
}

}  // namespace

TEST(a_demo_is_shown_and_kept_beside_itself) {
  const fs::path d = folder("one");
  put(d / "a.ged", sample::ged("dm2", "Razor,Sly"));
  Outcome o = run("replay metadata", d / "a.ged");
  CHECK(exit_of(o) == 0 && o.written.empty());
  CHECK(o.text.starts_with("a.ged  "));
  CHECK(o.result.starts_with("[{\"format\":\"demo-metadata\""));
  o = run("replay metadata", d / "a.ged", {{"write", ""}});
  CHECK(o.written.size() == 1);
  const md::Metadata m = read(d / "a.ged.json");
  CHECK(!m.index && m.demos.at(0).filename == "a.ged" && m.demos.at(0).sha256);
  put(d / "note.ged", {'h', 'i'});
  CHECK(exit_of(run("replay metadata", d / "note.ged")) == 1);
  CHECK(exit_of(run("replay metadata", d / "none.ged")) == 1);
}

TEST(a_folder_gets_its_index_and_keeps_it) {
  const fs::path d = folder("many");
  put(d / "a.ged", sample::ged("dm2", "Razor,Sly"));
  put(d / "sub" / "b.ged", sample::ged("dm3", "Razor,Sly"));
  Outcome o = run("replay index", d);
  CHECK(exit_of(o) == 0);
  CHECK(o.result.find("\"read\":2") != std::string::npos);
  CHECK(read(d / "demos.json").demos.at(1).filename == "sub/b.ged");
  o = run("replay index", d);
  CHECK(o.result.find("\"kept\":2") != std::string::npos);
  o = run("replay index", d, {{"again", ""}, {"summary", ""}});
  CHECK(o.result.find("\"read\":2") != std::string::npos);
  CHECK(read(d / "demos.json").detail == "summary");
}

TEST(a_file_that_is_no_index_is_left_alone) {
  const fs::path d = folder("theirs");
  put(d / "demos.json", {'{', '}'});
  CHECK(exit_of(run("replay index", d)) == 1);
  CHECK(slurp(d / "demos.json") == "{}");
  CHECK(exit_of(run("replay index", d / "nowhere")) == 1);
}
