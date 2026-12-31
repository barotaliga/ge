// Quake II's net server's own parts shared between its files (q2_net_server.cpp, q2_net_oob.cpp):
// sending, refusing, the reliable stream, a redirect, drops and how they are told, the names a
// server keeps, and the out-of-band read. Not for anything outside the server.
//
// ge:summary Quake II's net server's parts its own files share: sends, refusals, drops, names
// ge:keywords q2-server send-oob refuse drop drop-told redirect transmit server-parts
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q2/net/q2_net_server.hpp"

namespace shooters_edge::net::q2sv {

void note(Q2NetServer& s, std::string line);  // the server's log, while it has room
void send_to(Q2NetServer& s, const gn::Address& to, const uint8_t* data, size_t size);
void send_oob(Q2NetServer& s, const gn::Address& to, const std::string& text);
void refuse(Q2NetServer& s, const gn::Address& to, const std::string& why);  // a print, counted
// The bytes a second `c` is sent: its `rate` held to the bounds, sv_download_maxrate in place of
// sv_maxrate while a file goes down to it.
int q2_rate_of(const Q2NetServer& s, const Q2NetClient& c);
void reliable(Q2NetClient& c, const std::vector<uint8_t>& b);
void stuff(Q2NetClient& c, const std::string& line);
void rate_check(Q2NetServer& s, int slot);
void transmit(Q2NetServer& s, Q2NetClient& c, const uint8_t* data, size_t size);
void redirect(Q2NetServer& s, const gn::Address& to, uint16_t qport, std::string_view where,
              bool full);
void drop(Q2NetServer& s, int slot, const std::string& why, bool logged = false);

// How a drop is told (q2_net_server.hpp): `<name> was dropped: <reason>`, `<name> <reason>` (was
// kicked, timed out), or to the server's console alone.
enum class Told : uint8_t { dropped, plain, silent };
void drop_told(Q2NetServer& s, int slot, const std::string& reason, Told how, bool logged = true);

bool shown_name(const std::string& name);       // something but spaces and controls in its first 15
std::string cut_name(const std::string& name);  // its first 15 characters, high bits cleared

// One out-of-band datagram: ping, info, status, a challenge, a connect, rcon.
void read_oob(Q2NetServer& s, const gn::Address& from, const uint8_t* data, size_t size);

}  // namespace shooters_edge::net::q2sv
