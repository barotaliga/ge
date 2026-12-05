// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bots' hands (q3_bot_hands.hpp): the jump that counts once, the frame reset, the
// words a bot sends as a player's command.
//
// ge:summary Quake III Arena's bots' hands: jumps counted once, the frame reset, bot commands
// ge:keywords q3 bot-input elementary-actions jump-once bot-command
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_bot_hands.hpp"

namespace shooters_edge::server {

void q3_bot_act(Q3BotHands& h, int32_t bit) {
  const bool once = bit == q3act::kJump || bit == q3act::kDelayedJump;
  if (once && (h.actions & q3act::kJumpedBefore)) {
    h.actions &= ~bit;
    return;
  }
  h.actions |= bit;
}

void q3_bot_hands_reset(Q3BotHands& h) {
  // The view and the weapon stay as they were.
  const bool jumped = (h.actions & q3act::kJump) != 0;
  h.think_time = 0;
  h.dir = {};
  h.speed = 0;
  h.actions = jumped ? q3act::kJumpedBefore : 0;
}

std::string q3_bot_say(const std::string& words) { return "say " + words; }
std::string q3_bot_say_team(const std::string& words) { return "say_team " + words; }
// A comma follows the number, as players' bots have always sent it: the game reads the number
// before it.
std::string q3_bot_tell(int32_t to, const std::string& words) {
  return "tell " + std::to_string(to) + ", " + words;
}

}  // namespace shooters_edge::server
