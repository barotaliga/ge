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
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/toolkit/replay.hpp"
#include "replay/commands.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "replay_merge_sample.hpp"
#include "replay_sample_format.hpp"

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

TEST(merge_trimmed_says_what_each_view_lost_or_who_cannot_be_cut) {
  const fs::path d = folder("trim");
  const Row* row = find_row("replay merge");
  if (row == nullptr) return;
  Call c;
  c.program = "samplecli";
  c.words = {(d / "final.geds").generic_string(),
             put(d / "razor.smp", merge_sample::demo("dm2", 0, 0, true)),
             put(d / "sly.smp", merge_sample::demo("dm2", 1, 12345, false))};
  c.flags = {{"trim", ""}};
  // A game that gave no way to cut its recordings: refused, with what works instead.
  const ge::replay::ViewReader whole[] = {merge_sample::kReader};
  c.view_readers = whole;
  const Outcome none = run_row(*row, c);
  CHECK(exit_of(none) == 1);
  CHECK(!fs::exists(d / "final.geds"));
  if (!none.findings.empty()) {
    CHECK(has(none.findings[0].what, "razor: a recording of this kind cannot be cut"));
    CHECK(has(none.findings[0].next, "without --trim"));
  }
  ge::replay::ViewReader cuts[] = {merge_sample::kReader};
  cuts[0].cut = ge::replay::trim_stream;
  c.view_readers = cuts;
  const Outcome o = run_row(*row, c);
  CHECK_MSG(exit_of(o) == 0, o.text);
  CHECK(has(o.text, " s cut from its start, "));
  CHECK(has(o.text, " s from its end"));
  CHECK(has(o.result, "\"cut_start_ms\":0,\"cut_end_ms\":"));
}

namespace {

// A replay file of two players' commands over two seconds (or none of them: no commands track).
std::vector<uint8_t> inputs_file(bool with_track) {
  namespace rp = ge::replay;
  rp::StreamHeader h;
  h.game = "sample";
  h.tracks = {{1, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
  if (with_track) {
    rp::CommandLayout layout;
    layout.buttons = "attack jump";
    layout.weapons = "axe shotgun";
    rp::commands_meta(layout, h.meta);
    h.tracks.push_back({2, rp::TrackKind::commands, rp::TrackCodec::zstd, "commands"});
  }
  rp::StreamWriter w;
  std::vector<uint8_t> file;
  rp::stream_begin(w, h, file);
  rp::CommandState state;
  for (int f = 0; f < 40; f++) {
    rp::stream_add(w, 1, int64_t{f} * 50, std::vector<uint8_t>{7});
    if (with_track) {
      rp::PlayerCommand a, b;
      a.player = 0;
      a.msec = 50;
      a.buttons = f < 10 ? 1U : 0U;  // attack held a quarter of the time
      a.view[1] = static_cast<float>(f);
      a.weapon = 2;
      a.fired = f < 10 && f % 2 == 0 ? 2U : 0U;  // the shotgun every other command of attack
      b.player = 3;
      b.msec = 50;
      b.buttons = 2U;
      b.move[0] = 320.0F;
      const rp::PlayerCommand both[] = {a, b};
      std::vector<uint8_t> chunk;
      rp::commands_chunk(state, both, chunk);
      rp::stream_add(w, 2, int64_t{f} * 50, chunk);
    }
    if (f % 20 == 19) {
      rp::stream_end_block(w, f == 19);
      rp::commands_reset(state);
    }
  }
  rp::stream_finish(w, {});
  return file;
}

Outcome inputs(const std::string& file, std::vector<std::pair<std::string, std::string>> flags) {
  const Row* row = find_row("replay inputs");
  CHECK(row != nullptr);
  if (row == nullptr) return {};
  CHECK(row->needs.empty() && row->tool.empty());  // every front door lists it
  Call c;
  c.program = "samplecli";
  c.words = {file};
  c.flags = std::move(flags);
  return run_row(*row, c);
}

}  // namespace

TEST(inputs_lists_each_players_commands_and_writes_every_one_as_a_line) {
  const fs::path dir = folder("inputs");
  const std::string file = put(dir / "match.ged", inputs_file(true));
  const Outcome o = inputs(file, {});
  CHECK(exit_of(o) == 0);
  CHECK(o.text.find("attack jump") != std::string::npos);
  CHECK(o.text.find("player 0") != std::string::npos &&
        o.text.find("attack 25%") != std::string::npos);
  CHECK(o.text.find("player 3") != std::string::npos &&
        o.text.find("jump 100%") != std::string::npos);
  CHECK(o.result.find("\"commands\":80") != std::string::npos);
  CHECK(o.result.find("\"turned_degrees\":39") != std::string::npos);
  CHECK(o.text.find("fired shotgun 5") != std::string::npos);
  CHECK(o.result.find("\"fired\":{\"shotgun\":5}") != std::string::npos);

  const std::string tsv = (dir / "out" / "p3.tsv").generic_string();
  const Outcome one = inputs(file, {{"player", "3"}, {"out", tsv}});
  CHECK(exit_of(one) == 0 && one.written.size() == 1);
  const std::string text = slurp(tsv);
  CHECK(std::count(text.begin(), text.end(), '\n') == 41);  // the heading and 40 commands
  CHECK(text.find("match\t50\t3\t50\t2\t0\t0\t0\t320\t0\t0\t0\t0\t0\t0\t0\n") != std::string::npos);
}

TEST(inputs_reads_a_series_and_names_a_recording_without_the_track) {
  const fs::path dir = folder("inputs_series");
  const std::vector<uint8_t> with = inputs_file(true), without = inputs_file(false);
  std::vector<uint8_t> series;
  std::string error;
  ge::replay::series_begin(series, {});
  CHECK(ge::replay::series_add(series, "first", with, error));
  CHECK(ge::replay::series_add(series, "second", without, error));
  const Outcome o = inputs(put(dir / "night.geds", series), {});
  CHECK(exit_of(o) == 0);
  CHECK(o.summary.find("80 commands in 1 recording") != std::string::npos);
  bool noted = false;
  for (const Finding& f : o.findings)
    noted |= f.severity == Severity::note && f.what.find("second") != std::string::npos;
  CHECK(noted);
  // Nothing with the track at all: an error that says how one is recorded.
  const Outcome none = inputs(put(dir / "old.ged", without), {});
  CHECK(exit_of(none) == 1);
  bool said = false;
  for (const Finding& f : none.findings)
    said |= f.severity == Severity::error && f.next.find("sv_demo_inputs") != std::string::npos;
  CHECK(said);
}
