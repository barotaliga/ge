// The third generation's join settings (gen3_join_cvars.hpp).
//
// ge:summary The third generation's join settings registered: defaults, ranges and words
// ge:keywords gen3 cvars add_gen3_join_cvars cl_maxpackets cl_timenudge cl_allowdownload snaps
// ge:keywords rconaddress net_qport activeaction cl_anonymous cl_serverstatusresendtime handicap
// ge:skill console net
// ge:test tests/shooters_edge_gen3_join_cvars_test.cpp
#include "shooters_edge/client/join/gen3_join_cvars.hpp"

#include <string>
#include <utility>

#include "shooters_edge/client/window/session.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

// What the window sends and how it reads what comes.
void add_link(con::Cvars& v) {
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
  v.add({.name = "cl_packetdup",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "How many of your earlier packets' moves each packet repeats, against loss.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 5,
         .values = "0: none; 1: the packet before (the default); up to 5",
         .related = "cl_maxpackets"});
  v.add({.name = "cl_nodelta",
         .fallback = "0",
         .help = "Asks the server for whole snapshots, never the change from one before.",
         .kind = con::CvarKind::boolean,
         .values = "0: changes (the default); 1: whole, much more to carry",
         .related = "rate"});
  v.add({.name = "cl_timenudge",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Moves the time the match is drawn at against the server's, in milliseconds.",
         .kind = con::CvarKind::integer,
         .min = -30,
         .max = 30,
         .values = "0: as the server tells it (the default); below 0: drawn later, nearer the "
                   "newest news; above 0: drawn earlier, smoother on a bad link",
         .related = "cl_maxpackets"});
  v.add({.name = "cl_timeout",
         .fallback = "200",
         .flags = con::kArchive,
         .help = "How long a joined server may send nothing before you leave it, in seconds.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 86400,
         .values = "0: never; 1..86400: that many seconds (200 the default)",
         .overlap = con::Overlap::same,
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
  v.add({.name = "cl_maxping",
         .fallback = "800",
         .flags = con::kArchive,
         .help = "Servers slower than this, in milliseconds, are left out of the lists the "
                 "console's localservers, globalservers and ping print.",
         .kind = con::CvarKind::integer,
         .min = 1,
         .max = 9999,
         .values = "1..9999 milliseconds (800 the default)",
         .related = "localservers globalservers ping"});
  v.add({.name = "cl_serverstatusresendtime",
         .fallback = "750",
         .help = "How often serverstatus asks a server again while no answer has come, in "
                 "milliseconds.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 60000,
         .values = "0: once; 1..60000 milliseconds (750 the default)",
         .related = "serverstatus"});
  if (v.find("rcon_address") != nullptr) v.add_synonym("rconaddress", "rcon_address");
}

// What of the link is printed on the console.
void add_prints(con::Cvars& v) {
  v.add({.name = "cl_shownet",
         .fallback = "0",
         .help = "Prints each message read from the server on the console.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 3,
         .values = "0: quiet (the default); 1: its size; 2: what it carried; 3: its entities too",
         .related = "cl_showsend"});
  v.add({.name = "cl_showsend",
         .fallback = "0",
         .help = "Prints each packet sent to the server and the moves in it on the console.",
         .kind = con::CvarKind::boolean,
         .values = "0: quiet (the default); 1: a line a packet",
         .related = "cl_shownet"});
  v.add({.name = "cl_showtimedelta",
         .fallback = "0",
         .help = "Prints the server's clock against yours as each snapshot comes, in milliseconds.",
         .kind = con::CvarKind::boolean,
         .values = "0: quiet (the default); 1: a line a snapshot",
         .related = "cl_shownet cl_timenudge"});
}

// What a join tells the server of the player.
void add_player(con::Cvars& v, const Gen3JoinDefaults& defaults) {
  const std::string snaps = std::to_string(defaults.snaps);
  const std::string snaps_values = "1..125: that many a second (" + snaps + " the default)";
  v.add({.name = "snaps",
         .fallback = snaps,
         .flags = con::kArchive,
         .help = "How many snapshots of the match you ask a server for each second. A server "
                 "sends no more than its own frames.",
         .kind = con::CvarKind::integer,
         .min = 1,
         .max = 125,
         .values = snaps_values,
         .related = "rate"});
  v.add({.name = "handicap",
         .fallback = "100",
         .flags = con::kArchive,
         .help = "A handicap you give yourself: the most health you hold, and the share of the "
                 "damage you deal that counts.",
         .kind = con::CvarKind::integer,
         .min = 5,
         .max = 100,
         .values = "100: none (the default); 5..95: that many in a hundred"});
  v.add({.name = "sex",
         .fallback = "male",
         .flags = con::kArchive | con::kUserInfo,
         .help = "The sex you tell the server you play as.",
         .kind = con::CvarKind::text,
         .values = "male (the default), female or neuter",
         .related = "model"});
  v.add({.name = "cl_anonymous",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Tells the servers you join that you would rather not be named outside the game.",
         .kind = con::CvarKind::boolean,
         .values = "0: no (the default); 1: yes",
         .related = "name"});
}

// The packs fetched from a server, and what the window writes of them for a connect screen.
void add_downloads(con::Cvars& v) {
  v.add({.name = "cl_allowdownload",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Whether a pack a server plays and you lack is fetched from it when you join.",
         .kind = con::CvarKind::boolean,
         .values = "0: not fetched (the default); 1: fetched and kept beside the game's own",
         .related = "connect"});
  v.add({.name = "cl_currentserveraddress",
         .fallback = "",
         .flags = con::kReadOnly,
         .help = "The address of the server last joined.",
         .kind = con::CvarKind::text,
         .values = "written by the game",
         .related = "connect"});
  v.add({.name = "cl_downloadname",
         .fallback = "",
         .flags = con::kReadOnly,
         .help = "The pack being fetched from the server, empty when none is.",
         .kind = con::CvarKind::text,
         .values = "written by the game",
         .related = "cl_allowdownload"});
  for (const auto& [name, help] :
       {std::pair{"cl_downloadsize", "The size in bytes of the pack being fetched."},
        std::pair{"cl_downloadcount", "The bytes of the pack being fetched that have come."},
        std::pair{"cl_downloadtime", "When the fetch began, in milliseconds of the game's clock."}})
    v.add({.name = name,
           .fallback = "0",
           .flags = con::kReadOnly,
           .help = help,
           .kind = con::CvarKind::integer,
           .values = "written by the game",
           .related = "cl_downloadname"});
}

void add_state(con::Cvars& v) {
  // The window's state, written by the session each frame (client/window/session.cpp).
  const char* const helps[4] = {
      "Whether the game is running: always 1.", "Whether the game you play is paused.",
      "Whether this window runs a server.", "Whether the server this window runs is paused."};
  for (int k = 0; k < 4; ++k)
    v.add({.name = kSessionStateNames[k],
           .fallback = k == 0 ? "1" : "0",
           .flags = con::kReadOnly,
           .help = helps[k],
           .kind = con::CvarKind::boolean,
           .values = "0: no; 1: yes (set by the game alone)",
           .related = k == 0 ? "cl_paused" : "cl_running"});
}

}  // namespace

void add_gen3_join_cvars(con::Console& c, const Gen3JoinDefaults& defaults) {
  con::Cvars& v = c.cvars();
  add_link(v);
  add_prints(v);
  add_player(v, defaults);
  add_downloads(v);
  add_state(v);
  v.add({.name = "activeaction",
         .fallback = "",
         .help = "Commands run once, when you are next in a level; then emptied.",
         .kind = con::CvarKind::text,
         .values = "\"\": none (the default); TEXT: the commands, ; between them",
         .related = "cl_beginmapcmd"});
}

void add_gen3_predict_cvars(con::Console& c) {
  con::Cvars& v = c.cvars();
  v.add({.name = "cg_nopredict",
         .fallback = "0",
         .help = "Whether your own moves are drawn only as the server answers them, not run ahead "
                 "of it.",
         .kind = con::CvarKind::boolean,
         .values = "0: run ahead (the default); 1: as the server last had you",
         .related = "cg_errordecay"});
  v.add({.name = "cg_errordecay",
         .fallback = "100",
         .help = "How long your view takes to glide to where the server put you when it answers "
                 "a move somewhere other than your game guessed, in milliseconds.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1000,
         .values = "100: the default; 0: there at once; 1..1000: that many milliseconds",
         .related = "cg_nopredict"});
  v.add({.name = "cg_showmiss",
         .fallback = "0",
         .help = "Whether each time the server answers your move somewhere other than your game "
                 "guessed is printed, with how far off it was.",
         .kind = con::CvarKind::boolean,
         .values = "0: quiet (the default); 1: printed",
         .related = "cg_errordecay"});
}

}  // namespace shooters_edge::client
