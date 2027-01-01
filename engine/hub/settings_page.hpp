// THE VISITOR'S SETTINGS (docs/hub.md § The visitor's settings): what a game shown in the page is
// set to. The settings are one config, plain cfg text, kept by the visitor's own browser and never
// sent to the hub. The Settings page changes it by rows the game names (`HubSpec::page_settings`),
// as text, or by a config file uploaded; it downloads it as `<id>.cfg`.
//
// - A page with a picture hands the config to the game as it starts (`page_settings_script`:
//   `Module.geConfig`, read by web/browser.hpp's `page_config`), and a line changed on the Settings
//   page in another tab goes to the running game at once (`page_commands`).
// - The play buttons under a game played in the page send the game's own console lines
//   (`HubSpec::page_add_bot`, `page_ready`, `page_break`) the same way.
// - A row another turns off (`HubSetting::off_by`) is dimmed while that one is on and keeps its own
//   value; a row with `pictures` opens a window to pick by them (pick_window.hpp), those of the
//   game the visitor came from (`/settings?game=<id>`).
// - A row may move another with it (`HubSetting::along`), and a text row takes a pasted line
//   (page_config.hpp, the script that changes the config).
//
//   settings_answer(spec, target, out, site)  `/settings` answered; false for another path, or a
//   game
//                                              that names no settings
//
// ge:summary The hub's Settings page (a visitor's config in the browser) and the play buttons
// ge:keywords hub settings-page config cfg upload download sensitivity invert-mouse page_config
// ge:keywords play-buttons add-bot ready break page_commands localstorage
// ge:skill net
// ge:test tests/hub_settings_page_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

bool settings_answer(const HubSpec& spec, std::string_view target, Answer& out,
                     const Site& site = {});

// The script that gives the page's game the visitor's config; it follows `var Module=`.
std::string page_settings_script(const HubSpec& spec);
// The glyph buttons for a game played in the page, a script with them; "" when the game names no
// line for any. `own_match`: the match is the visitor's alone, so bots may be added.
std::string play_buttons(const HubSpec& spec, bool own_match);

}  // namespace ge::hub
