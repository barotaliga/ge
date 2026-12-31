// QUAKE III ARENA'S BOT RECORDS: the shared bot records (kits/gen3/bot_record.hpp) under the names
// the game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bot records: the shared ones under its names
// ge:keywords q3 bot-record struct-block field-list items-c weapons-c botfiles
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_record.hpp"

namespace shooters_edge::server {

using Q3BotFieldKind = ge::gen3::BotFieldKind;
using Q3BotField = ge::gen3::BotField;
using Q3BotRecord = ge::gen3::BotRecord;

}  // namespace shooters_edge::server
