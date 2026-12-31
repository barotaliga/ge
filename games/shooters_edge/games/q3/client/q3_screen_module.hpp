// WHAT A HOSTED CLIENT GAME AND A HOSTED MENU MODULE SHARE, under Quake III Arena's names: the
// records and calls live in the third generation's kit (gen3/screen_module.hpp); the client game's
// host (q3_cgame_host.hpp) and the menus' (q3_ui_host.hpp) answer their call numbers through them.
//
// ge:summary Quake III Arena's names for what a hosted client game and menu module share
// ge:keywords q3 screen-module hosted-module q3screen mod-hud mod-menu alias
// ge:skill quakec shooter ui
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include "gen3/screen_module.hpp"

namespace shooters_edge::client {

using Q3CgamePicture = ge::gen3::ScreenPicture;
using Q3CgameThing = ge::gen3::ScreenThing;
using Q3CgameScene = ge::gen3::ScreenScene;
using Q3CgameSound = ge::gen3::ScreenSound;
using Q3CgameFrame = ge::gen3::ScreenFrame;
using Q3CgameName = ge::gen3::ScreenName;
using Q3ScreenModule = ge::gen3::ScreenModule;
inline constexpr std::string_view kQ3DefaultSound = ge::gen3::kDefaultSound;
namespace q3screen = ge::gen3::screen;

}  // namespace shooters_edge::client
