// The join settings' rows (q3_net_cvars.hpp).
//
// ge:summary Quake III Arena's join settings registered: their defaults, ranges and words
// ge:keywords q3 cvars add_q3_net_cvars
// ge:keywords user-info name rate headmodel team_model team_headmodel cg_predictitems teamtask
// ge:skill console net
// ge:test tests/shooters_edge_q3_net_cvars_test.cpp
#include "shooters_edge/q3/client/q3_net_cvars.hpp"

#include "shooters_edge/client/gen3_join_cvars.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_q3_net_cvars(con::Console& c) {
  add_gen3_join_cvars(c, {.snaps = 40});
  con::Cvars& v = c.cvars();
  // The player's info as this game sends it: its own defaults for the shared names, and the keys
  // only its servers read (q3/net/q3_remote.cpp tells them at the join and when they move).
  v.add({.name = "name",
         .fallback = "UnnamedPlayer",
         .flags = con::kArchive | con::kUserInfo,
         .help = "The name others see.",
         .kind = con::CvarKind::text,
         .values = "TEXT: that name (UnnamedPlayer the default)",
         .overlap = con::Overlap::same,
         .related = "model"});
  v.add({.name = "rate",
         .fallback = "3000",
         .flags = con::kArchive | con::kUserInfo,
         .help = "How many bytes a second a joined server may send you.",
         .kind = con::CvarKind::integer,
         .min = 500,
         .max = 1000000,
         .values = "500..1000000: that many bytes a second, never under 1000 to the server, held "
                   "to its own bounds (3000 the default)",
         .overlap = con::Overlap::same,
         .related = "snaps cl_maxpackets"});
  v.add({.name = "headmodel",
         .fallback = "",
         .flags = con::kArchive | con::kUserInfo,
         .help = "The head others see on your figure: a figure's folder, with a skin after a "
                 "slash.",
         .kind = con::CvarKind::text,
         .values = "\"\": the head of your figure (the default); TEXT: that figure's head",
         .related = "model"});
  v.add({.name = "team_model",
         .fallback = "james",
         .flags = con::kArchive | con::kUserInfo,
         .help = "The figure others see you as in a team game.",
         .kind = con::CvarKind::text,
         .values = "TEXT: that figure's folder (james the default)",
         .related = "team_headmodel model"});
  v.add({.name = "team_headmodel",
         .fallback = "*james",
         .flags = con::kArchive | con::kUserInfo,
         .help = "The head others see on your figure in a team game.",
         .kind = con::CvarKind::text,
         .values = "TEXT: that figure's head (*james the default)",
         .related = "team_model headmodel"});
  v.add({.name = "cg_predictItems",
         .fallback = "1",
         .flags = con::kArchive | con::kUserInfo,
         .help = "Whether the server is told that your game shows your own item pickups as you "
                 "touch them, so it sends them with your own moves' news.",
         .kind = con::CvarKind::boolean,
         .values = "1: told so (the default); 0: sent as everyone's news"});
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
  v.add({.name = "cg_stats",
         .fallback = "0",
         .help = "Whether each frame drawn prints its snapshot count and how far it is drawn "
                 "between the last two snapshots.",
         .kind = con::CvarKind::boolean,
         .values = "0: quiet (the default); 1: printed",
         .related = "cg_showmiss"});
  v.add({.name = "teamtask",
         .fallback = "0",
         .flags = con::kUserInfo,
         .help = "The task you take in a team game, told to the server and your team's bots.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 7,
         .values = "0: none (the default); 1: offence; 2: defence; 3: patrol; 4: follow; 5: "
                   "retrieve; 6: escort; 7: camp",
         .related = "team"});
  v.add({.name = "teamoverlay",
         .fallback = "0",
         .flags = con::kReadOnly | con::kUserInfo,
         .help = "Whether the server sends you your team mates' places and health.",
         .kind = con::CvarKind::boolean,
         .values = "written by the game: 1 while cg_drawTeamOverlay lists them, else 0",
         .related = "cg_drawTeamOverlay"});
}

}  // namespace shooters_edge::client
