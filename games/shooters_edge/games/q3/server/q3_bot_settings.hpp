// QUAKE III ARENA'S BOT LIBRARY SETTINGS: the shared settings (kits/gen3/bot_settings.hpp) under
// the names the game's bots use. The calls are the kit's (`ge::gen3::bot_setting_set` ...).
//
// ge:summary Quake III Arena's bot library settings: the shared settings under the game's names
// ge:keywords q3 bot-settings libvar botlib-settings bot-library
// ge:skill bots shooter gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include "gen3/bot_settings.hpp"

namespace shooters_edge::server {

using Q3BotSetting = ge::gen3::BotSetting;
using Q3BotSettings = ge::gen3::BotSettings;

}  // namespace shooters_edge::server
