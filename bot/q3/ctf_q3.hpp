// QUAKE III ARENA'S FLAGS AS ITS CLIENT IS SENT THEM: capture the flag's view (bot/brain/ctf.hpp)
// filled from a bot's client end, so the team's one way of playing capture the flag plays here.
//
// - **The match**: `g_gametype` in the server's info is capture the flag; the bot's side is its
//   own `t` in the players' list (red or blue).
// - **The bases**: the map's `team_CTF_redflag` and `team_CTF_blueflag` entities (`q3_ctf_bases`).
// - **Each flag's state**: the flag status text the server keeps (two digits, red's then blue's:
//   0 home, 1 taken, 2 dropped).
// - **A carrier**: a player of the snapshot whose powers hold the flag's bit (its own player off
//   its own state); the carried flag is where he is, and out of sight it is not known.
// - **A dropped flag**: its item lying away from the base in the snapshot; out of sight, where it
//   was last seen.
//
// ge:summary Quake III Arena's flags as its client is sent them: the match, bases, states, carriers
// ge:keywords q3 ctf capture-the-flag flag-status team_ctf_redflag team_ctf_blueflag carrier
// ge:keywords powerups dropped-flag ctf-view
// ge:skill bots net
// ge:test tests/bot_q3_ctf_test.cpp
#pragma once

#include <array>
#include <string>

#include "bot/brain/ctf.hpp"
#include "bsp/map.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"

namespace shooters_edge::net {

// The two bases off the map's entities, red's then blue's; false when either is missing.
bool q3_ctf_bases(const ge::bsp::Map& map, std::array<ge::shooter::Vec3f, 2>& out);

// The flags as `st`'s newest snapshot holds them at `now_ms`, for the side the client plays.
// `v.on` false outside capture the flag, without bases or before the client has a side.
void q3_read_ctf(const Q3ServerStream& st, int32_t now_ms,
                 const std::array<ge::shooter::Vec3f, 2>& bases, bool have_bases,
                 ge::shooterbots::CtfView& v);

}  // namespace shooters_edge::net
