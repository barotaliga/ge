// THE CONTROLS OVER THE PICTURE on the Watch, Demo, Play and Join pages (docs/hub.md § The controls
// over the picture), and what the browser keeps of them between visits: the sound and how loud, the
// finer pictures (a row of the Settings page), the theatre (the picture as large as the window
// takes, the panel beside it), and the whole screen (the picture alone).
//
// ge:summary The controls over the hub's picture: links, sound and volume, theatre, fullscreen
// ge:keywords hub picture-buttons overlay hover theatre fullscreen finer sound-button volume
// ge:keywords picture_tools watch_main finer_script finer_row upscaled localstorage playbar
// ge:skill net
// ge:test tests/hub_watch_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "hub/spec.hpp"

namespace ge::hub {

// The page's <main>, wide from the first paint for a visitor who chose the theatre before.
std::string watch_main();
// The controls and their script, put inside the page's `.viewer` (waiting.hpp's
// `LoadingLook::tools`): `links` (to the installed game, the recording's file), `play_html`
// (settings_page.hpp's play_buttons), then the sound (once the viewer has it), the settings, the
// theatre and the whole screen (once there is a picture). At the picture's foot, in the playback
// bar's row; `play`: at its top, clear of the status bar of a game played here. `game`, `map`: what
// the picture shows, which its Settings link asks for (settings_preview.hpp).
std::string picture_tools(const HubSpec& spec, const std::string& links, bool play = false,
                          const std::string& play_html = "", std::string_view game = "",
                          std::string_view map = "");
// Whether the hub has a Settings page: a setting the game names, or finer files to turn off.
bool has_settings(const HubSpec& spec);
// The viewer told to take the finer files, unless the visitor turned them off; a change on the
// Settings page in another tab reaches it at once.
std::string finer_script(const HubSpec& spec);
// The Settings page's row that turns them on and off; "" for a game that makes none.
std::string finer_row(const HubSpec& spec);

}  // namespace ge::hub
