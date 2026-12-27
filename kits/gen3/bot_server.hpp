// THE BOTS' SETTINGS OF A SERVED MATCH, the same names in every game on the technology: whether
// bots may be added, how many players they fill a match up to, how often they think, whether they
// talk, blast jump and throw the hook, and whether each reads its own character files. A game hands
// in its own defaults and the ones it has not (`BotServerDefaults`), registers them once, and reads
// them together (`bot_server_settings`) whenever its bots are asked for their next move.
//
// `bot_miniplayers` is the other spelling of `bot_minplayers`.
//
// ge:summary A served match's bot settings for any game: registered with its defaults, read as one
// ge:keywords bot-server bot-server-settings bot_enable bot_minplayers bot_miniplayers
// ge:keywords bot_thinktime
// ge:keywords bot_nochat bot_fastchat bot_rocketjump bot_grapple bot_reloadcharacters
// ge:skill gen3 bots console
// ge:test tests/gen3_bot_server_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"

namespace ge::gen3 {

inline constexpr int32_t kBotThinkMostMs = 200;  // bot_thinktime's most

// What a game's bots start from; the names and meanings are every game's.
struct BotServerDefaults {
  bool enabled = true;       // bot_enable
  int32_t think_ms = 100;    // bot_thinktime
  int32_t fill_to = 0;       // bot_minplayers
  bool rocket_jumps = true;  // bot_rocketjump
  bool grapples = false;     // bot_grapple
  // The settings above this game has not, by name: none is registered, and each reads as the
  // default it was given here.
  std::vector<std::string_view> without = {};
};

struct BotServerSettings {
  bool enabled = true;            // bots may be added, from the next map
  int32_t think_ms = 100;         // 1 to kBotThinkMostMs
  int32_t fill_to = 0;            // bots join or leave until this many play; 0: no filling
  bool no_chat = false;           // they never talk
  bool fast_chat = false;         // they say every line they may
  bool rocket_jumps = true;       // they blast jump
  bool grapples = false;          // they ride the hook's ways
  bool fresh_characters = false;  // each reads its character's files anew
};

void add_bot_server_settings(ge::console::Cvars& cvars, const BotServerDefaults& from);

// The settings as they stand on `cvars`; one that is not registered there is `from`'s.
BotServerSettings bot_server_settings(const ge::console::Cvars& cvars,
                                      const BotServerDefaults& from = {});

}  // namespace ge::gen3
