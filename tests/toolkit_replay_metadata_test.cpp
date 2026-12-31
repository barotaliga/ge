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
#include "cli/toolkit/call.hpp"
#include "replay/metadata.hpp"
#include "replay/metadata_block.hpp"
#include "replay/metadata_index.hpp"
#include "replay/metadata_own.hpp"
#include "replay_sample_format.hpp"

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

TEST(a_demo_holds_its_own_metadata_and_is_found_by_it) {
  const fs::path d = folder("own");
  put(d / "a.ged", sample::ged("dm2", "Razor,Sly"));
  put(d / "sub" / "b.ged", sample::ged("dm3", "Razor,Sly"));
  // A match each of two in one file.
  std::vector<uint8_t> two = sample::ged("dm4", "Razor");
  md::Demo about;
  about.start = "2004-03-19";
  about.matches.emplace().resize(2);
  about.matches->at(0).map = "dm4";
  about.matches->at(1).map = "e1m2";
  std::string error;
  CHECK_MSG(md::write_own(two, about, error), error);
  put(d / "two.ged", two);
  const auto time = fs::last_write_time(d / "a.ged");
  Outcome o = run("replay metadata", d / "a.ged", {{"embed", ""}});
  CHECK(o.written.size() == 1 && fs::last_write_time(d / "a.ged") == time);
  CHECK(!fs::exists(d / "a.ged.json"));
  md::Demo own;
  CHECK(md::own_of_file(d / "a.ged", own));
  o = run("replay metadata", d / "a.ged", {{"embed", ""}});
  CHECK(o.written.empty());  // it says the same already

  const auto find = [&](const char* words) {
    Call c;
    c.words = {d.generic_string(), words};
    return run_row(*find_row("replay find"), c);
  };
  CHECK(find("map:dm4").summary == "1 of 3 demos");
  CHECK(find("map:e1m2 2004").summary == "1 of 3 demos");
  CHECK(find("").summary == "3 of 3 demos");
  CHECK(find("map:dm9").summary == "0 of 3 demos");
  CHECK(!fs::exists(d / "demos.json"));
  CHECK(exit_of(run("replay find", d / "nowhere")) == 1);
}

// A game's own demos, by its reader: written into where it can, told why not where it cannot.
TEST(a_games_own_demo_holds_its_metadata_where_its_reader_writes_it) {
  static constexpr std::string_view kTape[] = {".tape"}, kDisc[] = {".disc"};
  md::DemoReader tape;
  tape.endings = kTape;
  tape.mine = [](std::span<const uint8_t> file, std::string_view) {
    return !file.empty() && file[0] == 'T';
  };
  tape.read = [](std::span<const uint8_t>, std::string_view, md::Demo& out, std::string&) {
    out.game = "tapes";
    return true;
  };
  md::DemoReader disc = tape;  // its demos hold none
  disc.endings = kDisc;
  disc.mine = [](std::span<const uint8_t> file, std::string_view) {
    return !file.empty() && file[0] == 'D';
  };
  tape.embed = [](std::vector<uint8_t>& file, std::string_view, const md::Demo& demo,
                  std::string& error) {
    if (file.size() > 1 && file[1] == '!') {
      error = "it is still being recorded";
      return false;
    }
    return md::write_block(file, demo, error);
  };
  const md::DemoReader readers[] = {tape, disc};
  const auto embed = [&](const fs::path& p) {
    Call c;
    c.words = {p.generic_string()};
    c.flags = {{"embed", ""}};
    c.demo_readers = readers;
    return run_row(*find_row("replay metadata"), c);
  };
  const fs::path d = folder("games");
  put(d / "a.TAPE", {'T', 'a'});
  const auto then = fs::last_write_time(d / "a.TAPE") - std::chrono::hours(48);
  fs::last_write_time(d / "a.TAPE", then);
  CHECK(embed(d / "a.TAPE").written.size() == 1);
  CHECK(fs::last_write_time(d / "a.TAPE") == then);
  const std::string held = slurp(d / "a.TAPE");
  const std::vector<uint8_t> bytes(held.begin(), held.end());
  md::Demo own;
  std::string why;
  CHECK(held.starts_with("Ta") && md::take_block(bytes, own, why) && own.game == "tapes");
  CHECK(embed(d / "a.TAPE").written.empty());  // it says the same already
  CHECK(slurp(d / "a.TAPE") == held);

  put(d / "live.tape", {'T', '!'});
  put(d / "b.disc", {'D'});
  for (const auto& [file, says] : {std::pair{"live.tape", "it is still being recorded"},
                                   std::pair{"b.disc", "cannot hold it"}}) {
    const std::string before = slurp(d / file);
    const Outcome o = embed(d / file);
    CHECK(o.written.empty() && slurp(d / file) == before && o.findings.size() == 1);
    CHECK(o.findings[0].what.find(says) != std::string::npos);
    CHECK(o.findings[0].next.find("--write") != std::string::npos);
  }
}

TEST(a_file_that_is_no_index_is_left_alone) {
  const fs::path d = folder("theirs");
  put(d / "demos.json", {'{', '}'});
  CHECK(exit_of(run("replay index", d)) == 1);
  CHECK(slurp(d / "demos.json") == "{}");
  CHECK(exit_of(run("replay index", d / "nowhere")) == 1);
}
