// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The bots' hands (bot_hands.hpp): the jump that counts once, the frame reset, the
// words a bot sends as a player's command.
//
// ge:summary The bots' hands: jumps counted once, the frame reset, bot commands
// ge:keywords bot-input elementary-actions jump-once bot-command
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/bot_hands.hpp"

namespace ge::gen3 {

void bot_act(BotHands& h, int32_t bit) {
  const bool once = bit == botact::kJump || bit == botact::kDelayedJump;
  if (once && (h.actions & botact::kJumpedBefore)) {
    h.actions &= ~bit;
    return;
  }
  h.actions |= bit;
}

void bot_hands_reset(BotHands& h) {
  // The view and the weapon stay as they were.
  const bool jumped = (h.actions & botact::kJump) != 0;
  h.think_time = 0;
  h.dir = {};
  h.speed = 0;
  h.actions = jumped ? botact::kJumpedBefore : 0;
}

std::string bot_say(const std::string& words) { return "say " + words; }
std::string bot_say_team(const std::string& words) { return "say_team " + words; }
// A comma follows the number, as players' bots have always sent it: the game reads the number
// before it.
std::string bot_tell(int32_t to, const std::string& words) {
  return "tell " + std::to_string(to) + ", " + words;
}

}  // namespace ge::gen3
