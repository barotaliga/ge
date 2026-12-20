// THE BOTS' COMMAND PACE: how long each command a Shooter's Edge bot sends lasts, so that a bot
// moves at the pace a player's client sends at on our servers. Read by the server's bot seats and
// the pilot's runs (bot/runs/pilot_run.hpp) and by `sebot`'s squad (bot/squad/team.hpp), which
// links only the bots' tables, never the server.
//
// ge:summary The bots' command length in milliseconds: the server's 77 commands a second
// ge:keywords command-pace msec pilot-msec commands-per-second bot-command
// ge:skill bots shooterbots
#pragma once

namespace shooters_edge::bots {

constexpr int kPilotMsec = 13;  // the commands' length: the server's 77 a second

}  // namespace shooters_edge::bots
