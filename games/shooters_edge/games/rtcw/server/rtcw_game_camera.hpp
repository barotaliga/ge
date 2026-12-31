// A SCENE WATCHED THROUGH A CAMERA under the single player rules. A level's script sends the
// player's client a camera (`startcam`, `startcamblack`: the screen black first) or calls it back
// (`stopcam`); the client runs its path (defs/rtcw_camera_path.hpp, defs/rtcw_scene_watch.hpp) and
// tells the server, typed, `startCamera` once it has it, `setCameraOrigin x y z` as it goes, and
// `stopCamera` at its end or when it could not be had.
//
// WHILE HE WATCHES:
// - The player is marked as watching (`kRtcwFlagViewingCamera`): no harm reaches him, no bat or
//   spirit comes for him, and he is sent what the camera sees: an entity of the camera's own
//   stands where he does, and the snapshot sees from the place the client last told.
// - He stands still, whatever his keys say; his level cannot be saved.
// - A key of his that would skip the scene comes as `cameraInterrupt`: his script is sent
//   `trigger cameraInterrupt`, and ends the scene as it likes. One told outside a scene is nothing.
//
// AT ITS END, with the player within 256 of a place he may start at, and joined to it by sight,
// the level is saved as `current`: the scene a level opens with is not watched again after a death.
//
// ge:summary Return to Castle Wolfenstein's scene cameras in the rules: the player held, unharmed
// ge:summary and shown what the camera sees, the scene skipped, the save after an opening scene
// ge:keywords rtcw camera cutscene startcam stopcam
// ge:keywords skip skip-scene rtcw_camera_told rtcw_watches
// ge:skill shooter camera
// ge:test tests/rtcw_game_camera_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kRtcwTypeCamera = 35;

// Whether the player watches a scene now.
bool rtcw_watches(const RtcwGameRules& r);
// What the player typed, when it is one of the four above: whether it was.
bool rtcw_camera_told(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words);
// The camera's entity put where the player and the camera are now; before each frame is sent.
void rtcw_camera_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
