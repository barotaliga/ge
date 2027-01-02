// Several players' demos of one match joined (client/demos/demo_together.hpp): a match's own
// recordings cut out of its multiview one, one of them begun late and one stopped early, on one
// clock; who has a view of a moment; a view left for another at the same moment of the match; a
// file that is no demo left out.
//
// ge:summary Tests several players' demos of one match joined, and moving from one view to another
// ge:keywords test demo-together join_demos joined-match pov next_view take_view match-clock
// ge:skill shooter replay
#include <algorithm>
#include <atomic>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/export.hpp"
#include "replay/merge.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/demo_together.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace rp = ge::replay;

// Every player's own recording of the script's match.
std::vector<cl::TogetherFile> own_demos(const cl::MatchScript& m) {
  std::vector<uint8_t> ged;
  std::string error;
  CHECK_MSG(cl::pack_demo(cl::write_multiview_match(m), ged, error), error);
  rp::ExportResult made;
  CHECK_MSG(rp::export_demos(ged, {}, shooters_edge::cli::se_demo_formats(), made, error), error);
  std::vector<cl::TogetherFile> out;
  out.reserve(made.files.size());
  for (const rp::ExportFile& f : made.files) out.push_back({f.name, f.bytes});
  return out;
}

// `file` from `from` to `to`, shares of its length.
cl::TogetherFile cut(const cl::TogetherFile& file, double from, double to) {
  const std::vector<rp::ViewReader> readers = shooters_edge::cli::se_view_readers();
  std::vector<rp::ReadView> read;
  std::string error;
  CHECK_MSG(readers[0].read(file.bytes, read, error), error);
  const auto end = static_cast<double>(read[0].timeline.end_ms);
  std::vector<uint8_t> ged;
  rp::TrimCut trim;
  CHECK_MSG(readers[0].cut(read[0].ged, static_cast<int64_t>(end * from),
                           static_cast<int64_t>(end * to), ged, trim, error),
            error);
  cl::TogetherFile out{file.name, {}};
  CHECK_MSG(cl::unpack_demo(ged, out.bytes, error), error);
  return out;
}

const std::atomic<bool> kGoOn{false};

TEST(demos_of_one_match_lie_on_its_clock_and_only_those_running_have_a_view) {
  std::vector<cl::TogetherFile> files = own_demos(cl::highlight_match());
  CHECK_MSG(files.size() >= 3, std::to_string(files.size()));
  files.resize(3);
  files[1] = cut(files[1], 0.3, 1);  // begun late
  files[2] = cut(files[2], 0, 0.7);  // stopped early
  cl::Together m;
  std::string error;
  CHECK_MSG(cl::join_demos(files, nullptr, kGoOn, m, error), error);
  CHECK_MSG(m.views.size() == 3 && m.levels.size() == 1 && m.notes.empty(),
            m.notes.empty() ? std::to_string(m.views.size()) : m.notes[0]);
  if (m.views.size() != 3) return;
  const double early = m.length_s * 0.1, late = m.length_s * 0.9;
  CHECK(cl::line_at(m, 0, early) >= 0 && cl::line_at(m, 1, early) < 0);
  CHECK(cl::line_at(m, 2, early) >= 0 && cl::line_at(m, 2, late) < 0);
  // Jump never goes to one who has no demo of the moment.
  CHECK(cl::next_view(m, 0, early) == 2 && cl::next_view(m, 2, early) == 0);
  CHECK(cl::next_view(m, 0, late) == 1 && cl::next_view(m, 1, late) == 0);
  for (int v = 0; v < 3; v++) {
    const double at = v == 1 ? late : early;
    CHECK_MSG(std::abs(cl::match_at(m, v, cl::line_at(m, v, at)) - at) < 0.02, std::to_string(v));
    const std::string who = cl::player_at(m, v, at);
    CHECK_MSG(!who.empty() && cl::view_of(m, who, at) == v, who);
  }
  CHECK(cl::view_of(m, cl::player_at(m, 1, late), early) < 0);
}

TEST(a_demo_whose_clock_ran_unevenly_is_read_at_the_moment_of_the_match_it_shows) {
  cl::Together m;
  m.levels.push_back({"halls", 0, 300, 0});
  cl::TogetherLevel& l = m.views.emplace_back().levels.emplace_back();
  l.map = "halls";
  l.level = 0;
  l.end_ms = 290000;
  l.corners = {{0, 0}};
  l.sync.placed = true;
  // Ten seconds lost between 100 and 200 s of its own; the line alone is seconds away from it.
  l.sync.offset_ms = 5000;
  l.sync.bends = {{100000, 0}, {200000, 10000}};
  for (const auto& [line, match] : {std::pair{50.0, 50.0}, {150.0, 155.0}, {250.0, 260.0}}) {
    CHECK_MSG(std::abs(cl::match_at(m, 0, line) - match) < 0.002,
              std::to_string(cl::match_at(m, 0, line)) + " for " + std::to_string(match));
    CHECK_MSG(std::abs(cl::line_at(m, 0, match) - line) < 0.002,
              std::to_string(cl::line_at(m, 0, match)) + " for " + std::to_string(line));
  }
}

