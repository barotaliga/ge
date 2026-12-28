// A hosting window's lobby words and settings: listen_console.hpp's header lists them.
//
// ge:summary A hosting window's lobby words and settings: ready, team, sv_lobby, sv_port
// ge:keywords lobby console add_lobby_words add_listen_cvars sv_lobby sv_port sv_login hosting
// ge:keywords sv_hostname net_port sv_password sv_login sv_open_port sv_gateway
// ge:keywords sv_master sv_rendezvous sv_visibility
// ge:skill net console
// ge:test tests/shooters_edge_lobby_test.cpp
#include "server/listen_console.hpp"

#include <utility>

namespace ge::server {

namespace {

struct Word {
  const char* name;
  const char* help;
};

constexpr Word kWords[] = {
    {"ready", "ready: Says you are ready. The countdown starts when everyone is."},
    {"break", "break: Takes back your ready. A countdown that has started stops."},
    {"notready", "notready: Takes back your ready, the same as break."},
    {"toggleready", "toggleready: Says you are ready, or takes it back. The same as F1."},
    {"team", "team <red|blue|auto|switch>: Changes your team; alone, it says yours."},
    {"start",
     "start: Starts the countdown, whoever is ready; only the leader may. The same as ENTER in the "
     "lobby."},
    {"warmup", "warmup: Leaves the lobby's screen for the warmup on the map. The same as F4."},
    {"sitout", "sitout: Leaves the warmup for the lobby's screen. The same as F4 on the map."},
    {"togglewarmup",
     "togglewarmup: Goes between the warmup and the lobby's screen. The same as F4."},
    {"lobby", "lobby: Prints the lobby's players and seats."},
};

}  // namespace

void add_lobby_words(console::Console& con, const std::function<void(const std::string&)>& run) {
  for (const Word& w : kWords)
    con.add_command(w.name, w.help, [run](console::Console&, const console::Args& a) {
      std::string line = a[0];
      const std::string rest = a.rest(0);
      if (!rest.empty()) line += " " + rest;
      run(line);
    });
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"break", "ready notready toggleready"},
      {"lobby", "ready start"},
      {"notready", "ready break"},
      {"ready", "notready break start"},
      {"sitout", "warmup togglewarmup"},
      {"start", "ready lobby"},
      {"team", "name"},
      {"toggleready", "ready"},
      {"togglewarmup", "warmup sitout"},
      {"warmup", "sitout togglewarmup"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

void add_listen_cvars(console::Cvars& cvars, const ListenTargets& t) {
  t.lobby = false;
  cvars.bind({.name = "sv_lobby",
              .fallback = "0",
              .help = "Whether each map of the match you host opens in the lobby's warmup, with "
                      "ready, teams and the countdown.",
              .kind = console::CvarKind::boolean,
              .values = "0: the match starts with the map (the default); 1: the lobby first"},
             &t.lobby);
  cvars.bind({.name = "sv_countdown",
              .fallback = "5",
              .help = "How long the lobby counts down once everyone is ready, in seconds.",
              .kind = console::CvarKind::number,
              .values = "0..N: that many seconds (5 the default)"},
             &t.lobby_settings.countdown_s);
  cvars.bind({.name = "sv_minplayers",
              .fallback = "2",
              .help = "The fewest seated, bots counted, before the match may start.",
              .kind = console::CvarKind::integer,
              .values = "0..N: that many (2 the default)"},
             &t.lobby_settings.min_players);
  cvars.bind(
      {.name = "sv_port",
       .fallback = "0",
       .help = "The UDP port others join the match you host on. It takes effect with the next map.",
       .kind = console::CvarKind::integer,
       .values = "0: nobody joins (the default); 1..65535: that port"},
      &t.port);
  cvars.add_synonym("net_port", "sv_port");  // the dedicated server's name (server.cpp)
  cvars.bind({.name = "sv_hostname",
              .fallback = t.hostname,
              .help = "The name the match you host shows in the server browser and the lobby. It "
                      "takes effect with the next map.",
              .kind = console::CvarKind::text,
              .values = "TEXT: that name (Shooter's Edge the default)"},
             &t.hostname);
  cvars.bind({.name = "sv_password",
              .fallback = "",
              .help = "The password a player joining the match you host must give. It takes effect "
                      "with the next map.",
              .kind = console::CvarKind::text,
              .values = "\"\": anyone joins (the default); TEXT: that password"},
             &t.password);
  cvars.bind(
      {.name = "sv_open_port",
       .fallback = "0",
       .help = "Whether your home router is asked (by PCP, NAT-PMP or UPnP) to forward the "
               "match you host from the internet, so friends anywhere can join at the address "
               "the console then shows.",
       .kind = console::CvarKind::integer,
       .values = "0: the router is left alone (the default); 1: the port is opened"},
      &t.open_port);
  cvars.bind({.name = "sv_gateway",
              .fallback = "",
              .help = "The home router that sv_open_port asks to open the port.",
              .kind = console::CvarKind::text,
              .values = "\"\": the machine's default route, else a search for one (the default); "
                        "TEXT: that router's address"},
             &t.gateway);
  cvars.bind({.name = "sv_master",
              .fallback = "shared",
              .help = "The master servers the match you host reports itself to, so server browsers "
                      "list it. It takes effect with the next map.",
              .kind = console::CvarKind::text,
              .values = "shared: those the files in servers/masters say to announce to, none until "
                        "one does (the default); \"\": none; TEXT: host:port words, one a master"},
             &t.masters);
  cvars.bind({.name = "sv_rendezvous",
              .fallback = "",
              .help = "The rendezvous the match you host registers with, so players behind any "
                      "home router can find and reach it. It takes effect with the next map.",
              .kind = console::CvarKind::text,
              .values = "\"\": none (the default); TEXT: its host:port"},
             &t.rendezvous);
  cvars.bind({.name = "sv_visibility",
              .fallback = "lan",
              .help = "Who finds the match you host. It takes effect with the next map.",
              .kind = console::CvarKind::text,
              .values = "lan: the local network (the default); invite: whoever has its invite "
                        "at the rendezvous; listed: every server browser, through the rendezvous"},
             &t.visibility);
  cvars.bind({.name = "sv_maxclients",
              .fallback = "32",
              .help = "How many slots the match you host has, for you, the bots and who joins.",
              .kind = console::CvarKind::integer,
              .values = "1..32: that many (32 the default)"},
             &t.maxclients);
  // The logins on a match others join (login.hpp); with no master the window keeps the accounts
  // itself, in its own folder. Each takes effect with the next map.
  cvars.bind({.name = "sv_login",
              .fallback = "0",
              .help = "Whether players joining the match you host must log in to an account. It "
                      "takes effect with the next map.",
              .kind = console::CvarKind::integer,
              .values = "0: no one (the default); 1: the players; 2: everyone, spectators too"},
             &t.login.login);
  cvars.bind({.name = "sv_login_time",
              .fallback = "60",
              .help = "How long a player who must log in has to do it, in seconds.",
              .kind = console::CvarKind::number,
              .values = "0..N: that many seconds (60 the default)"},
             &t.login.time_s);
  cvars.bind({.name = "sv_login_welcome",
              .fallback = "",
              .help = "A line shown before the login prompt, such as where to get a code.",
              .kind = console::CvarKind::text,
              .values = "\"\": none (the default); TEXT: that line"},
             &t.login.welcome);
  cvars.bind(
      {.name = "sv_accountmaster",
       .fallback = "",
       .help = "The account master that checks logins. It takes effect with the next map.",
       .kind = console::CvarKind::text,
       .values =
           "\"\": the window keeps its own accounts (the default); TEXT: that master's address"},
      &t.login.master);
  cvars.bind({.name = "sv_accountkey",
              .fallback = "",
              .help = "The account master's public key, 64 hex digits.",
              .kind = console::CvarKind::text,
              .values = "\"\": learned at its first answer (the default); TEXT: that key"},
             &t.login.key);
}

}  // namespace ge::server
