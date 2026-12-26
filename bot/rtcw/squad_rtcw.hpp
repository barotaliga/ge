// RETURN TO CASTLE WOLFENSTEIN'S ROW FOR THE SQUAD (bot/squad/squad_client.hpp): `sebot connect
// <host:port> --game=rtcw` plays its multiplayer as an ordinary client, on our servers and on the
// original's.
//
// JOINING. Once in, a bot asks for its side (`--team=red|axis` or `blue|allies`; none named: the
// side with fewer players) with a class its side is short of: an engineer first, for without one
// nothing is blown up, then a medic, a lieutenant, another engineer, soldiers. Each waits a moment
// by its slot, so those who came together see each other's choice. Not seated, it asks again.
// A bot in a slot past the 32nd leaves, saying why: the brain's lists end there.
//
// THE MOVE. The brain's, at most 125 a second; while its job has work for its hands
// (work_rtcw.hpp) those turn the view (at a hand's speed, not at once), pick the tool and hold the
// button. A magazine near empty is changed when nothing is on. Walking without getting anywhere it
// works the use key: most doors want it. Fallen, it waits a while for a medic, then goes to limbo.
//
// THE LINES a squad reads: the server's prints and the chat, colours off; a side's own talk as
// `(name): words`, as every game's squad reads one.
//
// ge:summary Return to Castle Wolfenstein's row for the standalone bots: join, class, move, talk
// ge:keywords sebot-rtcw squad-rtcw squad_rtcw rtcw_client_of rtcw_squad_line rtcw_seat_of
// ge:keywords wolfenstein side class limbo team-talk
// ge:skill bots net shooter
// ge:test tests/rtcw_sebot_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "bot/rtcw/mirror.hpp"
#include "bot/squad/squad_client.hpp"

namespace shooters_edge::net {

const SquadGame& squad_rtcw();

// The connection and the shared state of a seat `squad_rtcw().join` made; null for another game's.
const RtcwMpClientEnd* rtcw_client_of(const SquadClient& c);
const RtcwBotSeat* rtcw_seat_of(const SquadClient& c);

// A server command as a squad reads it; "" when it says nothing.
std::string rtcw_squad_line(std::string_view command);

}  // namespace shooters_edge::net
