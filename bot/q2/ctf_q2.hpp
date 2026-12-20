// QUAKE II'S FLAGS AS ITS CLIENT IS SENT THEM: capture the flag's view (bot/brain/ctf.hpp) filled
// from a bot's client end on a capture the flag server (the mod's game library), so the team's one
// way of playing capture the flag plays here.
//
// - **The match**: the mod's flag pictures are on the picture list (a client is sent no server
//   info); the bot's side is the joined-team picture the mod shows it (stat 22 red, 23 blue), none
//   until it has joined one (`team red`).
// - **The bases**: the map's `item_flag_team1` (red) and `item_flag_team2` (blue).
// - **Each flag's state**: the picture each side's flag stat names (17 red, 19 blue): `i_ctf1`
//   home, `i_ctf1d` dropped, `i_ctf1t` taken (`2` for blue's). A picture that blinks off after a
//   capture keeps the state last read.
// - **A carrier**: an entity of the frame whose effects hold the flag's bit (red's 0x40000, blue's
//   0x80000); out of sight the carried flag is not known.
// - **A dropped flag**: an entity of the frame drawn with the flag's model away from its base;
//   out of sight, where it was last seen.
// - **The players' sides**: the mod dresses each side in its skin (`.../ctf_r`, `.../ctf_b`).
//
// ge:summary Quake II's flags as its client is sent them: the match, bases, states, carriers
// ge:keywords q2 ctf capture-the-flag item_flag_team1 item_flag_team2 flag-stat carrier ef-flag
// ge:keywords dropped-flag ctf-view ctf_r ctf_b
// ge:skill bots net
// ge:test tests/bot_q2_ctf_test.cpp
#pragma once

#include <array>
#include <string>

#include "bot/brain/ctf.hpp"
#include "brush/map.hpp"
#include "shooters_edge/client/demo.hpp"

namespace shooters_edge::net {

// The two bases off the map's entities, red's then blue's; false when either is missing.
bool q2_ctf_bases(const ge::brush::Map& map, std::array<ge::shooter::Vec3f, 2>& out);

// Whether the server plays capture the flag (the mod's flag pictures named).
bool q2_ctf_on(const shooters_edge::client::DemoState& st);

// The client's side by the mod's joined-team picture: 1 red, 2 blue, 0 none yet.
int q2_ctf_side(const shooters_edge::client::DemoState& st);

// A player's side by his look's skin (`male/ctf_r`): 1 red, 2 blue, 0 none.
int q2_ctf_side_of_look(const std::string& look);

// The flags as `st`'s newest frame holds them, for the side the client plays. `v.on` false
// outside capture the flag, without bases or before the client has joined a side.
void q2_read_ctf(const shooters_edge::client::DemoState& st,
                 const std::array<ge::shooter::Vec3f, 2>& bases, bool have_bases,
                 ge::shooterbots::CtfView& v);

}  // namespace shooters_edge::net