TEST(a_view_taken_up_stands_at_the_same_moment_of_the_match) {
  std::vector<cl::TogetherFile> files = own_demos(cl::highlight_match());
  files.resize(2);
  files[1] = cut(files[1], 0.25, 1);
  cl::Together m;
  std::string error;
  CHECK_MSG(cl::join_demos(files, nullptr, kGoOn, m, error), error);
  if (m.views.size() != 2) return;
  cl::Timedemo t;
  CHECK_MSG(cl::open_demo(files[0].bytes, t.start, error), error);
  t.demo = t.start;
  cl::DemoScan scan = m.views[0].scan;
  const double at = m.length_s / 2;
  CHECK(cl::demo_seek(t, cl::line_at(m, 0, at), error) != cl::TimedemoStep::error);
  const int own = t.demo.state.player;
  const double then = t.demo.state.time;
  // The same level and models: the world drawn serves the other view too.
  CHECK_MSG(cl::take_view(m, 0, 1, at, t, scan, error) == cl::TimedemoStep::frame, error);
  CHECK(t.demo.state.player != own && t.demo.state.map == "halls");
  CHECK_MSG(std::abs(cl::match_at(m, 1, t.timeline.t) - at) < 0.1,
            std::to_string(cl::match_at(m, 1, t.timeline.t)) + " for " + std::to_string(at));
  CHECK(cl::take_view(m, 1, 0, at, t, scan, error) == cl::TimedemoStep::frame);
  CHECK_MSG(t.demo.state.player == own && std::abs(t.demo.state.time - then) < 0.1,
            std::to_string(t.demo.state.time) + " for " + std::to_string(then));
}

// The playback's frames until `done`, at 20 a second.
template <class Done>
void play(cl::DemoPlayback& p, cl::Timedemo& t, const cl::PlaybackInput& in, double& now,
          std::vector<std::string>& say, Done done) {
  std::string error;
  for (int i = 0; i < 4000 && !done(); i++) {
    now += 0.05;
    const cl::TimedemoStep s = cl::playback_step(p, t, in, 640, 480, 0.05, now, say, error);
    CHECK_MSG(s != cl::TimedemoStep::error, error);
    if (s == cl::TimedemoStep::end) return;
  }
}

TEST(jump_goes_from_player_to_player_and_the_match_goes_on_where_one_demo_ends) {
  std::vector<cl::TogetherFile> files = own_demos(cl::highlight_match());
  files.resize(2);
  files[0] = cut(files[0], 0, 0.6);  // the one picked stops early
  cl::Timedemo t;
  std::string error;
  CHECK_MSG(cl::open_demo(files[0].bytes, t.start, error), error);
  t.demo = t.start;
  t.name = files[0].name;
  t.active = t.paced = true;
  cl::DemoPlayback p;
  CHECK_MSG(cl::playback_begin(p, t, error), error);
  p.replays.view.settings.replays = 0;
  cl::together_begin(p.together, t, {files[1]});
  std::vector<std::string> say;
  double now = 0;
  p.paused = true;  // while the other is read, however long that takes
  while (p.together.match == nullptr && p.together.job != nullptr && say.empty())
    play(p, t, {}, now, say, [&, n = 0]() mutable { return n++ > 0; });
  CHECK_MSG(p.together.match != nullptr, say.empty() ? "" : say.back());
  if (p.together.match == nullptr) return;
  const double length = p.together.match->length_s;
  CHECK(length > p.scan.length_s * 1.4);
  p.paused = false;
  const uint32_t jumps = p.jumps;
  cl::PlaybackInput jump;
  jump.jump = true;
  const auto once = [&] { return [n = 0]() mutable { return n++ > 0; }; };
  play(p, t, jump, now, say, once());
  CHECK(p.together.on == 1 && p.jumps > jumps);
  play(p, t, jump, now, say, once());
  CHECK(p.together.on == 0);
  // Late in the match only the second has a demo: a seek there is watched in it, and jump stays.
  p.seek_ask = length * 0.8;
  play(p, t, {}, now, say, once());
  CHECK(p.together.on == 1);
  CHECK_MSG(std::abs(cl::playback_now(p, t) - length * 0.8) < 0.2,
            std::to_string(cl::playback_now(p, t)));
  play(p, t, jump, now, say, once());
  CHECK(p.together.on == 1 && say.back().starts_with("No other player's demo"));
  // Back in the first, just before it ends: the match goes on in the second's.
  p.seek_ask = length * 0.55;
  p.together.player_ask = cl::player_at(*p.together.match, 0, 1);
  play(p, t, {}, now, say, once());
  play(p, t, {}, now, say, [&] { return p.together.on == 1; });
  CHECK(p.together.on == 1 && cl::playback_now(p, t) > length * 0.5);
}

