// A Return to Castle Wolfenstein scene camera (games/rtcw/defs/rtcw_camera_path.hpp) and the client
// that watches through it (rtcw_scene_watch.hpp), on small paths written here.
//
// ge:summary Tests: Return to Castle Wolfenstein's camera files read, their views, a scene watched
// ge:keywords rtcw camera cutscene spline path target feather wait fov fade client test
// ge:skill camera shooter testing
#include <cmath>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_camera_path.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_scene_watch.hpp"

namespace {

namespace gc = ge::classic;

// Four seconds along 400 units, looking 100 to the side; `more` stands among the events.
std::string line(std::string_view more, std::string_view fov = "60") {
  return "cameraPathDef {\n time 4.0\n camera_Interpolated {\n  time 4000\n  type 1\n"
         "  name position\n  baseVelocity 7\n  startPos ( 0 0 50 )\n  endPos ( 400 0 50 )\n }\n"
         " target_Fixed {\n  time 4000\n  type 0\n  name \n  baseVelocity 0\n  Pos ( 0 100 50)\n"
         " }\n" +
         std::string(more) + " fov {\n  fov " + std::string(fov) +
         "\n  startFOV 1\n  endFOV 2\n  time 0\n }\n}\n";
}
std::string event(int type, std::string_view param, int ms) {
  return " event {\n  type " + std::to_string(type) + "\n  param \"" + std::string(param) +
         "\"\n  time " + std::to_string(ms) + "\n }\n";
}
gc::RtcwCameraPath read(const std::string& text) {
  gc::RtcwCameraPath path;
  std::string error;
  CHECK_MSG(gc::rtcw_camera_read(text, path, error), error);
  return path;
}
bool near(float a, float b, float by = 0.01f) { return std::fabs(a - b) <= by; }

}  // namespace

TEST(a_camera_runs_its_way_and_looks_at_its_target) {
  const gc::RtcwCameraPath p = read(line(event(4, "", 0)));
  const gc::RtcwCameraView begins = gc::rtcw_camera_view(p, 0);
  CHECK(near(begins.at.x, 0) && near(begins.at.z, 50));
  CHECK(near(begins.angles.y, 90) && near(begins.fov, 60));
  const gc::RtcwCameraView later = gc::rtcw_camera_view(p, 1000);
  CHECK(near(later.at.x, 100) && near(later.angles.y, 135));
  // It stands at the end of its way until the second is over.
  CHECK(near(gc::rtcw_camera_view(p, 4700).at.x, 400));
  CHECK(!gc::rtcw_camera_ends(p, 4999) && gc::rtcw_camera_ends(p, 5000));
}

TEST(a_camera_gathers_speed_and_waits) {
  const gc::RtcwCameraPath soft = read(line(event(13, "", 0)));
  CHECK(near(gc::rtcw_camera_view(soft, 1000).at.x, 50));
  CHECK(near(gc::rtcw_camera_view(soft, 2000).at.x, 150));
  CHECK(near(gc::rtcw_camera_view(soft, 4000).at.x, 300));

  // At 2 s it stands for 3: slowing from 1 s on, as fast again a second after.
  const gc::RtcwCameraPath waits = read(line(event(1, "3", 2000)));
  CHECK(near(gc::rtcw_camera_view(waits, 2000).at.x, 150));
  CHECK(near(gc::rtcw_camera_view(waits, 5000).at.x, 150));
  CHECK(near(gc::rtcw_camera_view(waits, 6000).at.x, 200));
  CHECK(!gc::rtcw_camera_ends(waits, 7999) && gc::rtcw_camera_ends(waits, 8000));
}

TEST(a_camera_widens_its_view_over_a_while) {
  const gc::RtcwCameraPath p = read(line(event(6, "80 2", 1000)));
  CHECK(near(gc::rtcw_camera_view(p, 900).fov, 60) && near(gc::rtcw_camera_view(p, 2000).fov, 70));
  CHECK(near(gc::rtcw_camera_view(p, 3500).fov, 80));
  // A change over no time never comes.
  CHECK(near(gc::rtcw_camera_view(read(line(event(6, "80 0", 1000))), 2000).fov, 60));
}

