// The pictures put inside a recording (games/shooters_edge/client/demos/demo_own_pictures.hpp):
// which moments are picked, where each picture says it is of, and that the recording is otherwise
// what it was; a series' recordings each with their own.
//
// ge:summary Tests: a match's moments picked, pictures put into a .ged and a .geds, kept, made anew
// ge:keywords test own-pictures embed_pictures plan_pictures moments result series picture-jobs
// ge:skill shooter replay testing
#include "shooters_edge/client/demos/demo_own_pictures.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/read_file.hpp"
#include "lab/png.hpp"
#include "replay/pictures.hpp"
#include "replay/series.hpp"
#include "shooters_edge/client/demos/demo_moment_sight.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/picture_jobs.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;
namespace rp = ge::replay;
namespace md = ge::replay::metadata;
using State = cl::EmbedResult::State;

namespace {

struct Folder {
  fs::path at = fs::temp_directory_path() / "se_demo_own_pictures_test";
  Folder() {
    fs::remove_all(at);
    fs::create_directories(at);
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(at, ec);
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  fs::path put(const std::string& name, const std::vector<uint8_t>& bytes) const {
    CHECK(ge::lab::write_file((at / name).string(), bytes));
    return at / name;
  }
};

rp::Highlight moment(double at_s, double score, int slot, const std::string& text) {
  rp::Highlight h = rp::highlight_at(at_s, 1, slot, text);
  h.score = score;
  h.beats = {at_s - 1, at_s};
  return h;
}

md::Demo two_matches() {
  md::Demo d;
  md::Match a, b;
  a.start_ms = 10'000, a.end_ms = 100'000;
  b.start_ms = 200'000, b.duration_ms = 50'000;
  d.matches = std::vector<md::Match>{a, b};
  return d;
}

std::vector<uint8_t> recording() {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(cl::pack_demo(cl::write_multiview_match(cl::highlight_match()), out, error), error);
  return out;
}

// Pictures of one colour each, and what was asked.
struct Painter {
  int results = 0, moments = 0;
  cl::PictureHands hands() {
    return {.find =
                [](const fs::path& file, const rp::RecordingFacts&) {
                  CHECK(fs::exists(file));
                  rp::Highlights h;
                  h.list.push_back(moment(5, 5, 1, "bravo: 2 kills"));
                  return h;
                },
            .result =
                [this](const rp::RecordingFacts& f, ge::lab::Picture& out, std::string&) {
                  CHECK(!f.map.empty() && !f.players.empty());
                  results++;
                  out = ge::lab::create_picture(1280, 720, {200, 0, 0, 255});
                  return true;
                },
            .moment =
                [this](const fs::path& file, const rp::RecordingFacts&,
                       const cl::PlannedPicture& of, ge::lab::Picture& out, std::string&) {
                  CHECK(fs::exists(file) && of.slot == 1);
                  moments++;
                  out = ge::lab::create_picture(1280, 720, {0, 200, 0, 255});
                  return true;
                }};
  }
};

std::vector<uint8_t> bytes_of(const fs::path& p) {
  std::vector<uint8_t> out;
  CHECK(ge::core::read_file(p.string(), out));
  return out;
}

}  // namespace

TEST(each_match_has_its_best_moments_apart_from_each_other_and_its_result) {
  rp::Highlights found;
  found.list = {moment(5, 99, 0, "before the match"),
                moment(20, 1, 0, "least"),
                moment(40, 3, 1, "third"),
                moment(45, 2, 1, "too near the third"),
                moment(60, 5, 2, "best"),
                moment(80, 4, 3, "second"),
                moment(150, 99, 0, "between them"),
                moment(210, 1, 4, "the other match's")};
  const std::vector<cl::PlannedPicture> plan = cl::plan_pictures(two_matches(), found);
  CHECK(plan.size() == 6);
  CHECK(plan[0].text == "third" && plan[1].text == "best" && plan[2].text == "second");
  CHECK(plan[1].slot == 2 && plan[1].match == 0 && !plan[1].result);
  CHECK(plan[1].at_s == 60);  // its last beat
  CHECK(plan[3].result && plan[3].match == 0 && plan[3].at_s == 100);
  CHECK(plan[4].text == "the other match's" && plan[4].match == 1);
  CHECK(plan[5].result && plan[5].at_s == 250);
}

// Player 0 stands at the middle looking along +x and turns to +y at 10 s; player 1, `off` units
// along +x, dies at 10 s by his hand.
cl::DemoScan a_kill(float off) {
  cl::DemoScan s;
  s.tracked = 5;
  for (int i = 0; i <= 100; i++) {
    const double t = 9 + i * 0.02;
    s.tracks[0].push_back({.t = t, .origin = {}, .yaw = t < 9.99 ? 0.0F : 90.0F});
    s.tracks[1].push_back({.t = t, .origin = {off, 0, 0}});
  }
  cl::DemoKill k;
  k.t = 10, k.killer = 0, k.victim = 1, k.victim_at = {off, 0, 0};
  s.kills.push_back(k);
  return s;
}

TEST(a_moment_is_taken_when_its_victim_is_in_view) {
  const auto clear = [](const ge::shooter::Vec3f&, const ge::shooter::Vec3f&) { return true; };
  const auto wall = [](const ge::shooter::Vec3f&, const ge::shooter::Vec3f&) { return false; };
  const cl::DemoScan near = a_kill(300);
  // He had turned away when the blow fell: the instant is the last one he still looked.
  const std::optional<cl::SeenKill> seen = cl::kill_seen(near, near.kills[0], clear);
  CHECK(seen && seen->at_s < 10 && seen->at_s > 9.9 && std::abs(seen->distance - 300) < 2);
  CHECK(!cl::kill_seen(near, near.kills[0], wall));
  const cl::DemoScan far = a_kill(3000);
  CHECK(!cl::kill_seen(far, far.kills[0], clear));

  rp::Highlights found;
  found.list = {moment(10, 4, 0, "his"), moment(10, 9, 2, "another's")};
  const rp::Highlights kept = cl::seen_moments(near, found, clear);
  CHECK(kept.list.size() == 1 && kept.list[0].text == "his");
  CHECK(kept.list[0].beats.size() == 1 && seen && kept.list[0].beats[0] == seen->at_s);
  CHECK(kept.list[0].score < 4);
}

TEST(a_recording_has_its_pictures_and_is_otherwise_what_it_was) {
  const Folder f;
  const std::vector<uint8_t> was = recording();
  const fs::path file = f.put("duel.ged", was);
  const fs::file_time_type day = fs::last_write_time(file) - std::chrono::hours(48);
  fs::last_write_time(file, day);
  Painter p;
  cl::EmbedResult r = cl::embed_pictures(file, false, p.hands());
  CHECK(r.state == State::made && r.pictures == 2 && r.why.empty());
  CHECK(fs::last_write_time(file) == day);
  const std::vector<rp::Picture> in = rp::pictures_of_file(file);
  CHECK(in.size() == 2);
  CHECK(in[0].kind == rp::kPictureMoment && in[0].text == "bravo: 2 kills" && in[0].match == 0);
  CHECK(in[0].time_ms == 5000);
  CHECK(in[1].kind == rp::kPictureResult && in[1].width == 480 && in[1].height == 270);
  std::vector<uint8_t> a, b;
  std::string error;
  CHECK(cl::unpack_demo(was, a, error) && cl::unpack_demo(bytes_of(file), b, error));
  CHECK(a == b);

  // There already: left alone, or made anew.
  r = cl::embed_pictures(file, false, p.hands());
  CHECK(r.state == State::kept && p.results == 1 && p.moments == 1);
  r = cl::embed_pictures(file, true, p.hands());
  CHECK(r.state == State::made && p.results == 2 && rp::pictures_of_file(file).size() == 2);
}

TEST(a_series_recordings_each_have_their_own) {
  const Folder f;
  const std::vector<uint8_t> one = recording();
  const std::vector<rp::SeriesPart> parts = {{"one", one}, {"two", one}};
  std::vector<uint8_t> whole;
  std::string error;
  CHECK(rp::series_merge(parts, {{"title", "an evening"}}, whole, error));
  const fs::path file = f.put("evening.geds", whole);
  Painter p;
  const cl::EmbedResult r = cl::embed_pictures(file, false, p.hands());
  CHECK(r.state == State::made && r.pictures == 4);
  const std::vector<uint8_t> now = bytes_of(file);
  rp::SeriesView s;
  CHECK(rp::read_series(now, s, error) && s.cut.empty());
  CHECK(s.entries.size() == 2 && s.entries[1].name == "two");
  CHECK(rp::meta_get(s.meta, "title") == "an evening");
  for (const rp::SeriesEntry& e : s.entries) CHECK(rp::pictures_of(e.bytes).size() == 2);
}

TEST(what_has_no_place_for_them_is_left_as_it_is) {
  const Folder f;
  const std::vector<uint8_t> was = cl::write_multiview_match(cl::highlight_match());
  const fs::path file = f.put("duel.mvd", was);
  Painter p;
  CHECK(cl::embed_pictures(file, false, p.hands()).state == State::other);
  CHECK(bytes_of(file) == was && p.results == 0);
  // No picture came of it: the file is not written.
  const fs::path ged = f.put("duel.ged", recording());
  const std::vector<uint8_t> before = bytes_of(ged);
  cl::PictureHands none = p.hands();
  none.find = nullptr;
  none.result = [](const rp::RecordingFacts&, ge::lab::Picture&, std::string&) { return false; };
  CHECK(cl::embed_pictures(ged, false, none).state == State::nothing);
  CHECK(bytes_of(ged) == before);
}

TEST(only_recordings_of_ours_wait_for_pictures) {
  cl::PictureJobs jobs;
  jobs.add("/demos/a.qwd");
  jobs.add("/demos/a.geds");
  jobs.add("/demos/a.geds");
  jobs.add("/demos/b.ged");
  CHECK(jobs.waiting() == 2);
  CHECK(cl::picture_job("/demos/b.ged") ==
        std::vector<std::string>({"-demopictures", "/demos/b.ged", "-embed"}));
}
