// Quake II's own join settings (q2_net_cvars.hpp).
//
// ge:summary Quake II's join settings: IPv6, the rate a server may send, the time out
// ge:keywords q2 cvars add_q2_net_cvars net_ipv6 net_ip6 rate cl_timeout join-settings
// ge:skill console net
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/games/q2/client/q2_net_cvars.hpp"

#include "shooters_edge/net/download_cvars.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_q2_net_cvars(con::Console& c) {
  con::Cvars& v = c.cvars();
  // Its game folder as a server's web address lays it out, a mirror of maps one zip each, and the
  // maps of Action Quake II.
  net::add_map_sources_cvar(c,
                            "http://q2.packetflinger.com/dl/baseq2/ "
                            "http://tastyspleen.net/quake/downloads/maps/individual/ "
                            "http://gameassets.aqtiongame.com/action/");
  // Joining an IPv6 server (net/remote.cpp's `own_v6`), the socket on `net_ip6`'s address.
  v.add({.name = "net_ipv6",
         .fallback = "1",
         .help = "Whether the client may join a server by an IPv6 address.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 2,
         .values = "0: IPv4 only; 1: IPv6 too (the default); 2: the same"});
  v.add({.name = "net_ip6",
         .fallback = "",
         .help = "The IPv6 address on this computer the client sends from when it joins by IPv6.",
         .kind = con::CvarKind::text,
         .values = "\"\": any of them (the default); ADDRESS: that one",
         .related = "net_ip net_port"});
  v.add({.name = "rate",  // the bytes a second its servers may send: more than Quake's
         .fallback = "15000",
         .flags = con::kArchive | con::kUserInfo,
         .help = "How many bytes a second a joined server may send you.",
         .kind = con::CvarKind::integer,
         .min = 500,
         .max = 1000000,
         .values = "500..1000000: that many bytes a second, held to the server's own bounds "
                   "(15000 the default)",
         .overlap = con::Overlap::same,
         .related = "cl_c2spps"});
  v.add({.name = "cl_timeout",  // Quake II's servers are waited for longer
         .fallback = "120",
         .flags = con::kArchive,
         .help = "How long a joined server may send nothing before you leave it, in seconds.",
         .min = 0,
         .max = 86400,
         .values = "0: never; 1..86400: that many seconds (120 the default)",
         .overlap = con::Overlap::same,
         .related = "connect"});
}

}  // namespace shooters_edge::client
