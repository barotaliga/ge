// QUAKE III ARENA'S BOT LIBRARY SETTINGS: the named values a game module sets on the bot library
// and reads back, as text, and the values the library starts from.
//
// - **Names and text**: a game sets any name to any text and reads it back; a name never set
//   reads as empty text, or as 0 asked for a number. Setting one marks it changed until it is read
//   with `q3_bot_setting_changed`.
// - **Shipped values**: the bodies' movement for the bot map's foresight, the server's step,
//   barrier and gravity the bots' moving uses, the weapon numbers of a weapon jump, the sizes of
//   the library's tables and the names of its bot files. They are written as a short text, one
//   name and value a line, as a game's config would set them.
//
// ge:summary Quake III Arena's bot library settings: names set as text, read as text or numbers
// ge:keywords q3 bot-settings libvar botlib-settings bot-library q3_bot_setting phys-settings
// ge:keywords q3_aas_physics_from
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/body_boxes.hpp"

namespace shooters_edge::server {

struct Q3BotSetting {
  std::string name, text;
  bool changed = false;
};
// Kept sorted by name.
struct Q3BotSettings {
  std::vector<Q3BotSetting> all;
  // The body the bot map is built for (the server's `sv_body`, shooter/body_boxes.hpp): another
  // game's boxes; null the game's own.
  const ge::shooter::BodyBoxes* body = nullptr;
};

// The settings as the library ships them.
Q3BotSettings q3_bot_settings();
// Sets `name` to `text`, adding it when new.
void q3_bot_setting_set(Q3BotSettings& s, std::string_view name, std::string_view text);
// The text of `name` (empty when never set).
std::string q3_bot_setting(const Q3BotSettings& s, std::string_view name);
// The number `name` reads as (0 when never set or not a number).
float q3_bot_setting_number(const Q3BotSettings& s, std::string_view name);
// Whether `name` was set since this was last asked; asking clears it.
bool q3_bot_setting_changed(Q3BotSettings& s, std::string_view name);

}  // namespace shooters_edge::server
