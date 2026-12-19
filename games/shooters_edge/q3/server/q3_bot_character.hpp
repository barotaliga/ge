// QUAKE III ARENA'S BOT CHARACTERS: the shared bot characters (kits/gen3/bot_character.hpp) under
// the names the game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bot characters: the shared ones under its names
// ge:keywords q3 bot-character characteristics skill-blend default-character botfiles
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_character.hpp"

namespace shooters_edge::server {

using Q3BotTrait = ge::gen3::BotTrait;
using Q3BotCharacter = ge::gen3::BotCharacter;
using Q3BotCharacters = ge::gen3::BotCharacters;
inline constexpr auto kQ3BotTraits = ge::gen3::kBotTraits;
inline constexpr auto kQ3BotCharacterSlots = ge::gen3::kBotCharacterSlots;
inline constexpr auto kQ3BotDefaultCharacter = ge::gen3::kBotDefaultCharacter;

}  // namespace shooters_edge::server
