// games/shooters_edge/net/download_cvars.hpp: the settings registered.
//
// ge:summary The client's download settings registered: cl_http and its kin, cl_map_pack
// ge:keywords cl_http cl_http_maxsize cl_http_maxrate cl_http_timeout cl_map_pack download cvars
// ge:skill net console
#include "shooters_edge/net/download_cvars.hpp"

#include "console/console.hpp"

namespace shooters_edge::net {

void add_download_cvars(ge::console::Console& con) {
  // Downloads from a web address (shooters_edge/classic/content/web_downloads.hpp), read at each
  // `connect`; the server list's web lists read `cl_http_timeout` (menu/servers_page.hpp).
  con.cvars().add({.name = "cl_http",
                   .fallback = "1",
                   .flags = ge::console::kArchive,
                   .help = "Whether joining fetches files from the web address a server names.",
                   .kind = ge::console::CvarKind::boolean,
                   .values = "1: from the web first (the default); 0: from the server alone"});
  con.cvars().add(
      {.name = "cl_http_filelists",
       .fallback = "1",
       .flags = ge::console::kArchive,
       .help = "Whether a server's web lists of further files are fetched and followed.",
       .kind = ge::console::CvarKind::boolean,
       .values = "1: followed (the default); 0: not"});
  con.cvars().add({.name = "cl_http_maxconnections",
                   .fallback = "2",
                   .flags = ge::console::kArchive,
                   .help = "How many files are fetched from the web at once.",
                   .kind = ge::console::CvarKind::integer,
                   .min = 1,
                   .max = 4,
                   .values = "2: two at once (the default); 1 to 4: that many"});
  con.cvars().add({.name = "cl_http_proxy",
                   .fallback = "",
                   .flags = ge::console::kArchive,
                   .help = "The web proxy downloads go through.",
                   .kind = ge::console::CvarKind::text,
                   .values = "\"\": none (the default); TEXT: host:port"});
  con.cvars().add({.name = "cl_http_url",
                   .fallback = "",
                   .flags = ge::console::kArchive,
                   .help = "Your own web address files are fetched from when a server names none.",
                   .kind = ge::console::CvarKind::text,
                   .values = "\"\": none (the default); TEXT: an address such as http://host/q2/"});
  con.cvars().add({.name = "cl_http_insecure",
                   .fallback = "0",
                   .flags = ge::console::kArchive,
                   .help = "Whether a secure web address's certificate goes unchecked.",
                   .kind = ge::console::CvarKind::boolean,
                   .values = "0: checked (the default); 1: not"});
  con.cvars().add({.name = "cl_http_maxrate",
                   .fallback = "0",
                   .flags = ge::console::kArchive,
                   .help = "The fastest web downloads come, in kilobytes a second, all together.",
                   .kind = ge::console::CvarKind::integer,
                   .min = 0,
                   .max = 10000000,
                   .values = "0: as fast as the server sends (the default); N: that many kB a "
                             "second"});
  con.cvars().add({.name = "cl_http_maxsize",
                   .fallback = "512",
                   .flags = ge::console::kArchive,
                   .help = "The largest file taken from the web, in megabytes.",
                   .kind = ge::console::CvarKind::integer,
                   .min = 1,
                   .max = 100000,
                   .values = "512: half a gigabyte (the default); N: that many megabytes"});
  con.cvars().add({.name = "cl_map_pack",
                   .fallback = "0",
                   .flags = ge::console::kArchive,
                   .help = "A map fetched from a server is kept as one map pack beside the "
                           "maps, its sounds and models inside it.",
                   .kind = ge::console::CvarKind::boolean,
                   .values = "0: each file kept on its own (the default); 1: maps/<name>.pak "
                             "holds the map and what was fetched with it"});
  con.cvars().add({.name = "cl_map_repo",
                   .fallback = "1",
                   .flags = ge::console::kArchive,
                   .help = "A map the game lacks is fetched from the map repositories its "
                           "server names, before the server itself is asked.",
                   .kind = ge::console::CvarKind::boolean,
                   .values = "1: from the repositories first (the default); 0: from the server "
                             "only"});
  con.cvars().add({.name = "cl_http_debug",
                   .fallback = "0",
                   .help = "Whether each web download's address is said as it starts.",
                   .kind = ge::console::CvarKind::boolean,
                   .values = "0: not said (the default); 1: said"});
  con.cvars().add({.name = "cl_http_timeout",
                   .fallback = "15",
                   .flags = ge::console::kArchive,
                   .help = "Seconds of silence before a web list of servers is given up.",
                   .kind = ge::console::CvarKind::number,
                   .min = 1,
                   .values = "15: fifteen seconds (the default); a number: that many"});
}

}  // namespace shooters_edge::net