TEST(a_merged_series_plays_its_views_as_one_and_what_is_no_part_of_it_is_left_out) {
  const std::vector<cl::TogetherFile> files = own_demos(cl::highlight_match());
  std::vector<rp::MergeInput> inputs;
  inputs.reserve(files.size());
  for (const cl::TogetherFile& f : files) inputs.push_back({f.name, f.bytes});
  std::vector<uint8_t> series;
  rp::MergedViews merged;
  std::string error;
  CHECK_MSG(
      rp::merge_views(inputs, shooters_edge::cli::se_view_readers(), {}, "", series, merged, error),
      error);
  cl::Demo d;
  CHECK_MSG(cl::open_demo(series, d, error), error);
  CHECK(d.series != nullptr && d.series->views());
  CHECK(cl::demo_series_next(d, error) == 0);  // the other views are no recordings after it

  // A demo of the next map follows the match; a file that is no demo is left out, and named.
  std::vector<cl::TogetherFile> mixed{
      files[0], files[1], own_demos(cl::highlight_match("yard"))[0], {"notes.txt", {'h', 'i'}}};
  cl::Together m;
  CHECK_MSG(cl::join_demos(mixed, nullptr, kGoOn, m, error), error);
  CHECK(cl::next_view(m, 0, 1) == 1 && cl::next_view(m, 1, 1) == 0);
  CHECK(m.levels.size() == 2 && m.levels[0].map == "halls" && m.levels[1].map == "yard");
  double after = m.levels[1].from_s + 1;
  CHECK(cl::view_for(m, 0, after) == 2);
  CHECK(m.notes.size() == 1 && m.notes[0].starts_with("notes.txt is left out"));
}

}  // namespace

// A name clicked in DEMOS on a recording that has every player: the view goes to him as soon as he
// is in it, and a player chosen meanwhile stands.
TEST(a_multiviews_camera_goes_to_the_player_whose_name_was_clicked) {
  for (const bool another : {false, true}) {
    cl::Timedemo t;
    std::string error;
    CHECK_MSG(cl::open_demo(cl::write_multiview_match(cl::highlight_match()), t.start, error),
              error);
    t.demo = t.start;
    t.active = t.paced = true;
    cl::DemoPlayback p;
    CHECK_MSG(cl::playback_begin(p, t, error), error);
    p.replays.view.settings.replays = 0;
    std::vector<std::string> say;
    double now = 0;
    const auto frames = [&](int count) {
      play(p, t, {}, now, say, [&, n = 0]() mutable { return n++ >= count; });
    };
    frames(20);
    int slot = -1;
    const auto& names = t.demo.state.names;
    for (int i = 0; i < 32; i++)
      if (i != t.demo.state.player && !names[static_cast<size_t>(i)].empty()) slot = i;
    CHECK(slot >= 0);
    const int watched = t.demo.state.player;
    p.together.wanted = cl::player_name(names, slot);
    if (another) t.demo.track = watched;
    frames(20);
    CHECK_MSG(t.demo.state.player == (another ? watched : slot),
              std::to_string(t.demo.state.player) + " for " + std::to_string(slot));
    CHECK(p.together.wanted.empty());
  }
}

TEST(only_other_players_own_demos_are_joined) {
  const auto copy = [](const char* path, const char* who) {
    rp::RecordingFacts f;
    f.path = path, f.recorder = who;
    return f;
  };
  // The same player twice is one view; a recording of everybody is no part of a join.
  const std::vector<std::string> joined = cl::files_to_join(
      {copy("a", "ada"), copy("a2", "ada"), copy("all", ""), copy("b", "bob"), copy("b2", "bob")});
  CHECK(joined == std::vector<std::string>{"b"});
  CHECK(cl::files_to_join({copy("all", ""), copy("b", "bob")}).empty());
  CHECK(cl::files_to_join({}).empty());
}
