// Tests: the `replay export` row over a sample game's writer: the demos written to a folder and
// listed with their sizes, --list naming them and writing none, one player and another format
// asked for, a format's approximations as notes and what was left out as warnings, the JSON
// result, and the refusals (a front door with no writer, a file that cannot be read, a player in
// no level) each with its next step.
//
// ge:summary Tests: the replay export row writes, lists, notes, warns and refuses
// ge:keywords test toolkit replay export row written list approximated skipped refusal
// ge:skill agent-interface replay testing
// ge:test tests/toolkit_replay_test.cpp
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay_merge_sample.hpp"
#include "replay_sample_format.hpp"
#include "toolkit/replay.hpp"

using namespace ge::toolkit;
namespace fs = std::filesystem;

namespace {

const ge::replay::DemoFormat kFormats[] = {sample::kFormat};

fs::path folder(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / ("ge_toolkit_replay_" + name);
  std::error_code ec;
  fs::remove_all(d, ec);
  fs::create_directories(d, ec);
  return d;
}

std::string put(const fs::path& file, const std::vector<uint8_t>& bytes) {
  std::ofstream out(file, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  return file.generic_string();
}

std::string slurp(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

Outcome run(const std::string& file, std::vector<std::pair<std::string, std::string>> flags = {},
            bool linked = true) {
  const Row* row = find_row("replay export");
  CHECK(row != nullptr);
  if (row == nullptr) return {};
  CHECK(row->needs == "demo-export");
  Call c;
  c.program = "samplecli";
  c.words = {file};
  c.flags = std::move(flags);
  if (linked) c.demo_formats = kFormats;
  return run_row(*row, c);
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

}  // namespace

TEST(the_demos_are_written_beside_the_file_and_listed) {
  const fs::path d = folder("write");
  const std::string file = put(d / "final.ged", sample::ged("dm2,dm3", "Razor,Sly Fox"));
  const Outcome o = run(file);
  CHECK(exit_of(o) == 0);
  CHECK(o.written.size() == 4);
  CHECK(slurp(d / "final-02-dm3-sly_fox.smp") == "dm3 level 1 player 1 as smp");
  CHECK(has(o.text, "final-01-dm2-razor.smp  dm2  Razor  27 bytes"));
  CHECK(has(o.summary, "4 demos of 2 levels written"));
  CHECK(has(o.result, "\"levels\":2"));
  CHECK(has(o.result, "\"map\":\"dm3\",\"level\":1,\"player\":\"Sly Fox\",\"id\":1"));
  CHECK(o.findings.empty());
}

TEST(list_names_them_and_writes_none) {
  const fs::path d = folder("list");
  const std::string file = put(d / "final.ged", sample::ged("dm2", "a,b"));
  const Outcome o = run(file, {{"list", ""}, {"player", "b"}});
  CHECK(exit_of(o) == 0);
  CHECK(o.written.empty());
  CHECK(!fs::exists(d / "final-dm2-b.smp"));
  CHECK(has(o.text, "final-dm2-b.smp  dm2  b\n"));
  CHECK(has(o.summary, "1 demo of 1 level would be written"));
  CHECK(o.next == "samplecli replay export " + file + " --player=b");
}

TEST(another_folder_and_format_with_its_notes_and_what_was_left_out) {
  const fs::path d = folder("as");
  const std::string file = put(d / "m.ged", sample::ged("dm2,broken", "a"));
  const Outcome o = run(file, {{"as", ".solo"}, {"out", (d / "out").generic_string()}});
  CHECK(exit_of(o) == 0);
  CHECK(o.written.size() == 1);
  CHECK(fs::exists(d / "out" / "m-01-dm2-a.solo"));
  CHECK(count_of(o.findings, Severity::note) == 1);
  CHECK(count_of(o.findings, Severity::warn) == 1);
  CHECK(count_of(o.findings, Severity::error) == 0);
  CHECK(has(o.result, "\"approximated\":[\"3 other players' names are not kept\"]"));
  CHECK(has(o.result, "\"skipped\":[\"the file, level 2 on broken, a: "));
}

TEST(refusals_say_the_next_step) {
  const fs::path d = folder("refuse");
  const std::string file = put(d / "m.ged", sample::ged("dm2", "a,b"));
  const Outcome none = run(file, {}, false);
  CHECK(exit_of(none) == 2);
  CHECK(none.findings.size() == 1);
  if (!none.findings.empty()) CHECK(has(none.findings[0].next, "replay export " + file));
  const Outcome missing = run((d / "absent.ged").generic_string());
  CHECK(exit_of(missing) == 1);
  const Outcome who = run(file, {{"player", "zed"}});
  CHECK(exit_of(who) == 1);
  CHECK(who.written.empty());
  if (!who.findings.empty()) {
    CHECK(has(who.findings[0].what, "the players are: a b"));
    CHECK(has(who.findings[0].next, "samplecli replay export " + file + " --list"));
  }
}

TEST(merge_writes_one_series_and_says_how_each_view_was_placed) {
  const fs::path d = folder("merge");
  const ge::replay::ViewReader readers[] = {merge_sample::kReader};
  const Row* row = find_row("replay merge");
  CHECK(row != nullptr);
  if (row == nullptr) return;
  CHECK(row->needs == "demo-merge");
  Call c;
  c.program = "samplecli";
  c.words = {(d / "final.geds").generic_string(),
             put(d / "razor.smp", merge_sample::demo("dm2", 0, 0, true)),
             put(d / "sly.smp", merge_sample::demo("dm2", 1, 12345, false))};
  c.flags = {{"title", "the final"}};
  const Outcome none = run_row(*row, c);
  CHECK(exit_of(none) == 2);
  c.view_readers = readers;
  const Outcome o = run_row(*row, c);
  CHECK(exit_of(o) == 0);
  CHECK(o.written.size() == 1);
  CHECK(has(o.text, "razor  dm2  player 0  offset 0 ms (within 0 ms) by the server's clock"));
  CHECK(has(o.text, "sly  dm2  player 1  offset 1234"));
  CHECK(has(o.text, "by players seen in two views"));
  CHECK(has(o.summary, "2 views of 1 level written as one series, 2 on a timeline"));
  CHECK(has(o.result, "\"name\":\"sly\",\"level\":\"dm2\",\"player\":1,\"placed\":true"));
  // The file is a series of views.
  const std::string bytes = slurp(d / "final.geds");
  ge::replay::SeriesView s;
  std::string error;
  CHECK(ge::replay::read_series({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, s,
                                error));
  ge::replay::MergedViews m;
  CHECK_MSG(ge::replay::read_views(s, m, error), error);
  CHECK(m.views.size() == 2);
  // A file that is no demo is refused by name.
  c.words.push_back(put(d / "notes.txt", {'h', 'i'}));
  const Outcome bad = run_row(*row, c);
  CHECK(exit_of(bad) == 1);
  if (!bad.findings.empty()) CHECK(has(bad.findings[0].what, "notes: no linked game reads it"));
}
