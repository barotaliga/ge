// PICKED BY ITS PICTURE (docs/hub.md § The pages' controls): a choice row of the Settings page
// whose choices are shown in a window over the page, a card for each with what it looks like in the
// game (`HubSetting::pictures`, drawn by `HubSpec::setting_pictures`).
//
//   pick_config(...)        the pictures' own `Stills` (stills.hpp): made on a worker when first
//                           asked for, never beside a map's still, kept on disk by the game's key
//   pick_game(...)          whose pictures a row shows: the game the visitor comes from (`?game=`)
//                           when the row concerns it and its content is here, else the first such
//   pick_window(...)        the row's window ("" for a row without pictures)
//   pick_answer(...)        `/pick/<game>/<setting>/<value>.png`: 202 while it is being made, 404
//                           when there is none. A card whose picture is not there shows its name
//
// A value is part of a file's name, so one with a picture is a plain word (`still_name_ok`).
//
// ge:summary The window a setting's choices are picked in by their pictures, and the pictures' route
// ge:keywords hub pick-window setting picture hud crosshair card choices /pick
// ge:skill net
// ge:test tests/hub_controls_test.cpp
#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "hub/spec.hpp"
#include "hub/stills.hpp"

namespace ge::hub {

constexpr int kPickWidth = 640, kPickHeight = 360;

// The store's hooks and settings; `turn` is the maps' stills' own, so one thing is drawn at a time.
HubStills pick_hooks(const HubSettingPictures& pictures);
StillsConfig pick_config(const std::string& cache, const std::string& content,
                         std::shared_ptr<std::mutex> turn);

std::string pick_game(const HubSpec& spec, const HubSetting& setting, std::string_view asked,
                      const Stills* picks);
std::string pick_window_id(const HubSetting& setting);
std::string pick_window(const HubSpec& spec, const HubSetting& setting, std::string_view asked,
                        const Stills* picks);
// The script that has each card show its picture once it is made.
std::string_view pick_script();
bool pick_answer(const Stills* picks, std::string_view path, Answer& out);

}  // namespace ge::hub
