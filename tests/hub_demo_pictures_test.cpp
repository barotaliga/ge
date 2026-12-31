// engine/hub/demo_pictures.hpp: the pictures inside a kept demo. The row lists them, the closing
// scores' one is named only to who asks for the scores and stays folded on the pages, each is
// served as a JPEG of the hub's own making, and a name that is no picture's is answered 404.
//
// ge:summary Test: a demo's own pictures on the hub: the row, the served JPEG, the demo's page
// ge:keywords test hub demo pictures jpeg re-encode archive thumbnail
// ge:skill net testing
#include "hub/demo_pictures.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "capture/jpeg.hpp"
#include "check.hpp"
#include "hub/pages.hpp"
#include "hub/watch.hpp"
#include "replay/pictures.hpp"
#include "replay/stream.hpp"
#include "temp_dir.hpp"

using namespace ge::hub;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

gr::Picture picture(int64_t ms, std::string_view kind, std::string_view text, uint8_t shade) {
  const ge::lab::Picture drawn{960, 540, std::vector<uint8_t>(size_t{960} * 540 * 4, shade)};
  return gr::make_picture(drawn, ms, 0, kind, text);
}

std::vector<uint8_t> demo(const std::vector<gr::Picture>& pictures) {
  gr::StreamHeader h;
  h.game = "test_game";
  h.meta = {{"map", "tower"}, {"mode", "duel"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  gr::stream_finish(w, {{"duration_ms", "600000"}});
  std::string error;
  CHECK_MSG(gr::put_pictures(out, pictures, error), error);
  return out;
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

}  // namespace

TEST(a_demos_own_pictures_are_listed_served_and_shown) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-demo-pictures";
  ge::test::clear_dir(dir);
  Archive a;
  std::string error;
  CHECK_MSG(archive_open(a, dir.string(), error), error);
  // The second one's bytes start as a JPEG and are none: a stranger's file.
  gr::Picture broken = picture(5'000, gr::kPictureMoment, "broken", 9);
  broken.bytes.resize(40);
  const std::vector<gr::Picture> all{picture(600'000, gr::kPictureResult, "", 200), broken,
                                     picture(286'000, gr::kPictureMoment, "the <b>flag", 60)};
  DemoRow row;
  CHECK(archive_add(a, demo(all), 1, {}, error, &row) == AddResult::added);
  CHECK(row.pictures.size() == 3 && row.pictures[0].result && !row.pictures[2].result);

  // Opened again from the disk, the row still has them.
  Archive again;
  CHECK(archive_open(again, dir.string(), error) && again.rows.size() == 1 &&
        again.rows[0].pictures.size() == 3);

  Answer out;
  const std::string path = picture_path(row, 2);
  CHECK(archive_answer(&a, path, 0, out) && out.code == 200 && out.type == "image/jpeg");
  CHECK(out.max_age_s > 86400);
  const std::vector<uint8_t> bytes(out.body.begin(), out.body.end());
  const std::optional<ge::lab::Picture> got = ge::capture::decode_jpeg(bytes, error);
  CHECK(got && got->width == 480 && got->height == 270);
  CHECK(got && got->rgba[0] > 50 && got->rgba[0] < 70);
  for (const std::string& bad :
       {picture_path(row, 1), picture_path(row, 3),
        "/d/" + row.sha.substr(0, 3) + "/" + row.sha + "-x.jpg",
        "/d/" + row.sha.substr(0, 3) + "/" + row.sha + "-.jpg", "/d/abc/" + row.sha + "-2.jpg",
        "/d/" + row.sha.substr(0, 3) + "/" + row.sha + ".jpg"})
    CHECK_MSG(archive_answer(&a, bad, 0, out) && out.code == 404, bad);

  // The scores' picture is told only to who asks for the scores.
  CHECK(archive_answer(&a, "/v1/demos", 0, out) && !has(out.body, "\"kind\":\"result\""));
  CHECK(has(out.body, path));
  CHECK(archive_answer(&a, "/v1/demos?scores=1", 0, out) && has(out.body, "\"kind\":\"result\""));

  HubSpec spec;
  spec.game = "Test Game";
  spec.id = "test_game";
  Site site;
  site.archive = &a;
  CHECK(watch_answer(Poller{}, spec, "/demo/" + row.sha, 0, site, out) && out.code == 200);
  CHECK(has(out.body, "src=\"" + path + "\" width=\"480\" height=\"270\""));
  CHECK(has(out.body, "4:46 · the &lt;b&gt;flag") && !has(out.body, "<b>flag"));
  CHECK(out.body.find(picture_path(row, 0)) > out.body.find("<summary>closing scores"));
  CHECK(pictures_html(DemoRow{}).empty());
  ge::test::clear_dir(dir);
}
