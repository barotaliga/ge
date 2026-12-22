// THE LAST STEPS BEFORE A DEATH: a bot's last seconds, a row a step (where it was, how fast, what
// stood round its feet, the link its pilot was on, the goal), kept in a short ring and handed over
// when its health falls to nothing. A bot that walks into lava or off a ledge says nothing of why
// in a match's report; these rows do.
//
// ge:summary A bot's last seconds before each death, a row a step: place, liquid, link, goal
// ge:keywords last-steps deaths own-deaths lava slime falls death-log link-under-way way_of
// ge:skill bots shooterbots
// ge:test tests/bot_q2_squad_test.cpp
#pragma once

#include <deque>
#include <string>

namespace ge::shooterbots {
struct Fighter;
}

namespace shooters_edge::net {

struct BotSeat;

// The way a fighter's pilot is on: its mode, the link under way with its two ends, the goal's node.
std::string way_of(const ge::shooterbots::Fighter* f);

struct LastSteps {
  double keep_s = 12;            // this much before a death is told
  std::deque<std::string> rows;  // the ring, oldest first
  std::deque<double> at;         // each row's time, s
  int health = 0;                // at the last step
};

// One step of a seat at `t` seconds: its row kept, and at a death the rows of the last `keep_s`
// seconds under one title line ("" otherwise). Call it once a client step.
std::string last_steps(LastSteps& l, const BotSeat& seat, double t);

}  // namespace shooters_edge::net
