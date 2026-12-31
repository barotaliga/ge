// A CLIENT WATCHING A SCENE: what the single player client of Return to Castle Wolfenstein does
// with the cameras its server sends it (server/rtcw_game_camera.hpp is the other side). The holder
// hands in the server's `startCam <name> <0|1>` and `stopCam`, and asks once a frame where to look
// from; what is to be told the server and what the screen fades to are left for it to take. Pure:
// the level's clock and the file's text come from the holder, so a window and a headless run watch
// alike.
//
// - **Begun**: the screen goes black at once when the script asked for that, and is letterboxed
//   as long as the scene lasts. A camera that cannot be had is told as ended, and nothing is seen.
// - **Ended by itself**: the screen is black, and comes up from 0.2 s later over 1.5 s.
// - **Called back**: black, and up from 0.5 s later over 2 s.
//
// ge:summary Return to Castle Wolfenstein's client watching a scene: the camera begun, followed and
// ge:summary ended, what the server is told, the screen's fades
// ge:keywords rtcw camera cutscene letterbox fade client scene-watch
// ge:keywords rtcw_scene_starts rtcw_scene_stops rtcw_scene_frame
// ge:skill camera shooter
// ge:test tests/rtcw_camera_path_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_camera_path.hpp"

namespace ge::classic {

struct RtcwSceneWatch {
  RtcwCameraPath path;
  bool on = false;  // the view is the camera's, letterboxed, with no weapon and no readouts
  int32_t began_ms = 0;
  size_t faded = 0;                // the path's fades already begun
  std::vector<std::string> words;  // to be typed to the server, in order
  // In order, each from its `at_ms` (the level's clock) on; an `over_ms` of 0 is at once.
  std::vector<RtcwCameraFade> fades;
};

// The server's word that a scene begins. `text` holds what rtcw_camera_file names and may be empty:
// the packs lack some. A refused one leaves why in `error`.
bool rtcw_scene_starts(RtcwSceneWatch& w, std::string_view text, bool black, int32_t now_ms,
                       std::string& error);
// The server calls the scene back.
void rtcw_scene_stops(RtcwSceneWatch& w, int32_t now_ms);
// Each frame drawn: fills `view` and answers true for as long as a scene plays.
bool rtcw_scene_frame(RtcwSceneWatch& w, int32_t now_ms, RtcwCameraView& view);

}  // namespace ge::classic
