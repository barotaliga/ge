// A SCENE CAMERA'S PATH: what a `cameras/<name>.camera` file of a Return to Castle Wolfenstein
// single player level says, and where the camera is, where it looks and how wide at any moment of
// it. Pure: a moment is worked out from the path alone, so two watchers at different frame rates
// see the same scene. Who starts one and what the game does meanwhile is server/rtcw_game_camera.
//
// THE FILE is words and braces (kits/gen3/words.hpp): `time` in seconds; one `camera_<kind>`, the
// camera's own way; `target_<kind>`s, the places it may look at; `event`s (a kind, a text, a time
// in milliseconds); and `fov`. A way is `Fixed` (one place), `Interpolated` (a straight line) or
// `Spline` (a uniform cubic through its control points, cut into short straight steps).
//
// HOW FAST. A way is run at one speed, its length over its own time. A feathered camera gathers
// speed over its first second and loses it over its last; one that waits slows down over the second
// before, stands, and gathers speed again, and the scene is as much longer. The place looked at
// changes at a `target` event, and its way is then run in the time until the next one. (The file
// lists speeds too; they are the editor's leavings and count for nothing.)
//
// HOW LONG. The scene ends at the first whole second past its length, so one of 7 s runs for 8.
//
// ge:summary Return to Castle Wolfenstein's scene cameras: a .camera file read, and the view at a
// ge:summary moment of it (place, angles, field of view), its fades and its end
// ge:keywords rtcw camera cutscene scene spline path cinematic target feather fov fade letterbox
// ge:keywords rtcw_camera_read rtcw_camera_view rtcw_camera_ends
// ge:skill camera shooter
// ge:test tests/rtcw_camera_path_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::classic {

// One way, as its corners: a single one stands still.
struct RtcwCameraWay {
  std::string name;
  std::vector<ge::shooter::Vec3f> corners;
  float length = 0;
  int32_t time_ms = 0;  // how long it is run in
};

// The camera's speed goes from one share of its own to another over a while.
struct RtcwCameraRamp {
  float from = 0, to = 0;
  int32_t at_ms = 0, over_ms = 0;
};

struct RtcwCameraTurn {  // from `at_ms` the camera looks at `target`, run in `over_ms`
  int32_t target = 0;
  int32_t at_ms = 0, over_ms = 0;
};
struct RtcwCameraZoom {
  float fov = 0;
  int32_t at_ms = 0, over_ms = 0;
};
struct RtcwCameraFade {
  bool to_black = false;
  int32_t at_ms = 0, over_ms = 0;
};

struct RtcwCameraPath {
  RtcwCameraWay way;
  std::vector<RtcwCameraWay> targets;
  std::vector<RtcwCameraRamp> ramps;
  std::vector<RtcwCameraTurn> turns;
  std::vector<RtcwCameraZoom> zooms;
  std::vector<RtcwCameraFade> fades;
  float fov = 90;
  int32_t ends_ms = 0;
};

struct RtcwCameraView {
  ge::shooter::Vec3f at;
  ge::shooter::Vec3f angles;  // pitch (down is positive), yaw, roll 0
  float fov = 90;             // across the screen
};

// The path a file's text says; false, with `error` a person can act on, when it is damaged.
bool rtcw_camera_read(std::string_view text, RtcwCameraPath& path, std::string& error);

// The view `ms` after the scene began.
RtcwCameraView rtcw_camera_view(const RtcwCameraPath& path, int32_t ms);
inline bool rtcw_camera_ends(const RtcwCameraPath& path, int32_t ms) { return ms >= path.ends_ms; }

// The file a script's name for a camera means: `cameras/<name>.camera`, whatever its ending.
std::string rtcw_camera_file(std::string_view name);

}  // namespace ge::classic
