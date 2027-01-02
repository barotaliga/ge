// WHAT EACH CHOICE OF THE SETTINGS PAGE LOOKS LIKE (docs/hub.md, engine/hub/spec.hpp's
// `HubSettingPictures`): the pictures in the page's windows for picking a HUD and a crosshair,
// drawn by the page's own code, so a visitor picks what he will see:
//
// - `hud_style`: the map from a player's eyes with a weapon in his hands, his status drawn in that
//   look over it (client/tv/watched_player.hpp, as Watch draws the player it follows);
// - `r_crosshair`: the middle of the same view `kCrosshairNear` times nearer, the crosshair at its
//   own size there.
//
// Both in the picture a page starts with (client/window/page_look.hpp), from the hub's own packs:
// nothing drawn is committed. THE PLACE and the player are the live preview's
// (client/tv/still_scene.hpp): a new game adds its row there.
//
// ge:summary The Settings page's pictures: each HUD and each crosshair, drawn on a real map
// ge:keywords hub settings picker hud_style r_crosshair setting_picture preview choice window
// ge:skill net render ui
// ge:test tests/shooters_edge_still_scene_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::hub {

inline constexpr int kCrosshairNear = 8;

// The cache key of the picture of `setting` at `value` in `game`: 16 hex digits off the map, the
// code that draws it, the choice and the size. "" when there is none: no such setting, another
// game's HUD, or the content holds none of the maps.
std::string setting_picture_key(std::string_view content, std::string_view game,
                                std::string_view setting, std::string_view value, int width,
                                int height);
// The picture into `rgba` (width * height * 4). False with the reason.
bool draw_setting_picture(std::string_view content, std::string_view game, std::string_view setting,
                          std::string_view value, int width, int height, std::vector<uint8_t>& rgba,
                          std::string& error);

// The map the live preview stands on in `game` (`HubSpec::preview_map`): the first of its places
// the content holds; "" when it holds none.
std::string preview_map(std::string_view content, std::string_view game);
// The files that preview is read from (client/tv/still_scene.hpp), a small part of a match's.
std::vector<std::string> preview_files(std::string_view game, std::string_view map);

}  // namespace shooters_edge::hub