TEST(a_curve_goes_through_the_middle_of_its_points) {
  std::string text =
      "cameraPathDef {\n time 2\n camera_Spline {\n  time 2000\n  type 2\n"
      "  name position\n  target {\n   granularity 0.1\n";
  for (const char* at : {"0", "100", "200", "300", "400"})
    text += "   ( " + std::string(at) + " 0 0 )\n";
  const gc::RtcwCameraPath p = read(text + "  }\n }\n}\n");
  CHECK(near(gc::rtcw_camera_view(p, 0).at.x, 100, 0.1f));
  CHECK(near(gc::rtcw_camera_view(p, 1000).at.x, 200, 0.1f));
  CHECK(near(gc::rtcw_camera_view(p, 2000).at.x, 300, 0.1f));
}

TEST(a_camera_turns_to_another_target_by_name) {
  std::string text = line(event(4, "NEAR", 0) + event(4, "far", 2000) + event(4, "nobody", 3000));
  text.replace(text.find("name \n"), 6, "name near\n");
  text.insert(text.find(" event"),
              " target_Interpolated {\n  time 1\n  name far\n"
              "  startPos ( 200 -100 50 )\n  endPos ( 400 -100 50 )\n }\n");
  const gc::RtcwCameraPath p = read(text);
  CHECK(near(gc::rtcw_camera_view(p, 0).angles.y, 90));
  CHECK(near(gc::rtcw_camera_view(p, 2000).angles.y, 270));
  CHECK(gc::rtcw_camera_view(p, 3000).angles.y > 180);
}

TEST(a_damaged_camera_is_refused) {
  gc::RtcwCameraPath path;
  std::string error;
  for (const std::string_view bad :
       {"", "cameraPathDef {\n time 4\n}\n", "cameraPathDef {\n camera_Fixed {\n  pos ( 1 2",
        "cameraPathDef {\n camera_Fixed {\n  pos ( 1 2 3 4 )\n }\n}\n",
        "cameraPathDef {\n camera_Spline {\n  target {\n   ( 1 2 3 )\n  }\n }\n}\n"}) {
    error.clear();
    CHECK(!gc::rtcw_camera_read(bad, path, error));
    CHECK(error.starts_with("line "));
  }
  std::string fine = "cameraPathDef {\n camera_Spline {\n  target {\n   granularity 0\n";
  for (int n = 0; n < 4; ++n) fine += "   ( 1 2 3 )\n";
  CHECK(!gc::rtcw_camera_read(fine + "  }\n }\n}\n", path, error));
}

TEST(a_camera_is_named_whatever_its_ending) {
  CHECK(gc::rtcw_camera_file("cs1_01") == "cameras/cs1_01.camera");
  CHECK(gc::rtcw_camera_file("cs1_01.camera") == "cameras/cs1_01.camera");
}

TEST(a_client_watches_a_scene_to_its_end) {
  gc::RtcwSceneWatch w;
  gc::RtcwCameraView view;
  std::string error;
  CHECK(gc::rtcw_scene_starts(w, line(event(11, "0.5", 1000)), true, 7000, error));
  CHECK(w.words.size() == 1 && w.words[0] == "startCamera");
  CHECK(w.fades.size() == 1 && w.fades[0].to_black && w.fades[0].over_ms == 0);
  w.words.clear();
  w.fades.clear();
  CHECK(gc::rtcw_scene_frame(w, 8000, view) && near(view.at.x, 100));
  CHECK(w.words.size() == 1 && w.words[0] == "setCameraOrigin 100.000000 0.000000 50.000000");
  CHECK(w.fades.size() == 1 && w.fades[0].to_black && w.fades[0].over_ms == 500);
  CHECK(!gc::rtcw_scene_frame(w, 12000, view) && !w.on);
  CHECK(w.words.back() == "stopCamera" && !w.fades.back().to_black);
  CHECK(w.fades.back().at_ms == 12200 && w.fades.back().over_ms == 1500);
  CHECK(!gc::rtcw_scene_frame(w, 12050, view) && w.words.size() == 2);
}

TEST(a_scene_is_called_back_or_never_had) {
  gc::RtcwSceneWatch w;
  std::string error;
  CHECK(gc::rtcw_scene_starts(w, line(""), false, 0, error) && w.fades.empty());
  gc::rtcw_scene_stops(w, 2000);
  CHECK(!w.on && w.words.back() == "stopCamera" && w.fades.back().at_ms == 2500);

  gc::RtcwSceneWatch none;
  CHECK(!gc::rtcw_scene_starts(none, "", true, 0, error) && !none.on && !error.empty());
  CHECK(none.words.size() == 1 && none.words[0] == "stopCamera");
  CHECK(none.fades.size() == 1 && !none.fades[0].to_black);
}
