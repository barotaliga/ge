// The join settings' rows (q3_net_cvars.hpp).
//
// ge:summary Quake III Arena's join settings registered: their defaults, ranges and words
// ge:keywords q3 cvars add_q3_net_cvars cl_maxpackets cl_timenudge cl_allowdownload rconaddress
// ge:keywords net_qport
// ge:skill console net
// ge:test tests/shooters_edge_q3_net_cvars_test.cpp
#include "shooters_edge/q3/client/q3_net_cvars.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_q3_net_cvars(con::Console& c) {
  con::Cvars& v = c.cvars();
  v.add({.name = "cl_c2spps",
         .fallback = "30",
         .flags = con::kArchive,
         .help = "How many packets a second you send a server; the moves between ride in the next "
                 "one.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1000,
         .values = "15..125: at most that many (30 the default; fewer is 15, more 125)",
         .overlap = con::Overlap::same,
         .related = "rate"});
  v.add_synonym("cl_maxpackets", "cl_c2spps");
  v.add({.name = "cl_timenudge",
         .fallback = "0",
         .help = "Moves the time the match is drawn at against the server's, in milliseconds.",
         .kind = con::CvarKind::integer,
         .min = -30,
         .max = 30,
         .values = "0: as the server tells it (the default); below 0: drawn later, nearer the "
                   "newest news; above 0: drawn earlier, smoother on a bad link",
         .related = "cl_maxpackets"});
  v.add({.name = "cl_allowdownload",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Whether a pack a server plays and you lack is fetched from it when you join.",
         .kind = con::CvarKind::boolean,
         .values = "0: not fetched (the default); 1: fetched and kept beside the game's own",
         .related = "connect"});
  v.add({.name = "net_qport",
         .fallback = "0",
         .help = "The number that names your connection to a server behind a router that moves "
                 "your port.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 65535,
         .values = "0: a new one picked at each join (the default); else that number",
         .related = "connect"});
  if (v.find("rcon_address") != nullptr) v.add_synonym("rconaddress", "rcon_address");
}

}  // namespace shooters_edge::client
