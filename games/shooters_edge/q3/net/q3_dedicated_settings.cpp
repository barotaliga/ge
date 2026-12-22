// The settings Quake III Arena's dedicated server keeps beside the rules' (q3_dedicated.hpp): its
// log, packs, rates, slots, masters and classic remix, bound to the served game; and the same made
// with no game, for the reference manual.
//
// ge:summary Quake III Arena's dedicated server: its own settings bound, and told to the manual
// ge:keywords q3 dedicated server-settings sv_pure sv_maxrate sv_master1 g_log sv_mapstart manual
// ge:skill net shooter console
// ge:test tests/shooters_edge_manual_test.cpp
#include "shooters_edge/q3/net/q3_dedicated_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q3_dedicated;

namespace detail::q3_dedicated {

// The settings classic remix sends this server (client/remix.hpp's `own_server_remix`): whether
// other games' maps are played, and where those games are installed.
void bind_other_games(Game& g) {
  g.cvars.bind({.name = "cr_enabled",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Whether the server plays Quake's and Quake II's maps too: one asked for "
                        "that this game does not have is read out of theirs, its items made this "
                        "game's.",
                .kind = con::CvarKind::boolean,
                .values = "0: this game's maps alone (the default); 1: the other games' too",
                .related = "fs_basedir_q1 fs_basedir_q2 cr_expansions"},
               &g.remix);
  g.cvars.bind({.name = "cr_expansions",
                .fallback = "1",
                .flags = con::kServer,
                .help = "Whether the other games' mission packs' maps are played too while "
                        "cr_enabled is on.",
                .kind = con::CvarKind::boolean,
                .values = "1: played (the default); 0: their base games' maps alone",
                .related = "cr_enabled"},
               &g.remix_packs);
  for (size_t i = 0; i < std::size(g.installs); i++) {
    const std::string id = i == 0 ? "q1" : "q2";
    g.cvars.bind({.name = client::basedir_setting(id),
                  .fallback = "",
                  .flags = con::kServer,
                  .help = std::string("The folder ") + (i == 0 ? "Quake" : "Quake II") +
                          " is installed in, whose maps are read while cr_enabled is on.",
                  .kind = con::CvarKind::text,
                  .values = "\"\": none (the default); FOLDER: that install",
                  .related = "cr_enabled"},
                 &g.installs[i]);
  }
}

void bind_server_settings(Game& g) {
  g.cvars.bind({.name = "sv_fps",
                .fallback = "20",
                .flags = con::kServer | con::kLatch,
                .help = "The rules' frames a second, from the next map on.",
                .min = 10,
                .max = 125,
                .values = "20 by default",
                .related = "sv_maxclients"},
               &g.fps);
  g.cvars.bind({.name = "g_log",
                .fallback = "games.log",
                .flags = con::kServer,
                .help = "The file the match log is added to, in the game's base folder: every "
                        "start, join, kill, item, chat line and score with the match clock.",
                .kind = con::CvarKind::text,
                .values = "games.log by default; empty: no file",
                .related = "g_logsync"},
               &g.log.name);
  g.cvars.bind({.name = "g_logsync",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Whether each line of the match log reaches the disk as it is written.",
                .values = "0: when the system writes it (the default); 1: at once",
                .related = "g_log"},
               &g.log.sync);
  g.cvars.bind({.name = "sv_pure",
                .fallback = "1",
                .flags = con::kServer | con::kLatch,
                .help = "Whether clients must prove they play out of the server's own pk3 "
                        "files, from the next map on.",
                .values = "1: checked (the default); 0: any files",
                .related = "sv_allowdownload"},
               &g.pure);
  g.cvars.bind({.name = "sv_allowdownload",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Whether a client is sent a pk3 the level needs and it lacks. The "
                        "game's own pk3 files are never sent.",
                .values = "0: not sent (the default); 1: sent",
                .related = "sv_pure"},
               &g.sends);
  g.cvars.bind({.name = "sv_maxrate",
                .fallback = "0",
                .flags = con::kServer,
                .help = "The most bytes a second any client is sent, whatever rate it asks for.",
                .min = 0,
                .max = 100000,
                .values = "0: each client's own rate (the default); else a ceiling, 1000 at "
                          "least",
                .related = "sv_fps"},
               &g.max_rate);
  g.cvars.bind({.name = "sv_lanforcerate",
                .fallback = "1",
                .flags = con::kServer,
                .help = "Sends players on the server's own network every frame, whatever rate "
                        "and snaps they ask for.",
                .kind = con::CvarKind::boolean,
                .values = "1: every frame (the default); 0: paced like any other player",
                .related = "sv_maxrate sv_fps"},
               &g.lan_unpaced);
  g.cvars.bind(
      {.name = "sv_minping",
       .fallback = "0",
       .flags = con::kServer,
       .help = "The least ping a player may join with, by the time the join's first answer took.",
       .min = 0,
       .max = 999,
       .values = "0: no limit (the default); else milliseconds",
       .related = "sv_maxping"},
      &g.min_ping);
  g.cvars.bind(
      {.name = "sv_maxping",
       .fallback = "0",
       .flags = con::kServer,
       .help = "The most ping a player may join with, by the time the join's first answer took.",
       .min = 0,
       .max = 999,
       .values = "0: no limit (the default); else milliseconds",
       .related = "sv_minping"},
      &g.max_ping);
  g.cvars.bind({.name = "sv_timeout",
                .fallback = "200",
                .flags = con::kServer,
                .help = "How long a player may send nothing before the server lets go of them.",
                .min = 1,
                .max = 3600,
                .values = "seconds; 200 by default",
                .related = "sv_zombietime"},
               &g.timeout_s);
  g.cvars.bind(
      {.name = "sv_zombietime",
       .fallback = "2",
       .flags = con::kServer,
       .help =
           "How long a slot is kept after its player was dropped, so the last word reaches them.",
       .min = 1,
       .max = 60,
       .values = "seconds; 2 by default",
       .related = "sv_timeout"},
      &g.zombie_s);
  g.cvars.bind({.name = "sv_reconnectlimit",
                .fallback = "3",
                .flags = con::kServer,
                .help = "The least time before the same player may connect again.",
                .min = 0,
                .max = 60,
                .values = "seconds; 3 by default",
                .related = "sv_timeout"},
               &g.reconnect_s);
  g.cvars.bind({.name = "sv_floodprotect",
                .fallback = "1",
                .flags = con::kServer,
                .help = "Holds a player in the match to one command for the game a second.",
                .kind = con::CvarKind::boolean,
                .values = "1: held (the default); 0: every command taken at once",
                .related = "sv_maxrate"},
               &g.flood_protect);
  g.cvars.bind({.name = "sv_privateclients",
                .fallback = "0",
                .flags = con::kServer,
                .help = "How many of the slots are kept for players who join with "
                        "sv_privatepassword as their password.",
                .min = 0,
                .max = 64,
                .values = "0: none (the default)",
                .related = "sv_privatepassword sv_maxclients"},
               &g.reserved);
  g.cvars.bind({.name = "sv_privatepassword",
                .fallback = "",
                .flags = con::kServer,
                .help = "The password that seats a player in a slot kept by sv_privateclients.",
                .kind = con::CvarKind::text,
                .values = "\"\": nobody is seated there (the default)",
                .related = "sv_privateclients"},
               &g.reserved_password);
  g.cvars.bind({.name = "sv_keywords",
                .fallback = "",
                .flags = con::kServer,
                .help = "Free words about this server, told to server lists that filter on them.",
                .kind = con::CvarKind::text,
                .values = "\"\": none (the default)",
                .related = "sv_hostname"},
               &g.keywords);
  g.cvars.bind({.name = "sv_killserver",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Set to 1, every player is let go; it then reads 0.",
                .kind = con::CvarKind::boolean,
                .values = "0: nothing (the default); 1: empty the server now",
                .related = "sv_timeout"},
               &g.kill);
  g.cvars.bind({.name = "ui_singleplayeractive",
                .fallback = "0",
                .help = "1 while the single-player ladder plays on this server: it answers no "
                        "challenge and no info ask, so it is never found or joined from outside.",
                .kind = con::CvarKind::boolean,
                .values = "0: an ordinary server (the default); 1: the ladder's own; killserver "
                          "sets it back to 0",
                .related = "g_gametype killserver"},
               &g.single_player);
  g.cvars.bind({.name = "sv_mapstart",
                .fallback = "",
                .help = "Lines run once a match the map command started is up, as typed at the "
                        "console: the bots a hosting page seats by name, their skill and team.",
                .kind = con::CvarKind::text,
                .values = "\"\": nothing (the default); else lines apart by ;",
                .related = "map addbot"},
               &g.map_start);
  g.cvars.bind({.name = "sv_padpackets",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Adds this many operations that do nothing to every snapshot, to test "
                        "how players' rates hold.",
                .min = 0,
                .max = 1000,
                .values = "0: none (the default)",
                .related = "sv_maxrate showpackets"},
               &g.pad_packets);
  g.cvars.add({.name = "sv_mapchecksum",
               .fallback = "",
               .flags = con::kServer | con::kReadOnly,
               .help = "The checksum of the map file being served.",
               .kind = con::CvarKind::text,
               .values = "written by the server",
               .related = "sv_pure"});
  g.cvars.add({.name = "sv_running",
               .fallback = "0",
               .flags = con::kServer | con::kReadOnly,
               .help = "1 while a match runs on this server.",
               .kind = con::CvarKind::boolean,
               .values = "written by the server",
               .related = "sv_paused"});
  g.cvars.add({.name = "sv_paused",
               .fallback = "0",
               .flags = con::kServer | con::kReadOnly,
               .help = "1 while the match stands under the menu of the one person in, who plays on "
                       "this machine.",
               .kind = con::CvarKind::boolean,
               .values = "written by the server",
               .related = "sv_running"});
  g.cvars.add({.name = "com_errormessage",
               .fallback = "",
               .flags = con::kServer | con::kReadOnly,
               .help = "The last error that dropped the match's players.",
               .kind = con::CvarKind::text,
               .values = "written by the server",
               .related = "lasterror"});
  g.cvars.bind({.name = "showpackets",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Prints every datagram of a player's channel, in and out, on the console.",
                .kind = con::CvarKind::boolean,
                .values = "0: quiet (the default); 1: a line a datagram",
                .related = "showdrop"},
               &g.show_packets);
  g.cvars.bind({.name = "showdrop",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Prints every datagram a player's channel lost or got out of its order.",
                .kind = con::CvarKind::boolean,
                .values = "0: quiet (the default); 1: a line a loss",
                .related = "showpackets"},
               &g.show_drop);
  g.cvars.bind({.name = "sv_public",
                .fallback = "1",
                .flags = con::kServer,
                .help = "Whether the server tells the masters it is up, so the internet's server "
                        "lists show it; else only this network's lists find it.",
                .kind = con::CvarKind::boolean,
                .values = "1: told (the default); 0: this network only",
                .related = "sv_master1"},
               &g.listed);
  for (size_t i = 0; i < std::size(g.masters); i++) {
    static constexpr const char* kNames[] = {"sv_master1", "sv_master2", "sv_master3", "sv_master4",
                                             "sv_master5"};
    g.cvars.bind(
        {.name = kNames[i],
         .fallback =
             i < std::size(kQ3CommunityMasters) && ship_masters ? kQ3CommunityMasters[i] : "",
         .flags = con::kServer,
         .help = "A master server this server tells it is up, so server lists find it.",
         .kind = con::CvarKind::text,
         .values = "\"\": none (a debug build's default; a release build's first three "
                   "are the community's masters); else a host name or an address, with "
                   "a port when it is not 27950",
         .related = "sv_hostname"},
        &g.masters[i]);
  }
  bind_other_games(g);
}

}  // namespace detail::q3_dedicated

std::vector<con::ManualEntry> q3_server_manual(std::string_view layer) {
  const auto g = std::make_unique<Game>();
  bind_server_settings(*g);
  return con::describe_settings(g->cvars, layer);
}

}  // namespace shooters_edge::net
