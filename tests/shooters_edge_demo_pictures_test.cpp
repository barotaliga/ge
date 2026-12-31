// The pictures of a demo's matches (games/shooters_edge/client/demos/demo_pictures.hpp): which
// demos a folder gives, what each picture's file is called, and the matches with their scores: a
// match played out, one the demo stops in, several in one file.
//
// ge:summary Tests: demos found in a folder, the pictures' names, each match with its own scores
// ge:keywords test demo-pictures pictures_asked picture_file read_pictured several-matches
// ge:skill shooter replay testing
#include "shooters_edge/client/demos/demo_pictures.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "lab/png.hpp"
#include "replay/series.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;
namespace rp = ge::replay;

namespace {

struct Folder {
  fs::path at = fs::temp_directory_path() / "se_demo_pictures_test";
  Folder() {
    fs::remove_all(at);
    fs::create_directories(at / "2024" / "may");
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(at, ec);
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  fs::path put(const fs::path& name, const std::vector<uint8_t>& bytes) const {
    CHECK(ge::lab::write_file((at / name).string(), bytes));
    return at / name;
  }
};

int64_t scores(const rp::RecordingFacts& f) {
  int64_t all = 0;
  for (const rp::RecordedPlayer& p : f.players)
    if (p.score != rp::kNoFigure) all += p.score;
  return all;
}

}  // namespace

TEST(a_folder_gives_every_demo_below_it_and_nothing_else) {
  const Folder f;
  const std::vector<uint8_t> any = {1, 2, 3};
  f.put("b.mvd", any);
  f.put("a.qwd", any);
  f.put("notes.txt", any);
  f.put("b.mvd.json", any);
  f.put(fs::path("2024") / "may" / "night.geds", any);
  std::vector<cl::PicturedDemo> asked;
  std::string error;
  CHECK_MSG(cl::pictures_asked(f.at, {}, asked, error), error);
  CHECK_MSG(asked.size() == 3, std::to_string(asked.size()));
  CHECK(cl::picture_file(asked[1], 0, 1, ".jpg") == f.at / "a.qwd.jpg");
  CHECK(cl::picture_file(asked[2], 1, 3, ".png") == f.at / "b.mvd-2.png");
  // Elsewhere, the sub-folders are kept.
  asked.clear();
  CHECK(cl::pictures_asked(f.at, f.at / "out", asked, error));
  CHECK(cl::picture_file(asked[0], 0, 1, ".jpg") ==
        f.at / "out" / "2024" / "may" / "night.geds.jpg");
  asked.clear();
  CHECK(!cl::pictures_asked(f.at / "none", {}, asked, error) && !error.empty());
}

TEST(every_games_recording_is_read_and_one_with_no_match_says_so) {
  const Folder f;
  for (const cl::ClientModule* m : cl::client_modules()) {
    if (m->sample_recording == nullptr) continue;
    const std::string id(m->id);
    std::vector<uint8_t> ged;
    std::string error;
    CHECK_MSG(cl::pack_demo(m->sample_recording(), ged, error), id);
    std::vector<rp::RecordingFacts> matches;  // two who walk about for a second play no match
    CHECK_MSG(!cl::read_pictured(f.put(id + ".ged", ged), matches, error), id);
    CHECK_MSG(matches.empty() && error == "no match is played in it", id);
  }
}

TEST(a_demo_that_stops_early_has_the_scores_as_they_stood) {
  const Folder f;
  const std::vector<uint8_t> whole = cl::write_multiview_match(cl::highlight_match());
  std::vector<uint8_t> half = whole;
  half.resize(half.size() * 3 / 5);
  std::vector<rp::RecordingFacts> all, some;
  std::string error;
  CHECK_MSG(cl::read_pictured(f.put("whole.mvd", whole), all, error), error);
  CHECK_MSG(cl::read_pictured(f.put("half.mvd", half), some, error), error);
  CHECK(all.size() == 1 && some.size() == 1);
  CHECK(some[0].map == all[0].map && some[0].players.size() == all[0].players.size());
  CHECK_MSG(scores(some[0]) > 0 && scores(some[0]) < scores(all[0]),
            std::to_string(scores(some[0])) + " of " + std::to_string(scores(all[0])));
  CHECK(some[0].duration_ms < all[0].duration_ms);
}

TEST(several_matches_in_one_file_are_each_told) {
  const Folder f;
  std::vector<uint8_t> ged, series;
  std::string error;
  CHECK_MSG(cl::pack_demo(cl::write_multiview_match(cl::highlight_match()), ged, error), error);
  rp::series_begin(series, {});
  for (const char* name : {"one", "two", "three"})
    CHECK_MSG(rp::series_add(series, name, ged, error), error);
  std::vector<rp::RecordingFacts> matches;
  CHECK_MSG(cl::read_pictured(f.put("night.geds", series), matches, error), error);
  CHECK_MSG(matches.size() == 3, std::to_string(matches.size()));
}

TEST(what_is_no_demo_is_said_and_nobody_draws_nothing) {
  const Folder f;
  std::vector<rp::RecordingFacts> matches;
  std::string error;
  CHECK(!cl::read_pictured(f.put("junk.mvd", {9, 9, 9, 9}), matches, error));
  CHECK(!error.empty() && matches.empty());
  const cl::SearchPath none;
  const cl::MatchBoards boards(cl::home_adapter(), none);
  ge::ui::Image picture;
  picture.width = picture.height = 8;
  picture.rgba.assign(size_t{8} * 8 * 4, 7);
  CHECK(!boards.draw({}, picture));
  CHECK(std::ranges::all_of(picture.rgba, [](uint8_t v) { return v == 7; }));
}
