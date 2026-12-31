// QUAKEWORLD'S FLAGS AS ITS CLIENT IS SENT THEM: capture the flag's view (bot/brain/ctf.hpp)
// filled from a bot's client end on a QuakeWorld capture the flag server (a mod's program), so
// the team's one way of playing capture the flag plays here.
//
// - **The match**: the server's info `teamplay` holds the capture the flag bit (256).
// - **The bases**: the map's `item_flag_team1` (red) and `item_flag_team2` (blue) (ctf_map.hpp).
// - **The bot's side**: the mod seats each player on a side itself and writes it into his user
//   info (`team` red or blue, the side's colours): read there, never asked for, as a player who
//   changes his colours is put to death.
// - **Each flag's state**: off the mod's announcements to every player ("<name> got the BLUE
//   flag!", lost, returned, captured; the name and the rest come as two prints, some letters
//   gold), and off a frame: a flag drawn at its base is home, drawn elsewhere it lies dropped;
//   a carried flag is not drawn, its carrier's effects say which he holds (16 red's, 32 blue's).
//
// ge:summary QuakeWorld's flags as its client is sent them: the match, bases, side, states
// ge:keywords qw q1 ctf capture-the-flag teamplay item_flag_team1 item_flag_team2 flag-carrier
// ge:keywords dropped-flag ctf-view
// ge:skill bots net
// ge:test tests/bot_q1_ctf_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "bot/brain/ctf.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"

namespace shooters_edge::net {

// What the reader keeps between frames.
struct Q1Ctf {
  std::array<ge::shooter::Vec3f, 2> bases{};  // red's then blue's
  bool have_bases = false;
  size_t prints_read = 0;  // the client's prints read so far
  std::string line;        // a print line not yet ended
};

// One announcement: who did what to which side's flag (1 red, 2 blue).
struct Q1CtfHeard {
  enum class Kind : uint8_t { got, lost, returned, captured };
  std::string name;
  Kind kind = Kind::got;
  int side = 0;
};

// A whole announcement line (gold letters already plain) read; false when it is none.
bool q1_ctf_hear(const std::string& line, Q1CtfHeard& out);

// Whether the server plays capture the flag (`teamplay`'s bit 256).
bool q1_ctf_on(const std::string& serverinfo);

// A player's side by his user info's `team`: 1 red, 2 blue, 0 none.
int q1_ctf_side(const std::string& userinfo);

// The flags as the client holds them now, for the side it plays. `v.on` false outside capture
// the flag, without bases or before the mod has seated the client on a side.
void q1_read_ctf(const QwClientEnd& c, Q1Ctf& r, ge::shooterbots::CtfView& v);

}  // namespace shooters_edge::net
