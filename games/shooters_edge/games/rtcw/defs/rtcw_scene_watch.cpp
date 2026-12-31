// A client watching a scene (rtcw_scene_watch.hpp).
//
// ge:summary Return to Castle Wolfenstein's scene watched by a client: begun, followed, ended
// ge:keywords rtcw camera cutscene fade client
// ge:skill camera shooter
// ge:test tests/rtcw_camera_path_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_scene_watch.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

namespace ge::classic {

namespace {

// Out of the scene: black now, and up again `after` later.
void leaves(RtcwSceneWatch& w, int32_t now, int32_t after, int32_t over) {
  w.on = false;
  w.words.emplace_back("stopCamera");
  w.fades.push_back({.to_black = true, .at_ms = now, .over_ms = 0});
  w.fades.push_back({.to_black = false, .at_ms = now + after, .over_ms = over});
}

}  // namespace

bool rtcw_scene_starts(RtcwSceneWatch& w, std::string_view text, bool black, int32_t now_ms,
                       std::string& error) {
  if (text.empty()) error = "the game's files hold no such camera";
  w.on = !text.empty() && rtcw_camera_read(text, w.path, error);
  w.began_ms = now_ms;
  w.faded = 0;
  w.words.emplace_back(w.on ? "startCamera" : "stopCamera");
  if (black || !w.on) w.fades.push_back({.to_black = w.on, .at_ms = now_ms, .over_ms = 0});
  return w.on;
}

void rtcw_scene_stops(RtcwSceneWatch& w, int32_t now_ms) {
  constexpr int32_t kAfterMs = 500, kOverMs = 2000;
  leaves(w, now_ms, kAfterMs, kOverMs);
}

bool rtcw_scene_frame(RtcwSceneWatch& w, int32_t now_ms, RtcwCameraView& view) {
  constexpr int32_t kAfterMs = 200, kOverMs = 1500;
  if (!w.on) return false;
  const int32_t ms = std::max(now_ms - w.began_ms, 0);
  if (rtcw_camera_ends(w.path, ms)) {
    leaves(w, now_ms, kAfterMs, kOverMs);
    return false;
  }
  for (; w.faded < w.path.fades.size() && w.path.fades[w.faded].at_ms <= ms; ++w.faded) {
    w.fades.push_back(w.path.fades[w.faded]);
    w.fades.back().at_ms = now_ms;
  }
  view = rtcw_camera_view(w.path, ms);
  std::array<char, 96> text{};
  std::snprintf(text.data(), text.size(), "setCameraOrigin %f %f %f", double(view.at.x),
                double(view.at.y), double(view.at.z));
  w.words.emplace_back(text.data());
  return true;
}

}  // namespace ge::classic
