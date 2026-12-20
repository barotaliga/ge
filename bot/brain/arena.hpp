// A ROCKET ARENA'S ROUNDS: a server that plays one duel at a time out of a line of players ("winner
// stays, loser goes"), read off what any player is told, so a bot keeps the manners a person does.
//
// What the server says, and what the bot makes of it:
// - a line in the middle of the screen that ends in a count on a line of its own ("Ragna\n\n7",
//   "New challenger: Ragna\n\n7", "Mallo's Team vs. Ragna's Team\n7"): the bot is one of the two
//   in the arena and the round is about to start. It may take its place but does not fire
//   (nobody can be hurt yet, and a person does not waste a rocket on the countdown).
// - "FIGHT!" in the middle of the screen: the round is on; the bot fights as in any duel.
// - a round's end, in the prints or the middle of the screen ("has failed", "has been defeated",
//   "has won the match", "has won the round", "had 66 health and 34 armor left"): the bot holds
//   its fire until it is told of the next round, and if it lost it is back in line.
// - the arena's lines in the prints ("is next in line", " vs. ", "is the new challenger"): the
//   server plays rounds; a bot not told of a round of its own is in the line.
// In the line a player waits unseen, unhurt and unarmed and watches the fight: the bot stands
// still, looks where its fighter would, and presses nothing.
//
// Nothing here reads a game or a map: the words are the arena's own on every server the bots have
// met it on (the original Rocket Arena, the arena mode of the modern QuakeWorld servers, Rocket
// Arena 2 and Rocket Arena 3), so a game module only hands over its client's lines.
//
// ge:summary A rocket arena's rounds read off the server's lines: in line, the countdown, the
// ge:summary fight; the bot waits, holds fire, then duels
// ge:keywords arena rocket-arena rounds line queue countdown fight winner-stays duel
// ge:keywords arena_print arena_centre arena_command sebot brain
// ge:skill bots shooterbots
// ge:test tests/bot_arena_test.cpp
#pragma once

#include <string>

#include "shooter/pmove.hpp"

namespace sebot::brain {

enum class ArenaPhase : unsigned char {
  none,       // no arena seen: the bot plays as it always does
  line,       // waiting its turn (or between rounds): no move, no fire
  countdown,  // in the arena, the round not begun: moves, never fires
  fight,      // the round is on
};

struct ArenaWatch {
  bool arena = false;  // the server plays rounds of two out of a line
  ArenaPhase phase = ArenaPhase::none;
  int count = 0;  // the countdown's last number, s
};

// One message the server printed (the chat and game lines), in order.
void arena_print(ArenaWatch& w, const std::string& text);
// One line the server put in the middle of the bot's screen, in order.
void arena_centre(ArenaWatch& w, const std::string& text);
// The bot's command held to its phase: in line nothing pressed and no move (the view kept), in the
// countdown no fire.
void arena_command(const ArenaWatch& w, ge::shooter::MoveCmd& cmd);
// The phase's name for logs and the feed ("-" none).
const char* arena_phase_name(ArenaPhase p);

}  // namespace sebot::brain
