// Tests the pictures a recording carries on the recordings page: read beside the page and shown
// under the scores, a moment's played from a little before it, the closing scores' opening the
// board; out of a packed recording and a series; none where there are none, or the file lies about
// them.
//
// ge:summary Tests the recordings page's pictures: shelf, packed, series, click on a moment
// ge:keywords test recordings-page demos-page pictures picture-shelf moment result-picture click
// ge:skill ui replay testing
#include "replay/recordings_page.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "replay/pictures.hpp"
#include "replay/series.hpp"
#include "temp_dir.hpp"
#include "vfs/zstd.hpp"

using namespace ge::replay;
namespace fs = std::filesystem;

namespace {

// An empty directory of this test's own.
fs::path shown_dir(const char* name) {
  const fs::path dir = fs::temp_directory_path() / name;
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  return dir;
}

Picture picture(int64_t time_ms, std::string_view kind, uint8_t shade) {
  ge::lab::Picture p{960, 540, std::vector<uint8_t>(size_t{960} * 540 * 4, shade)};
  return make_picture(p, time_ms, 0, kind, "three in a row");
}

std::vector<uint8_t> ged(const std::vector<Picture>& pictures) {
  std::vector<uint8_t> file;
  StreamWriter w;
  StreamHeader h;
  h.game = "sample";
  stream_begin(w, h, file);
  stream_finish(w, {});
  std::string error;
  CHECK_MSG(put_pictures(file, pictures, error), error);
  return file;
}

std::string put(const fs::path& p, const std::vector<uint8_t>& b) {
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  return p.string();
}

const std::vector<Picture> kAll{picture(600'000, kPictureResult, 200),
                                picture(400'000, kPictureMoment, 60),
                                picture(3'000, kPictureMoment, 90)};

}  // namespace

TEST(pictures_come_out_of_every_kind_of_file) {
  const fs::path dir = shown_dir("ge_shown_pictures");
  ShownPictures s = read_shown_pictures(put(dir / "a.ged", ged(kAll)));
  CHECK(s.result && s.result->time_ms == 600'000 && s.result->image.width == 480);
  CHECK(s.moments.size() == 2 && s.moments[0].time_ms == 3'000);  // by their time
  s = read_shown_pictures(put(dir / "a.ged.zst", ge::vfs::zstd_pack(ged(kAll))));
  CHECK(s.result && s.moments.size() == 2);
  std::vector<uint8_t> series;
  std::string error;
  series_begin(series, {});
  CHECK(series_add(series, "one", ged(kAll), error) && series_add(series, "two", ged({}), error));
  s = read_shown_pictures(put(dir / "a.geds", series));
  CHECK(s.result && s.moments.empty());  // a moment's time is its own recording's
  CHECK(read_shown_pictures(put(dir / "none.ged", ged({}))).empty());
  CHECK(read_shown_pictures(put(dir / "words.txt", std::vector<uint8_t>(90, 'x'))).empty());
  CHECK(read_shown_pictures((dir / "gone.ged").string()).empty());
}

TEST(a_click_on_a_moment_plays_from_before_it) {
  const fs::path dir = shown_dir("ge_page_pictures");
  const std::string path = put(dir / "a.ged", ged(kAll));
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {dir.string()}, .folders = ""};
  add_library_settings(con, settings);
  library.set_extensions({".ged"});
  library.set_reader(
      [](const std::string& p, RecordingFacts& out, std::string&) {
        out.path = p;
        out.name = "a.ged";
        out.map = "map1";
        for (const char* const who : {"ada", "bob"}) {
          RecordedPlayer r;
          r.name = who;
          r.score = 9;
          out.players.push_back(r);
        }
        return true;
      },
      "1");
  library.set_settling(0);
  library.set_folders({dir.string()});
  library.run_now();
  RecordingsPage page;
  page.add_settings(con.cvars());
  page.open({.library = &library, .settings = &settings, .cvars = &con.cvars()});
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
  while (page.pictures() == nullptr && std::chrono::steady_clock::now() < until)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  CHECK(page.pictures() != nullptr && page.pictures()->moments.size() == 2);
  ge::ui::DrawList out;
  out.begin(1280, 720);
  page.draw(out, ge::ui::MenuStyle{});
  CHECK_MSG(page.problems().empty(), page.problems().empty() ? "" : page.problems()[0]);

  // Down the panel's left edge and right edge until a picture is under the pointer.
  const auto point = [&](float x, int wanted) {
    RecordingsInput in;
    in.pointer_moved = true;
    for (in.pointer = {x, 0}; in.pointer.y < 720 && page.lit_moment() != wanted; in.pointer.y += 4)
      page.input(in);
    CHECK(page.lit_moment() == wanted);
    return in.pointer;
  };
  RecordingsInput click;
  click.click = true;
  click.pointer = point(840, 0);
  CHECK(page.foot() == "Click to watch 0:03: three in a row");
  click.pointer.y -= 2;
  CHECK(page.input(click) == RecordingsResult::play && page.start().from_ms == 0);
  CHECK(page.chosen().path == path);
  click.pointer = point(1030, 1);
  CHECK(page.input(click) == RecordingsResult::play && page.start().from_ms == 395'000);
  // Over the closing scores no moment is lit, and a click opens the board as it always did.
  click.pointer.y -= 60;
  page.draw(out, ge::ui::MenuStyle{});
  CHECK(page.input(click) == RecordingsResult::none && page.view() == RecordingsView::board);
}
