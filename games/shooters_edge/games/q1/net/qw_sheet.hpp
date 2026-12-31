// QUAKE'S SERVER'S OWN PARTS OF THE SETTINGS SHEET (net/sheet.hpp builds the rest): a row for
// each player's grant of each aid (the easy jump, the aim help, the rocket jump helper: `vote
// speedjump <id> on`), and the sheet sent to the clients that ask for it.
//
// THE WIRE: a client that agreed the `ge` set's `settings-sheet` bit asks with the word `ge_sheet`
// (`ge_sheet stop`: no more); the server answers with svc `ge_sheet` (a part number and a text:
// begin, a row a message, end, a few each frame) and, while he keeps it, the sheet again whenever a
// vote changes a setting or the map puts one back. A stock QuakeWorld client never agrees the bit,
// so never asks.
//
// ge:summary QuakeWorld's sheet rows for each player's aids, and the sheet sent by svc ge_sheet
// ge:keywords settings-sheet ge_sheet qw_sheet_aids qw_send_sheet qw_sheet_pump settings-sheet-bit
// ge:skill net shooter
// ge:test tests/shooters_edge_sheet_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "server/sheet.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/net/sheet.hpp"

namespace shooters_edge::net {

// A row for each spawned player's grant of each aid a vote may change, on PLAYER HELP.
void qw_sheet_aids(const QwServer& s, const ge::server::VoteSettings* vote,
                   ge::server::SettingsSheet& out);

// The messages of a sheet waiting to go to one client: a sheet is longer than the reliable
// channel holds at once, so `qw_sheet_pump` sends a few each frame while the channel's queue is
// short (a new sheet replaces what of the last one has not gone yet).
struct QwSheetOut {
  std::vector<std::pair<ge::server::SheetPart, std::string>> parts;
  size_t next = 0;
};
// The sheet queued for the client in `slot` (begin, every row, end); nothing for a local seat
// (the listen server's own player, whose window reads the sheet in process) or a client that did
// not agree the bit.
void qw_send_sheet(QwServer& s, int slot, const ge::server::SettingsSheet& sheet, QwSheetOut& out);
// Each frame: the next parts sent reliably while the channel has room.
void qw_sheet_pump(QwServer& s, int slot, QwSheetOut& out);

}  // namespace shooters_edge::net
