// QUAKE III ARENA'S ROCKET ARENA AS ITS CLIENT IS SENT IT: what a bot says to a Rocket Arena 3
// server to get from the door into a fight. The rounds themselves are read by the shared arena
// reader (bot/brain/arena.hpp) off the server's prints and centre prints.
//
// - **The door**: the server refuses a client whose user info lacks the mod's client version
//   (`cg_version`) and names its own in the refusal ("Version mismatch C.../S1.76."); the bot
//   reads it there and connects again with it (`ra3_version_of_refusal`).
// - **Starting**: once in, the client says `start`.
// - **The key**: the bot's own entry in the players' list carries a number, `ec`, which keys the
//   commands the server only takes scrambled (`ra3_scramble`): the arena join `moveto <n>`, the
//   team join `jointeam <n>` and `upd_stats`.
// - **The arenas**: the server lists them (`arenas <count> "<name>" <kind> <players> <teams> ...`);
//   a bot goes to the first one-on-one arena (kind 0), or the first of any kind.
// - **A team**: in an arena the server lists its teams (`teams <count> "<name>" ...`); the first
//   entry makes a new team, which is what a bot playing alone joins.
//
// ge:summary Rocket Arena 3 as its client is sent it: the version, start, the scrambled joins
// ge:keywords q3 rocket-arena ra3 arena moveto jointeam cg_version scramble join-key clan-arena
// ge:skill bots net
// ge:test tests/bot_q3_arena_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace shooters_edge::net {

// `word` scrambled with `key` as the server takes it: two letters for each of its characters.
std::string ra3_scramble(std::string_view word, int32_t key);

// The client version a refusal asks for ("Version mismatch C1.2-3/S1.76." gives "1.7 6"), or ""
// when the refusal is not the arena's version check.
std::string ra3_version_of_refusal(std::string_view refusal);

// The arena a bot goes to off the server's `arenas` command: the first one-on-one arena, else the
// first listed; -1 when the command lists none.
int ra3_arena_of(std::string_view arenas_command);

// One bot's way into a Rocket Arena 3 match: fed the server's commands, asked each frame what to
// say. Starts again at each level.
struct Ra3Door {
  bool on = false;        // the server plays Rocket Arena 3
  int32_t key = 0;        // the bot's own `ec`, set by its client; 0 before the server says it
  int arena = -1;         // where the bot goes, off the `arenas` list
  bool started = false;   // `start` said
  bool in_arena = false;  // the server listed an arena's teams to it
  bool teamed = false;    // it asked to join a team since it came into the arena
  int32_t asked_ms = -1000000;  // when the last join was asked

  void level() { *this = Ra3Door{.on = on}; }
  // A server command the client received (the arenas and teams lists).
  void hear(std::string_view command);
  // The next line to say at `now_ms`, or "" for none.
  std::string next(int32_t now_ms);
};

}  // namespace shooters_edge::net
