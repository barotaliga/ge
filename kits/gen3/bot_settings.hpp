// THE BOT LIBRARY'S SETTINGS: the named values a game module sets on the bot library
// and reads back, as text, and the values the library starts from.
//
// - **Names and text**: a game sets any name to any text and reads it back; a name never set
//   reads as empty text, or as 0 asked for a number. Setting one marks it changed until it is read
//   with `bot_setting_changed`.
// - **Shipped values**: the bodies' movement for the bot map's foresight, the server's step,
//   barrier and gravity the bots' moving uses, the weapon numbers of a weapon jump, the sizes of
//   the library's tables and the names of its bot files. They are written as a short text, one
//   name and value a line, as a game's config would set them.
//
// ge:summary The bot library's settings: names set as text, read as text or numbers
// ge:keywords bot-settings libvar botlib-settings bot-library bot_setting phys-settings
// ge:keywords aas_physics_from
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/body_boxes.hpp"

namespace ge::gen3 {

struct BotWallRule;

struct BotSetting {
  std::string name, text;
  bool changed = false;
};
// Kept sorted by name.
struct BotSettings {
  std::vector<BotSetting> all;
  // The body the bot map is built for (the server's `sv_body`, shooter/body_boxes.hpp): another
  // game's boxes; null the game's own.
  const ge::shooter::BodyBoxes* body = nullptr;
  // Which brush entities of a map may go in a match, so the bot map has ground where they stand
  // (bot_walls.hpp); null: doors alone.
  const BotWallRule* walls = nullptr;
};

// The settings as the library ships them.
BotSettings bot_settings();
// Sets `name` to `text`, adding it when new.
void bot_setting_set(BotSettings& s, std::string_view name, std::string_view text);
// The text of `name` (empty when never set).
std::string bot_setting(const BotSettings& s, std::string_view name);
// The number `name` reads as (0 when never set or not a number).
float bot_setting_number(const BotSettings& s, std::string_view name);
// Whether `name` was set since this was last asked; asking clears it.
bool bot_setting_changed(BotSettings& s, std::string_view name);

}  // namespace ge::gen3
